#pragma once
// The Current: Gyre's sweep clock. One per instance, evaluated once per
// control block (32 samples); the engine smooths what it produces per sample.
//
//   Swing  - the clock drives a waveform (8 shapes incl. a 16-step pattern):
//            value -1..1 moves the notches down and up around Freq
//   Rise / Fall - the clock *is* the position of the Vortex (endless sweep)
//
// Position = host grid (synced) or free-running phase, plus an `extra` offset:
//   - Whirl spins the clock faster: extra gains (mult - 1) of the normal step
//   - Anchor freezes it: extra cancels the step, so the position stands still
//   - afterwards, when synced, extra glides back to a whole cycle (~0.4 s), so
//     the sweep re-locks to the bar instead of staying off-grid
// Playhead jumps over sound are eased by PhaseGlide (Serato loop click, Nov 2026).
//
// Stereo: Linked = the right channel runs `stereoPhase` cycles ahead;
//         Counter = the right channel turns the other way (mirrored position).
//
// Strike (1.1): strike() starts the sweep again from the top of the next cycle (so
// S&H and Random pick a new value and Steps goes back to step 1). The jump is eased
// over ~50 ms. `once` rests at the end of a cycle until the next strike.

#include "Module.h"

#include <array>

namespace gyre::dsp
{

enum class CurrentShape : int { sine = 0, triangle, rampUp, rampDown, square, sampleHold, smoothRandom, steps, count };
enum class Motion : int { swing = 0, rise, fall };
inline constexpr int kMaxSteps = 16;

struct CurrentParams
{
    CurrentShape shape = CurrentShape::sine;
    Motion motion = Motion::swing;
    float rateHz = 0.4f;
    bool sync = false;
    int division = Div::bar1;
    int stepCount = 8;
    float stepGlide = 0.3f;
    std::array<float, kMaxSteps> steps {};   // 0..1
    bool counter = false;
    float stereoPhase = 0.25f;   // cycles, 0..0.5
    bool anchor = false;
    float whirl = 0.0f;          // 0..1 (already ramped)
    float whirlDepth = 0.8f;
    bool once = false;           // Strike's Once: one sweep per hit
    std::uint32_t seed = 1;
};

class Current
{
public:
    static constexpr float kMaxRateHz = 20.0f;

    void reset() noexcept
    {
        freePhase = extra = held = 0.0;
        anchored = false;
        glide.reset();
        valueL = valueR = 0.0f;
        posL = posR = 0.0;
        primed = false;
        struck = wasOnce = restNow = false;
        lockBase = 0.0;
        jumpT = -1.0;
    }

    // Start the sweep again on the next advance().
    void strike() noexcept { struck = true; }
    // With Once: wait for the first hit at the start of the sweep (a new sound, unheard).
    void rest() noexcept { restNow = true; }
    // Back to the host grid (Strike switched off, or playback starting).
    void releaseLock() noexcept { lockBase = 0.0; }

    void armGlide() noexcept { glide.arm(); }

    // Length of one clock cycle in beats when synced (a Steps cycle is one division per step).
    static double cycleBeats (const CurrentParams& p) noexcept
    {
        const double b = divisionBeats (p.division);
        return p.shape == CurrentShape::steps ? b * std::clamp (p.stepCount, 1, kMaxSteps) : b;
    }

    // The clock's base speed in cycles per second.
    static double baseRate (const CurrentParams& p, const Transport& t) noexcept
    {
        return p.sync ? t.bpm / 60.0 / cycleBeats (p) : (double) std::clamp (p.rateHz, 0.001f, kMaxRateHz);
    }

    // Whirl's speed multiplier: up to 16x, but never past kMaxRateHz.
    static double whirlMultiplier (const CurrentParams& p, double base) noexcept
    {
        const double want = std::exp2 (4.0 * (double) clamp01 (p.whirl) * (double) clamp01 (p.whirlDepth));
        return std::max (1.0, std::min (want, (double) kMaxRateHz / std::max (1.0e-6, base)));
    }

