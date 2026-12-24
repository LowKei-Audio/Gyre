#pragma once
// Strike (1.1): hits play the sweep. A small onset detector listens to the input or
// to the Key (sidechain) once per control block (0.7 ms) and fires on every hit.
// What a hit does is up to the mode:
//   Restart  the sweep starts again from the beginning (Current::strike)
//   Once     each hit plays exactly one sweep, then it waits
//   Throw    the notches are thrown up (or down) and fall back
// The STRIKE pad, automation and a MIDI note fire the same way in any mode.

#include "Primitives.h"

namespace gyre::dsp
{

enum class StrikeMode : int { off = 0, restart, once, throwIt };

class StrikeDetector
{
public:
    void reset() noexcept { fast = slow = 0.0f; wait = 0; armed = true; }

    // peak = this block's peak level. sens 0..1. True on the block where a hit starts.
    bool advance (float peak, float sens, int n, double fs) noexcept
    {
        const float dt = (float) n / (float) fs;
        fast = std::max (peak, fast * std::exp (-dt / 0.030f));
        // The background the hit has to rise out of: slow to rise, quicker to forget.
        slow += (fast - slow) * (1.0f - std::exp (-dt / (fast > slow ? 0.060f : 0.110f)));
        wait = std::max (0, wait - n);
        const float s = clamp01 (sens);
        const float ratio = 3.2f - 2.0f * s;                          // how far above the background
        const float floorLevel = dbToGain (-18.0f - 32.0f * s);       // and how loud at least
        if (fast < slow * 1.12f) armed = true;
        if (! armed || wait > 0 || fast < floorLevel || fast < slow * ratio) return false;
        armed = false;
        wait = (int) (0.070 * fs);   // never twice for one hit
        return true;
    }

private:
    float fast = 0.0f, slow = 0.0f;
    int wait = 0;
    bool armed = true;
};

// 0..1: up in a few milliseconds on a hit, then an even fall. Drives Throw and the
// Strike modulation source.
class StrikeEnv
{
public:
    void reset() noexcept { level = smooth = 0.0f; rising = false; }
    static constexpr float kRise = 0.008f;   // seconds: fast enough to feel instant, slow enough not to tick
    void hit() noexcept { rising = true; }

    float advance (float fallSeconds, int n, double fs) noexcept
    {
        const float dt = (float) n / (float) fs;
        if (rising)
        {
            level += (1.03f - level) * (1.0f - std::exp (-dt / kRise));
            if (level >= 1.0f) { level = 1.0f; rising = false; }
        }
        else
        {
            level *= std::exp (-dt * 3.0f / std::max (0.02f, fallSeconds));   // -26 dB at Fall
            if (level < 1.0e-5f) level = 0.0f;
        }
        smooth += (level - smooth) * (1.0f - std::exp (-dt / 0.006f));        // rounds the corners
        if (level == 0.0f && smooth < 1.0e-5f) smooth = 0.0f;
        return smooth;
    }

private:
    float level = 0.0f, smooth = 0.0f;
    bool rising = false;
};

} // namespace gyre::dsp
