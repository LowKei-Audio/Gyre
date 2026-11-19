#pragma once
// The phaser core: a chain of up to 24 first-order allpass stages with a
// feedback loop around it.
//
//   u = x + feedback * sat(y[n-1])          (saturator slope <= 1: never runs away)
//   y = AP_N( ... AP_2( AP_1(u) ) )
//
// Each stage is a topology-preserving (TPT) one-pole allpass, so its cutoff can
// be swept every sample without zipper or instability. Stage cutoffs sit around
// a centre frequency at offsets set by the Character, the Spread and a seeded
// component tolerance (stageOffsets, shared with the UI so the drawn response is
// exactly what the audio does).
//
// The core only produces y; how y meets the dry signal (Phase, Inverse,
// Vibrato) is decided by GyreEngine.

#include "Primitives.h"

#include <array>

namespace gyre::dsp
{

inline constexpr int kMaxStages = 24;

enum class Character : int { clean = 0, classic, vibe, deep, count };
inline constexpr int kStageCounts[] = { 2, 4, 6, 8, 10, 12, 16, 20, 24 };
inline constexpr int kNumStageChoices = (int) (sizeof (kStageCounts) / sizeof (kStageCounts[0]));
inline int stagesFromChoice (int choice) noexcept { return kStageCounts[std::clamp (choice, 0, kNumStageChoices - 1)]; }

// How each character colours the core (besides its stage pattern).
struct CharacterTraits
{
    float tolerance;     // +- octaves of seeded per-stage mismatch (analogue parts)
    float loopDrive;     // saturation inside the feedback loop
    float lagUpMs, lagDownMs;   // photocell-style lag on the sweep (0 = none)
};
inline CharacterTraits traits (Character c) noexcept
{
    switch (c)
    {
        case Character::classic: return { 0.07f, 0.55f, 0.0f, 0.0f };
        case Character::vibe:    return { 0.05f, 0.35f, 9.0f, 70.0f };
        case Character::deep:    return { 0.03f, 0.25f, 0.0f, 0.0f };
        case Character::clean:
        case Character::count:   break;
    }
    return { 0.0f, 0.12f, 0.0f, 0.0f };
}

// Offsets (in octaves, relative to the centre frequency) of every stage.
//   Clean / Classic : evenly spread over Spread * 3 octaves (0 = all stages equal:
//                     the deepest, sharpest notches)
//   Vibe            : the Uni-Vibe's very unequal stage capacitors (15n, 220n,
//                     470n, 4n7), repeated, narrowed or widened by Spread
//   Deep            : two interleaved families an octave or more apart
// A seeded tolerance is added per stage (same seed = same "unit").
inline void stageOffsets (Character c, int stages, float spread, std::uint32_t seed, float* out) noexcept
{
    stages = std::clamp (stages, 1, kMaxStages);
    spread = clamp01 (spread);
    const float tol = traits (c).tolerance;
    for (int i = 0; i < stages; ++i)
    {
        float o = 0.0f;
        switch (c)
        {
            case Character::vibe:
            {
                static constexpr float pattern[4] = { 1.80f, -2.09f, -3.19f, 3.47f };   // log2 of 1/C, centred
                const int cycle = i / 4;
                o = pattern[i % 4] * (0.25f + 0.5f * spread) + 0.11f * (float) cycle;
                break;
            }
            case Character::deep:
            {
                const float half = 0.5f + 1.5f * spread;
                const float pos = stages > 2 ? (float) (i / 2) / (float) std::max (1, stages / 2 - 1) - 0.5f : 0.0f;
                o = ((i & 1) ? half : -half) + 0.6f * spread * pos;
                break;
            }
            case Character::clean:
            case Character::classic:
            case Character::count:
                o = stages > 1 ? 3.0f * spread * ((float) i / (float) (stages - 1) - 0.5f) : 0.0f;
                break;
        }
        if (tol > 0.0f) o += tol * (2.0f * hash01 (seed * 2654435761u + 0x6a09u, (std::uint32_t) i) - 1.0f);
        out[i] = o;
    }
}

// Level trim for the phased sound. A feedback loop lifts the average level (towards
// 1 / sqrt(1 - fb^2)); this pulls it back so turning Feedback changes the colour,
// not mostly the volume. Shared with the UI's response ring.
inline float feedbackCompensation (float fb) noexcept { return std::sqrt (1.0f - 0.6f * fb * fb); }

// The blend of x and y: (x + y) or (x - y) at -3 dB, so the average level matches
// the input (two equal, uncorrelated-phase signals add in power), and the notches
// still cancel completely.
inline constexpr float kBlendGain = 0.70710678f;

// Complex response of the core at frequency hz (for the UI and the tests):
// y/x of the allpass chain inside the feedback loop. Linear model (no saturation).
struct Complex { double re = 0.0, im = 0.0; };
inline Complex coreResponse (const float* cutoffHz, int stages, float feedback, double hz, double fs) noexcept
{
    // Bilinear allpass A(z) = (a + z^-1) / (1 + a z^-1), a = (g - 1) / (g + 1), g = tan(pi fc / fs).
    const double w = 2.0 * 3.14159265358979323846 * hz / fs;
    const double zr = std::cos (w), zi = -std::sin (w);   // z^-1
    double hr = 1.0, hi = 0.0;
    for (int i = 0; i < stages; ++i)
    {
        const double g = std::tan (3.14159265358979323846 * std::clamp ((double) cutoffHz[i], 5.0, 0.45 * fs) / fs);
        const double a = (g - 1.0) / (g + 1.0);
        const double nr = a + zr, ni = zi;              // a + z^-1
        const double dr = 1.0 + a * zr, di = a * zi;     // 1 + a z^-1
        const double den = dr * dr + di * di;
        const double sr = (nr * dr + ni * di) / den, si = (ni * dr - nr * di) / den;
        const double tr = hr * sr - hi * si, ti = hr * si + hi * sr;
        hr = tr; hi = ti;
    }
    // Feedback with one sample of delay: H / (1 - fb z^-1 H).
    const double lr = 1.0 - feedback * (zr * hr - zi * hi), li = -feedback * (zr * hi + zi * hr);
    const double den = lr * lr + li * li;
    return { (hr * lr + hi * li) / den, (hi * lr - hr * li) / den };
}

// ---------------------------------------------------------------------------
class PhaserCore
{
public:
    void prepare (double sampleRate) noexcept
    {
        fs = (float) sampleRate;
        dc.prepare (sampleRate);
        reset();
    }