    void advance (const CurrentParams& p, const Transport& t, int n) noexcept
    {
        const double base = baseRate (p, t);
        const double inc = base / t.sampleRate;   // cycles per sample at normal speed
        const double mult = whirlMultiplier (p, base);

        // Sync or the cycle length changed: carry on from where the sweep was heading.
        const double beats = cycleBeats (p);
        const bool changed = primed && (p.sync != lastSync || (p.sync && beats != lastBeats));

        double clockPos;
        if (p.sync)
        {
            double unusedInc = 0.0;
            clockPos = glide.process (t.ppq / beats, t.beatsPerSample() / beats, n, t.sampleRate, unusedInc);
            if (changed) extra = lastPos - clockPos;
        }
        else
        {
            glide.reset();
            if (changed) { freePhase = lastPos; extra = 0.0; }
            clockPos = freePhase;
            freePhase += inc * n;
            if (freePhase > 1.0e6) freePhase -= std::floor (freePhase);
        }

        // Anchor / Whirl / re-lock act on `extra`.
        if (p.anchor)
        {
            // Stand still: hold the position exactly where it was when the anchor dropped.
            if (! anchored) held = clockPos + extra;
            extra = held - clockPos;
        }
        else if (mult > 1.0)
            extra += (mult - 1.0) * inc * n;        // spin faster
        else if (p.sync && extra != 0.0 && ! p.once)
        {
            // Whole cycles: back on the grid (or, after a Strike, on the hit).
            const double target = lockBase + std::round (extra - lockBase);
            extra = target + (extra - target) * std::exp (-(double) n / (0.4 * t.sampleRate));
            if (std::abs (extra - target) < 1.0e-6) extra = target;
        }
        if (! p.sync && std::abs (extra) > 1.0e6) extra -= std::floor (extra);

        // Strike: from here the clock counts from the hit. Anchored, a hit does nothing.
        if (p.once && ! wasOnce) onceEnd = std::floor (clockPos + extra) + 1.0;   // finish this sweep, then wait
        if (p.once && restNow) { extra = std::ceil (clockPos + extra - 1.0e-6) - clockPos; onceEnd = clockPos + extra; }
        restNow = false;
        wasOnce = p.once;
        const bool jump = struck && ! p.anchor;
        struck = false;
        const double before = clockPos + extra;
        if (jump)
        {
            const double start = std::ceil (before - 1.0e-6);
            extra = start - clockPos;
            lockBase = extra;
            onceEnd = start + 1.0;
        }
        else if (p.once && ! p.anchor && before > onceEnd)
            extra = onceEnd - clockPos;                     // the sweep is over: rest here

        anchored = p.anchor;
        const double pos = clockPos + extra;
        const bool resting = p.once && pos >= onceEnd;
        lastPos = pos + (p.anchor || resting ? 0.0 : inc * mult * n);
        lastSync = p.sync;
        lastBeats = beats;
        primed = true;

        // Direction and stereo.
        const double dir = p.motion == Motion::fall ? -1.0 : 1.0;
        const double oldPosL = posL;
        const float oldL = valueL, oldR = valueR;
        posL = dir * pos;
        posR = p.counter ? -posL + (double) p.stereoPhase : posL + (double) p.stereoPhase;
        valueL = shapeAt (p, posL);
        valueR = shapeAt (p, posR);

        // Ease the jump: carry what was playing over into the new sweep for a moment
        // (critically damped, tau 12 ms). Swing eases the value, the Vortex its position.
        if (jump)
        {
            jumpT = 0.0;
            jumpL = oldL - valueL;
            jumpR = oldR - valueR;
            jumpPos = oldPosL - posL;
            jumpPos -= std::round (jumpPos);   // the short way round
        }
        if (jumpT >= 0.0)
        {
            const double x = jumpT / 0.012;
            const double k = (1.0 + x) * std::exp (-x);
            valueL += (float) k * jumpL;
            valueR += (float) k * jumpR;
            posL += k * jumpPos;
            posR += p.counter ? -k * jumpPos : k * jumpPos;
            jumpT += n / t.sampleRate;
            if (k < 1.0e-4) jumpT = -1.0;
        }
        speedHz = (float) (p.anchor || resting ? 0.0 : base * mult);
    }

