// VX-1010 Vocoder - built-in polyphonic carrier synth (no JUCE dependency).
#pragma once
#include "VxDsp.h"

namespace vx
{
struct SynthParams
{
    int   wave = 0;          // 0 Saw, 1 Square, 2 Pulse (PWM), 3 Super saw
    float pwm = 0.5f;        // PWM depth (pulse)
    float detune = 0.35f;    // super-saw spread
    float subLevel = 0.0f, noiseLevel = 0.05f;
    int   octave = 0;
    float fineCents = 0.0f;
    float attackMs = 5, decayMs = 300, sustain = 1.0f, releaseMs = 180;
    float glideMs = 0;
    bool  mono = false;
    float vibRate = 5.0f, vibDepthCents = 0.0f, vibDelayMs = 300;
    float accentCents = 0.0f; // VC-10 style "accent bend": pitch rises into the note
    int   chord = 0;          // index into chordTable()
    bool  hold = false;       // latch
    float bendRange = 2.0f;
};

struct ChordDef { const char* name; int n; int iv[5]; };
inline const std::array<ChordDef, 10>& chordTable()
{
    static const std::array<ChordDef, 10> t {{
        { "Off",     1, { 0 } },
        { "Octave",  2, { 0, 12 } },
        { "Fifth",   2, { 0, 7 } },
        { "Power",   3, { 0, 7, 12 } },
        { "Major",   3, { 0, 4, 7 } },
        { "Minor",   3, { 0, 3, 7 } },
        { "Maj7",    4, { 0, 4, 7, 11 } },
        { "Min7",    4, { 0, 3, 7, 10 } },
        { "Sus4",    3, { 0, 5, 7 } },
        { "Choir",   4, { -12, 0, 7, 12 } },
    }};
    return t;
}

class CarrierSynth
{
public:
    static constexpr int kMaxVoices = 16;
    static constexpr int kAutoSource = 1000; // "virtual key" used by voice-tracking / robot modes

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (auto& v : voices) v = Voice();
        held.clear(); latched.clear();
        lfoPhase = 0; pwmPhase = 0; bend = 0; age = 0; monoKey = -1;
    }

    void setParams (const SynthParams& p) { prm = p; }

    // ---- MIDI ------------------------------------------------------------------------------
    void noteOn (int note, float vel)
    {
        if (prm.hold && held.empty() && ! latched.empty())
        {
            for (int k : latched) releaseKey (k);
            latched.clear();
        }
        held.erase (std::remove (held.begin(), held.end(), note), held.end());
        held.push_back (note);
        triggerKey (note, (float) note, vel);
    }

    void noteOff (int note)
    {
        held.erase (std::remove (held.begin(), held.end(), note), held.end());
        if (prm.hold) { latched.push_back (note); return; }

        if (prm.mono && note == monoKey && ! held.empty())
        {   // return to previous held note (legato)
            const int prev = held.back();
            retargetKey (monoKey, (float) prev);
            reassignKey (monoKey, prev);
            monoKey = prev;
            return;
        }
        releaseKey (note);
    }

    void allNotesOff()
    {
        held.clear(); latched.clear();
        for (auto& v : voices) if (v.active) v.stage = Stage::Release;
    }

    void pitchBend (float normalised) { bend = normalised; } // -1..1

    // ---- Automatic pitch (Voice Track / Robot) ------------------------------------------------
    void setAutoNote (bool gateOn, float note)
    {
        if (gateOn && ! autoOn)        { triggerKey (kAutoSource, note, 0.9f); autoOn = true; autoNote = note; }
        else if (gateOn && autoOn)     { if (std::fabs (note - autoNote) > 0.01f) { retargetKey (kAutoSource, note); autoNote = note; } }
        else if (! gateOn && autoOn)   { releaseKey (kAutoSource); autoOn = false; }
    }