    void reset() noexcept
    {
        s.fill (0.0f);
        fbState = 0.0f;
        dc.reset();
    }

    // New stage gains G for the end of the next `n` samples; ramped linearly from
    // the current ones so a sweep never steps.
    void setCutoffs (const float* hz, int stages, int n, bool snap) noexcept
    {
        numStages = std::clamp (stages, 1, kMaxStages);
        const float inv = 1.0f / (float) std::max (1, n);
        for (int i = 0; i < numStages; ++i)
        {
            const float f = std::clamp (hz[i], 10.0f, 0.45f * fs);
            const float g = std::tan (kPi * f / fs);
            const float target = g / (1.0f + g);
            if (snap) G[(size_t) i] = target;
            dG[(size_t) i] = (target - G[(size_t) i]) * inv;
        }
    }

    // A stage count change: stages that come into use start from silence, which
    // is exactly an allpass at rest (the engine fades the change in).
    void clearFrom (int stage) noexcept
    {
        for (int i = std::max (0, stage); i < kMaxStages; ++i) s[(size_t) i] = 0.0f;
    }

    // One sample: u = x + fb * sat(y[n-1]), y = allpass chain(u).
    float tick (float x, float feedback, float loopDrive) noexcept
    {
        float u = x + feedback * fbState;
        for (int i = 0; i < numStages; ++i)
        {
            float& g = G[(size_t) i];
            g += dG[(size_t) i];
            // TPT one-pole: lp = v + s, ap = 2 lp - u.
            const float v = (u - s[(size_t) i]) * g;
            const float lp = v + s[(size_t) i];
            s[(size_t) i] = flushDenormal (lp + v);
            u = 2.0f * lp - u;
        }
        fbState = saturate (dc.process (u), loopDrive);
        return u;
    }

private:
    float fs = 48000.0f;
    int numStages = 6;
    std::array<float, kMaxStages> G {}, dG {}, s {};
    float fbState = 0.0f;
    DcBlocker dc;
};

} // namespace gyre::dsp