    // Swing values (-1..1) and Vortex positions (cycles) at the block start.
    float valueLeft() const noexcept  { return valueL; }
    float valueRight() const noexcept { return valueR; }
    double positionLeft() const noexcept  { return posL; }
    double positionRight() const noexcept { return posR; }
    float speed() const noexcept { return speedHz; }   // effective cycles / s (UI)

    static float shapeAt (const CurrentParams& p, double pos) noexcept
    {
        const auto cycle = (std::int64_t) std::floor (pos);
        const float ph = (float) (pos - std::floor (pos));
        switch (p.shape)
        {
            case CurrentShape::sine:     return std::sin (kTwoPi * ph);
            case CurrentShape::triangle: return 1.0f - 4.0f * std::abs (ph - 0.5f);
            case CurrentShape::rampUp:   return softRamp (ph);
            case CurrentShape::rampDown: return -softRamp (ph);
            case CurrentShape::square:   return std::tanh (6.0f * std::sin (kTwoPi * ph)) / std::tanh (6.0f);
            case CurrentShape::sampleHold:
            {
                // Held values, with a short (5%) glide into each new one so the notches never jump.
                const float a = 2.0f * hash01 (p.seed ^ 0x51u, (std::uint32_t) (cycle - 1)) - 1.0f;
                const float b = 2.0f * hash01 (p.seed ^ 0x51u, (std::uint32_t) cycle) - 1.0f;
                const float g = std::min (1.0f, ph / 0.05f);
                return a + (0.5f - 0.5f * std::cos (kPi * g)) * (b - a);
            }
            case CurrentShape::smoothRandom:
            {
                const float a = 2.0f * hash01 (p.seed ^ 0x52u, (std::uint32_t) cycle) - 1.0f;
                const float b = 2.0f * hash01 (p.seed ^ 0x52u, (std::uint32_t) (cycle + 1)) - 1.0f;
                return a + (0.5f - 0.5f * std::cos (kPi * ph)) * (b - a);
            }
            case CurrentShape::steps:    return stepValue (p, ph);
            case CurrentShape::count:    break;
        }
        return 0.0f;
    }

    // The step pattern: each step holds its value, then glides (cosine) into the next
    // one over the last `stepGlide` of the step. Even at 0% glide the move takes 3% of
    // a step, so the notches never jump.
    static float stepValue (const CurrentParams& p, float ph) noexcept
    {
        const int count = std::clamp (p.stepCount, 1, kMaxSteps);
        const float x = ph * (float) count;
        const int i = std::min (count - 1, (int) x);
        const float frac = x - (float) i;
        const float cur = p.steps[(size_t) i], nxt = p.steps[(size_t) ((i + 1) % count)];
        const float glideLen = std::max (0.03f, clamp01 (p.stepGlide));
        const float g = clamp01 ((frac - (1.0f - glideLen)) / glideLen);
        const float v = cur + (0.5f - 0.5f * std::cos (kPi * g)) * (nxt - cur);
        return 2.0f * v - 1.0f;
    }

private:
    // A ramp whose reset is rounded off over the last 4% of the cycle (a pure saw
    // would drag every notch across the spectrum in one sample).
    static float softRamp (float ph) noexcept
    {
        constexpr float edge = 0.04f;
        if (ph < 1.0f - edge) return -1.0f + 2.0f * ph / (1.0f - edge);
        const float g = (ph - (1.0f - edge)) / edge;
        return 1.0f - 2.0f * (0.5f - 0.5f * std::cos (kPi * g));
    }

    double freePhase = 0.0, extra = 0.0, lastPos = 0.0, lastBeats = 0.0, held = 0.0;
    bool lastSync = false, primed = false, anchored = false;
    bool struck = false, wasOnce = false, restNow = false;          // Strike
    double lockBase = 0.0, onceEnd = 0.0;
    double jumpT = -1.0, jumpPos = 0.0;            // seconds since the last strike's jump, -1 = none
    float jumpL = 0.0f, jumpR = 0.0f;
    PhaseGlide glide;
    double posL = 0.0, posR = 0.0;
    float valueL = 0.0f, valueR = 0.0f, speedHz = 0.0f;
};

} // namespace gyre::dsp
