// VX-1010 Vocoder - channel vocoder engine (no JUCE dependency).
#pragma once
#include "CarrierSynth.h"

namespace vx
{
struct VocoderParams
{
    int   carrierSource = 0;   // 0 Synth, 1 Sidechain (external), 2 Synth + Sidechain, 3 Noise (whisper)
    int   pitchSource = 0;     // 0 Keyboard, 1 Voice Track, 2 Robot (fixed note)
    int   robotNote = 48;
    int   scale = 0;           // 0 Chromatic, 1 Major, 2 Minor, 3 Pentatonic
    int   key = 0;             // 0 = C
    int   bands = 20;          // 8..40
    float loHz = 100, hiHz = 8000;
    float bandwidth = 0.5f;    // 0 narrow .. 1 wide
    int   filterMode = 1;      // 0 Retro (2-pole), 1 Precise (4-pole)
    float envAttackMs = 4, envReleaseMs = 60;
    float formantSemis = 0;    // shifts the synthesis bank vs. the analysis bank
    int   bandShift = 0;       // analysis band i drives synthesis band i + shift
    bool  bandFlip = false;    // spectrum upside-down
    float enhance = 0.5f;      // carrier whitening
    float unvoicedSens = 0.5f, unvoicedLevel = 0.5f;
    bool  freeze = false;
    float stereoSpread = 0.4f;
    float inputGainDb = 0, gateDb = -60;
    float ensemble = 0.0f;
    float dryVoice = 0.0f;
    float carrierBleed = 0.0f;
    float outputDb = 0;
};

class VocoderEngine
{
public:
    static constexpr int kMaxBands = 40;

    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        scratchSynth.assign ((size_t) std::max (maxBlock, 64), 0.0f);
        synth.prepare (sr);
        tracker.prepare (sr);
        inHp.setHighPass (sr, 70.0f);
        uvHp.setHighPass (sr, 4500.0f, 0.7f);
        uvHp2.setHighPass (sr, 4500.0f, 0.7f);
        uvLp.setLowPass (sr, 1800.0f);
        uvNoiseHp.setHighPass (sr, 3500.0f, 0.6f);
        gateEnv.set (sr, 1.0f, 120.0f);
        uvEnvHi.set (sr, 2.0f, 40.0f); uvEnvLo.set (sr, 2.0f, 40.0f);
        for (auto& b : bandGainUser) b = 1.0f;
        for (auto& s : smoothBandGain) s = 1.0f;
        lastBands = -1;
        configured = false;
        gateGain = 0;
        outSmooth = 1;
        ens.prepare (sr);
    }

    void setParams (const VocoderParams& p, const SynthParams& s) { prm = p; sprm = s; synth.setParams (s); }

    // user-drawn per-band level (0..1.5), index in 0..kMaxBands-1, mapped onto the active band count
    void setBandUserGain (int i, float g) { if (i >= 0 && i < kMaxBands) bandGainUser[(size_t) i] = g; }

    CarrierSynth& getSynth() { return synth; }

    // Meters / display (read from the UI thread; plain floats are fine for display)
    float bandLevel[kMaxBands] {};
    float inputLevel = 0, outputLevel = 0, detectedHz = 0, unvoicedMeter = 0;
    int   activeBands = 20;