    // ---- Render -----------------------------------------------------------------------------
    void render (float* out, int n)
    {
        const float dtLfo = prm.vibRate / (float) sr;
        const float glideCoef = onePoleCoeff (std::max (prm.glideMs, 4.0f), sr);
        const float attInc = 1.0f / (float) std::max (1.0, prm.attackMs * 0.001 * sr);
        const float decCoef = onePoleCoeff (std::max (prm.decayMs, 1.0f) / 4.0f, sr);
        const float relCoef = onePoleCoeff (std::max (prm.releaseMs, 1.0f) / 4.0f, sr);
        const float accentCoef = onePoleCoeff (70.0f, sr);
        const float vibDelaySamples = std::max (1.0f, prm.vibDelayMs * 0.001f * (float) sr);
        const float globalSemi = (float) (prm.octave * 12) + prm.fineCents * 0.01f + bend * prm.bendRange;
        static const float superOffsets[7] = { -1.0f, -0.62f, -0.28f, 0.0f, 0.27f, 0.6f, 1.0f };
        float superMul[7];
        for (int k = 0; k < 7; ++k) superMul[k] = std::pow (2.0f, superOffsets[k] * prm.detune * 0.6f / 12.0f);

        for (int i = 0; i < n; ++i)
        {
            lfoPhase += dtLfo; if (lfoPhase >= 1) lfoPhase -= 1;
            pwmPhase += 0.6f / (float) sr; if (pwmPhase >= 1) pwmPhase -= 1;
            const float lfo = std::sin (kTwoPi * lfoPhase);
            const float pw = 0.5f - 0.42f * prm.pwm * (0.5f + 0.5f * std::sin (kTwoPi * pwmPhase));
            float sum = 0;

            for (auto& v : voices)
            {
                if (! v.active) continue;

                // envelope
                switch (v.stage)
                {
                    case Stage::Attack:  v.env += attInc; if (v.env >= 1) { v.env = 1; v.stage = Stage::Decay; } break;
                    case Stage::Decay:   v.env = prm.sustain + (v.env - prm.sustain) * decCoef; break;
                    case Stage::Release: v.env *= relCoef; if (v.env < 1e-4f) { v.active = false; continue; } break;
                }

                // pitch
                v.note = v.target + (v.note - v.target) * (prm.mono || v.key == kAutoSource ? glideCoef : 0.0f);
                v.accent *= accentCoef;
                v.vibAge = std::min (v.vibAge + 1.0f, vibDelaySamples);
                const float vib = lfo * prm.vibDepthCents * 0.01f * (v.vibAge / vibDelaySamples);
                const float hz = midiToHz (v.note + globalSemi + vib - v.accent * prm.accentCents * 0.01f);
                const float dt = clampf (hz / (float) sr, 0.0f, 0.45f);

                float s = 0;
                switch (prm.wave)
                {
                    case 0: s = saw (v.ph[0], dt); break;
                    case 1: s = pulse (v.ph[0], dt, 0.5f); break;
                    case 2: s = pulse (v.ph[0], dt, pw); break;
                    default:
                    {
                        for (int k = 0; k < 7; ++k)
                        {
                            const float d = dt * superMul[k];
                            s += saw (v.ph[k], d) * (k == 3 ? 0.5f : 0.36f);
                        }
                        break;
                    }
                }
                if (prm.subLevel > 0.001f)
                {
                    v.sub += dt * 0.5f; if (v.sub >= 1) v.sub -= 1;
                    s += prm.subLevel * (v.sub < 0.5f ? 0.8f : -0.8f);
                }
                sum += s * v.env * v.vel;
            }
            out[i] = sum * 0.22f + noise.next() * prm.noiseLevel * 0.35f;
        }
    }

    bool anyVoiceActive() const
    {
        for (auto& v : voices) if (v.active) return true;
        return false;
    }

private:
    enum class Stage { Attack, Decay, Release };
    struct Voice
    {
        bool active = false;
        int key = -1;        // source key (MIDI note or kAutoSource)
        float target = 60, note = 60, vel = 1, env = 0, accent = 0, vibAge = 0, sub = 0;
        float ph[7] {};
        int interval = 0;
        uint64_t age = 0;
        Stage stage = Stage::Attack;
    };

    static inline float saw (float& ph, float dt)
    {
        ph += dt; if (ph >= 1) ph -= 1;
        return 2.0f * ph - 1.0f - polyBlep (ph, dt);
    }
    static inline float pulse (float& ph, float dt, float pw)
    {
        ph += dt; if (ph >= 1) ph -= 1;
        float s = ph < pw ? 1.0f : -1.0f;
        s += polyBlep (ph, dt);
        float t2 = ph - pw; if (t2 < 0) t2 += 1;
        s -= polyBlep (t2, dt);
        return s * 0.8f;
    }

    void triggerKey (int key, float note, float vel)
    {
        const auto& cd = chordTable()[(size_t) clampf ((float) prm.chord, 0, 9)];

        if (prm.mono && key != kAutoSource)
        {
            bool groupAlive = false;
            if (monoKey >= 0)
                for (auto& v : voices) if (v.active && v.key == monoKey && v.stage != Stage::Release) groupAlive = true;
            if (groupAlive)
            {   // legato: glide the whole chord group to the new note
                retargetKey (monoKey, note);
                reassignKey (monoKey, key);
                monoKey = key;
                return;
            }
            for (auto& v : voices) if (v.active && v.key == monoKey) v.stage = Stage::Release;
            monoKey = key;
        }

        for (int c = 0; c < cd.n; ++c)
        {
            Voice& v = allocate();
            const bool reuse = v.active && v.env > 0.0001f;
            v.active = true; v.key = key; v.interval = cd.iv[c];
            v.target = note + (float) cd.iv[c];
            if (! (key == kAutoSource && reuse)) v.note = v.target;
            v.vel = 0.55f + 0.45f * vel;
            if (! reuse) v.env = 0;
            v.accent = 1.0f; v.vibAge = 0;
            v.stage = Stage::Attack;
            v.age = ++age;
            if (! reuse) for (int k = 0; k < 7; ++k) v.ph[k] = (float) ((k * 0.137) - std::floor (k * 0.137));
        }
    }

    void retargetKey (int key, float note)
    {
        for (auto& v : voices)
            if (v.active && v.key == key) v.target = note + (float) v.interval;
    }
    void reassignKey (int from, int to)
    {
        for (auto& v : voices) if (v.active && v.key == from) v.key = to;
    }
    void releaseKey (int key)
    {
        for (auto& v : voices)
            if (v.active && v.key == key && v.stage != Stage::Release) { v.stage = Stage::Release; v.key = -1; }
        if (key == monoKey) monoKey = -1;
    }

    Voice& allocate()
    {
        for (auto& v : voices) if (! v.active) return v;
        Voice* best = nullptr;
        for (auto& v : voices) if (v.stage == Stage::Release && (! best || v.env < best->env)) best = &v;
        if (best) return *best;
        best = &voices[0];
        for (auto& v : voices) if (v.age < best->age) best = &v;
        return *best;
    }

    double sr = 44100;
    SynthParams prm;
    std::array<Voice, kMaxVoices> voices {};
    std::vector<int> held, latched;
    float lfoPhase = 0, pwmPhase = 0, bend = 0, autoNote = 60;
    bool autoOn = false;
    int monoKey = -1;
    uint64_t age = 0;
    Noise noise;
};
} // namespace vx
