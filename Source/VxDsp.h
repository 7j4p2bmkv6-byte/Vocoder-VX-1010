// VX-1010 Vocoder - Norrsken instrument suite
// Small, dependency-free DSP building blocks (no JUCE needed, so the engine can be unit tested).
#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <array>
#include <vector>

namespace vx
{
constexpr float kPi    = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;

inline float clampf (float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float dbToGain (float db)                 { return std::pow (10.0f, db * 0.05f); }
inline float midiToHz (float note)               { return 440.0f * std::pow (2.0f, (note - 69.0f) / 12.0f); }
inline float hzToMidi (float hz)                 { return 69.0f + 12.0f * std::log2 (std::max (hz, 1.0f) / 440.0f); }

// One-pole smoothing coefficient for a time constant in milliseconds.
inline float onePoleCoeff (float ms, double sr)
{
    if (ms <= 0.0f) return 0.0f;
    return (float) std::exp (-1.0 / (ms * 0.001 * sr));
}

// ---------------------------------------------------------------------------------------------
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float z1 = 0, z2 = 0;

    inline float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() { z1 = z2 = 0; }

    // RBJ band-pass, 0 dB peak gain
    void setBandPass (double sr, float f, float q)
    {
        f = clampf (f, 10.0f, (float) (sr * 0.45));
        const double w0 = 2.0 * 3.141592653589793 * f / sr;
        const double alpha = std::sin (w0) / (2.0 * q);
        const double a0 = 1.0 + alpha;
        b0 = (float) (alpha / a0); b1 = 0.0f; b2 = (float) (-alpha / a0);
        a1 = (float) (-2.0 * std::cos (w0) / a0); a2 = (float) ((1.0 - alpha) / a0);
    }
    void setHighPass (double sr, float f, float q = 0.7071f)
    {
        f = clampf (f, 10.0f, (float) (sr * 0.45));
        const double w0 = 2.0 * 3.141592653589793 * f / sr, c = std::cos (w0);
        const double alpha = std::sin (w0) / (2.0 * q), a0 = 1.0 + alpha;
        b0 = (float) ((1.0 + c) * 0.5 / a0); b1 = (float) (-(1.0 + c) / a0); b2 = b0;
        a1 = (float) (-2.0 * c / a0); a2 = (float) ((1.0 - alpha) / a0);
    }
    void setLowPass (double sr, float f, float q = 0.7071f)
    {
        f = clampf (f, 10.0f, (float) (sr * 0.45));
        const double w0 = 2.0 * 3.141592653589793 * f / sr, c = std::cos (w0);
        const double alpha = std::sin (w0) / (2.0 * q), a0 = 1.0 + alpha;
        b0 = (float) ((1.0 - c) * 0.5 / a0); b1 = (float) ((1.0 - c) / a0); b2 = b0;
        a1 = (float) (-2.0 * c / a0); a2 = (float) ((1.0 - alpha) / a0);
    }
};

// ---------------------------------------------------------------------------------------------
struct Noise
{
    uint32_t s = 0x12345678u;
    inline float next() // white, -1..1
    {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        return (float) (int32_t) s * (1.0f / 2147483648.0f);
    }
};

// ---------------------------------------------------------------------------------------------
// Envelope follower with separate attack / release.
struct EnvFollower
{
    float env = 0, att = 0, rel = 0;
    void set (double sr, float attackMs, float releaseMs) { att = onePoleCoeff (attackMs, sr); rel = onePoleCoeff (releaseMs, sr); }
    inline float process (float x)
    {
        const float r = std::fabs (x);
        const float c = r > env ? att : rel;
        env = c * env + (1.0f - c) * r;
        return env;
    }
};

// ---------------------------------------------------------------------------------------------
// PolyBLEP helper for band-limited saw / pulse.
inline float polyBlep (float t, float dt)
{
    if (t < dt)        { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

// ---------------------------------------------------------------------------------------------
// Simple YIN pitch tracker running on a 4x decimated signal (cheap enough for the audio thread).
class PitchTracker
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate / kDecim;
        buf.assign (kWin + kMaxLag + 8, 0.0f);
        diff.assign (kMaxLag + 2, 0.0f);
        lp.setLowPass (sampleRate, 1000.0f);
        lp2.setLowPass (sampleRate, 1000.0f);
        writePos = 0; decimCount = 0; hopCount = 0; acc = 0;
        hz = 0; confidence = 0;
    }

    inline void push (float x)
    {
        acc = lp2.process (lp.process (x));
        if (++decimCount < kDecim) return;
        decimCount = 0;
        // shift-in (buffer is small, use ring with linearised copy at analysis time)
        buf[(size_t) writePos] = acc;
        writePos = (writePos + 1) % (int) buf.size();
        if (++hopCount >= kHop) { hopCount = 0; analyse(); }
    }

    float hz = 0;          // last detected frequency (0 = none)
    float confidence = 0;  // 0..1

private:
    static constexpr int kDecim = 4, kWin = 400, kMaxLag = 260, kHop = 128;
    double sr = 11025.0;
    std::vector<float> buf, diff, lin;
    Biquad lp, lp2;
    int writePos = 0, decimCount = 0, hopCount = 0;
    float acc = 0;

    void analyse()
    {
        const int n = (int) buf.size();
        lin.resize ((size_t) n);
        for (int i = 0; i < n; ++i) lin[(size_t) i] = buf[(size_t) ((writePos + i) % n)];

        const int minLag = std::max (2, (int) (sr / 900.0));
        const int maxLag = std::min (kMaxLag, (int) (sr / 65.0));
        float energy = 0;
        for (int i = 0; i < kWin; ++i) energy += lin[(size_t) i] * lin[(size_t) i];
        if (energy < 1e-6f) { hz = 0; confidence = 0; return; }

        diff[0] = 1.0f;
        float running = 0;
        int best = -1;
        for (int tau = 1; tau <= maxLag; ++tau)
        {
            float d = 0;
            for (int i = 0; i < kWin; ++i)
            {
                const float v = lin[(size_t) i] - lin[(size_t) (i + tau)];
                d += v * v;
            }
            running += d;
            diff[(size_t) tau] = running > 0 ? d * (float) tau / running : 1.0f;
        }
        for (int tau = minLag; tau <= maxLag; ++tau)
        {
            if (diff[(size_t) tau] < 0.15f)
            {
                while (tau + 1 <= maxLag && diff[(size_t) (tau + 1)] < diff[(size_t) tau]) ++tau;
                best = tau; break;
            }
        }
        if (best < 0) { confidence = 0; return; }

        float t = (float) best;
        if (best > 1 && best < maxLag)
        {
            const float s0 = diff[(size_t) (best - 1)], s1 = diff[(size_t) best], s2 = diff[(size_t) (best + 1)];
            const float den = s0 + s2 - 2 * s1;
            if (std::fabs (den) > 1e-9f) t += 0.5f * (s0 - s2) / den;
        }
        hz = (float) (sr / t);
        confidence = clampf (1.0f - diff[(size_t) best], 0.0f, 1.0f);
    }
};

// ---------------------------------------------------------------------------------------------
// Classic BBD-style string/choir ensemble: three modulated delay taps, two LFOs (slow + fast).
class Ensemble
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        line.assign ((size_t) (sampleRate * 0.05) + 4, 0.0f);
        w = 0; slow = 0; fast = 0;
    }
    inline void process (float in, float amount, float& outL, float& outR)
    {
        line[(size_t) w] = in;
        const int n = (int) line.size();
        slow += 0.63f / (float) sr; if (slow >= 1) slow -= 1;
        fast += 6.3f / (float) sr;  if (fast >= 1) fast -= 1;
        float taps[3];
        for (int k = 0; k < 3; ++k)
        {
            const float ph = (float) k / 3.0f;
            const float dMs = 8.0f + 3.0f * std::sin (kTwoPi * (slow + ph)) + 0.35f * std::sin (kTwoPi * (fast + ph));
            float d = dMs * 0.001f * (float) sr;
            float rp = (float) w - d; while (rp < 0) rp += (float) n;
            const int i0 = (int) rp; const float fr = rp - (float) i0;
            const float a = line[(size_t) i0], b = line[(size_t) ((i0 + 1) % n)];
            taps[k] = a + fr * (b - a);
        }
        w = (w + 1) % n;
        const float wetL = 0.66f * taps[0] + 0.33f * taps[1] + 0.5f * taps[2];
        const float wetR = 0.33f * taps[0] + 0.66f * taps[1] + 0.5f * taps[2];
        const float dry = 1.0f - 0.5f * amount;
        outL = in * dry + wetL * amount;
        outR = in * dry + wetR * amount;
    }
private:
    double sr = 44100;
    std::vector<float> line;
    int w = 0;
    float slow = 0, fast = 0;
};
} // namespace vx