    // voice: mono modulator; sideL/R: optional external carrier (may be null)
    void process (const float* voice, const float* sideL, const float* sideR, float* outL, float* outR, int n)
    {
        updateFilters();
        const int nb = prm.bands;
        activeBands = nb;

        // ----- carrier synth render
        if (scratchSynth.size() < (size_t) n) scratchSynth.resize ((size_t) n);
        if (prm.pitchSource == 0)
            synth.setAutoNote (false, 60);
        synth.render (scratchSynth.data(), n);

        const float inGain = dbToGain (prm.inputGainDb);
        const float gateThr = dbToGain (prm.gateDb);
        const float gateCoef = onePoleCoeff (8.0f, sr);
        const float outGain = dbToGain (prm.outputDb);
        const float smoothC = onePoleCoeff (30.0f, sr);
        float peakIn = 0, peakOut = 0;

        for (int i = 0; i < n; ++i)
        {
            // ----- modulator conditioning
            float m = inHp.process (voice ? voice[i] * inGain : 0.0f);
            peakIn = std::max (peakIn, std::fabs (m));
            const float ge = gateEnv.process (m);
            const float gTarget = ge > gateThr ? 1.0f : 0.0f;
            gateGain = gTarget + (gateGain - gTarget) * gateCoef;
            m *= gateGain;

            // pitch tracking (only when needed)
            if (prm.pitchSource == 1) tracker.push (m);
            if (prm.pitchSource != 0 && (i & 63) == 0) updateAutoPitch (ge > gateThr * 2.0f);

            // ----- carrier
            float cL = 0, cR = 0;
            const float sl = sideL ? sideL[i] : 0.0f;
            const float srr = sideR ? sideR[i] : sl;
            switch (prm.carrierSource)
            {
                case 0: cL = cR = scratchSynth[(size_t) i]; break;
                case 1: cL = sl; cR = srr; break;
                case 2: cL = scratchSynth[(size_t) i] + sl; cR = scratchSynth[(size_t) i] + srr; break;
                default: cL = cR = noise.next() * 0.5f; break;
            }
            const float cMono = 0.5f * (cL + cR);

            // ----- analysis + synthesis per band
            float yL = 0, yR = 0;
            for (int b = 0; b < nb; ++b)
            {
                auto& B = band[(size_t) b];
                float a = B.ana[0].process (m);
                if (prm.filterMode == 1) a = B.ana[1].process (a);
                float e = B.follow.process (a);
                if (prm.freeze) e = B.frozen; else B.frozen = e;
                B.modEnv = e;
            }
            for (int b = 0; b < nb; ++b)
            {
                auto& B = band[(size_t) b];
                int src = prm.bandFlip ? (nb - 1 - b) : b;
                src -= prm.bandShift;
                const float e = (src >= 0 && src < nb) ? band[(size_t) src].modEnv : 0.0f;

                float c = B.syn[0].process (cMono);
                if (prm.filterMode == 1) c = B.syn[1].process (c);
                // carrier whitening ("enhance")
                const float ce = B.carFollow.process (c);
                const float norm = 1.0f / (ce + 0.02f);
                const float w = (1.0f - prm.enhance) + prm.enhance * std::min (norm * 0.12f, 6.0f);

                B.g = smoothBandGain[(size_t) b] + (B.g - smoothBandGain[(size_t) b]) * smoothC;
                const float y = c * e * w * B.g * B.makeup;
                yL += y * B.panL; yR += y * B.panR;
            }

            // ----- unvoiced (sibilance / consonants) via high-passed noise
            const float hi = uvEnvHi.process (uvHp2.process (uvHp.process (m)));
            const float lo = uvEnvLo.process (uvLp.process (m));
            const float ratio = hi / (lo + 1e-4f);
            const float uvAmt = clampf ((ratio - (1.2f - prm.unvoicedSens)) * 2.0f, 0.0f, 1.0f);
            unvoicedMeter = std::max (unvoicedMeter * 0.9995f, uvAmt);
            const float uv = uvNoiseHp.process (noise.next()) * hi * uvAmt * prm.unvoicedLevel * 6.0f;
            yL += uv; yR += uv;

            // ----- ensemble (mono sum in, stereo out), dry voice, bleed
            if (prm.ensemble > 0.001f)
            {
                float eL, eR;
                ens.process (0.5f * (yL + yR), prm.ensemble, eL, eR);
                const float side = 0.5f * (yL - yR);
                yL = eL + side; yR = eR - side;
            }
            yL += m * prm.dryVoice + cL * prm.carrierBleed * 0.3f;
            yR += m * prm.dryVoice + cR * prm.carrierBleed * 0.3f;

            outSmooth = outGain + (outSmooth - outGain) * smoothC;
            yL = softClip (yL * outSmooth);
            yR = softClip (yR * outSmooth);
            outL[i] = yL; outR[i] = yR;
            peakOut = std::max (peakOut, std::max (std::fabs (yL), std::fabs (yR)));
        }

        for (int b = 0; b < kMaxBands; ++b)
            bandLevel[b] = b < nb ? band[(size_t) b].modEnv : 0.0f;
        inputLevel = std::max (peakIn, inputLevel * 0.85f);
        outputLevel = std::max (peakOut, outputLevel * 0.85f);
    }

private:
    struct Band
    {
        Biquad ana[2], syn[2];
        EnvFollower follow, carFollow;
        float modEnv = 0, frozen = 0, g = 1, makeup = 1, panL = 0.7071f, panR = 0.7071f;
        float fc = 1000;
    };

    static inline float softClip (float x)
    {
        if (x > 1.5f) return 1.0f;
        if (x < -1.5f) return -1.0f;
        return x - (4.0f / 27.0f) * x * x * x;
    }

    void updateFilters()
    {
        const int nb = (int) clampf ((float) prm.bands, 8, (float) kMaxBands);
        prm.bands = nb;
        const bool changed = ! configured || nb != lastBands || prm.loHz != lastLo || prm.hiHz != lastHi
                          || prm.bandwidth != lastBw || prm.formantSemis != lastFormant || prm.filterMode != lastMode
                          || prm.envAttackMs != lastAtt || prm.envReleaseMs != lastRel || prm.stereoSpread != lastSpread;
        // user band gains are cheap -> always refresh
        for (int b = 0; b < nb; ++b)
        {
            const float pos = nb > 1 ? (float) b / (float) (nb - 1) : 0.0f;
            const float fi = pos * (float) (kMaxBands - 1);
            const int i0 = (int) fi; const int i1 = std::min (i0 + 1, kMaxBands - 1);
            const float fr = fi - (float) i0;
            smoothBandGain[(size_t) b] = bandGainUser[(size_t) i0] * (1 - fr) + bandGainUser[(size_t) i1] * fr;
        }
        if (! changed) return;

        const float lo = std::max (30.0f, std::min (prm.loHz, prm.hiHz * 0.5f));
        const float hi = std::min ((float) (sr * 0.45), std::max (prm.hiHz, lo * 2.0f));
        const float ratio = std::pow (hi / lo, 1.0f / (float) (nb - 1));
        // Q: spacing-based; bandwidth knob widens/narrows overlap
        const float octPerBand = std::log2 (ratio);
        const float bwOct = octPerBand * (0.55f + 1.6f * prm.bandwidth);
        float q = std::sqrt (std::pow (2.0f, bwOct)) / (std::pow (2.0f, bwOct) - 1.0f);
        if (prm.filterMode == 1) q *= 0.65f; // cascading narrows - compensate
        q = clampf (q, 0.8f, 40.0f);
        const float formant = std::pow (2.0f, prm.formantSemis / 12.0f);

        for (int b = 0; b < nb; ++b)
        {
            auto& B = band[(size_t) b];
            const float f = lo * std::pow (ratio, (float) b);
            B.fc = f;
            for (auto& bq : B.ana) bq.setBandPass (sr, f, q);
            for (auto& bq : B.syn) bq.setBandPass (sr, f * formant, q);
            // release a bit faster in high bands for crisp consonants
            const float relScale = 1.0f - 0.4f * ((float) b / (float) nb);
            B.follow.set (sr, prm.envAttackMs, prm.envReleaseMs * relScale);
            B.carFollow.set (sr, 5.0f, 40.0f);
            // level compensation: narrower bands pass less energy
            B.makeup = (prm.filterMode == 1 ? 3.2f : 2.0f) * std::sqrt (q) * std::sqrt (20.0f / (float) nb) * 2.5f;
            // odd/even stereo spread
            const float pan = (b % 2 == 0 ? -1.0f : 1.0f) * prm.stereoSpread;
            const float ang = (pan + 1.0f) * 0.25f * kPi;
            B.panL = std::cos (ang); B.panR = std::sin (ang);
        }
        if (nb != lastBands || prm.filterMode != lastMode)
            for (auto& B : band) { for (auto& bq : B.ana) bq.reset(); for (auto& bq : B.syn) bq.reset(); }

        configured = true;
        lastBands = nb; lastLo = prm.loHz; lastHi = prm.hiHz; lastBw = prm.bandwidth; lastFormant = prm.formantSemis;
        lastMode = prm.filterMode; lastAtt = prm.envAttackMs; lastRel = prm.envReleaseMs; lastSpread = prm.stereoSpread;
    }

    void updateAutoPitch (bool voiced)
    {
        float note = (float) prm.robotNote;
        if (prm.pitchSource == 1)
        {
            detectedHz = tracker.hz;
            if (tracker.confidence > 0.5f && tracker.hz > 0) lastTracked = hzToMidi (tracker.hz);
            note = quantise (lastTracked);
        }
        synth.setAutoNote (voiced, note);
    }

    float quantise (float n) const
    {
        static const int scales[4][12] = {
            { 1,1,1,1,1,1,1,1,1,1,1,1 },
            { 1,0,1,0,1,1,0,1,0,1,0,1 },
            { 1,0,1,1,0,1,0,1,1,0,1,0 },
            { 1,0,1,0,1,0,0,1,0,1,0,0 } };
        const int sc = (int) clampf ((float) prm.scale, 0, 3);
        int best = (int) std::lround (n);
        float bestD = 1e9f;
        for (int c = (int) n - 3; c <= (int) n + 3; ++c)
        {
            const int pc = ((c - prm.key) % 12 + 12) % 12;
            if (! scales[sc][pc]) continue;
            const float d = std::fabs ((float) c - n);
            if (d < bestD) { bestD = d; best = c; }
        }
        return (float) best;
    }

    double sr = 44100;
    VocoderParams prm;
    SynthParams sprm;
    CarrierSynth synth;
    PitchTracker tracker;
    Ensemble ens;
    std::array<Band, kMaxBands> band {};
    std::array<float, kMaxBands> bandGainUser {}, smoothBandGain {};
    Biquad inHp, uvHp, uvHp2, uvLp, uvNoiseHp;
    EnvFollower gateEnv, uvEnvHi, uvEnvLo;
    Noise noise;
    std::vector<float> scratchSynth;
    float gateGain = 0, outSmooth = 1, lastTracked = 48;
    bool configured = false;
    int lastBands = -1, lastMode = -1;
    float lastLo = 0, lastHi = 0, lastBw = -1, lastFormant = -99, lastAtt = -1, lastRel = -1, lastSpread = -1;
};
} // namespace vx
