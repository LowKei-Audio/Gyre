// Tests for the 1.1 units: Tuned Sweep (Tuner.h) and Strike (Strike.h, Current::strike).

#include "TestUtil.h"
#include "dsp/Current.h"
#include "dsp/GyreEngine.h"
#include "dsp/Strike.h"
#include "dsp/Tuner.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdio>
#include <vector>

using namespace gyre::dsp;
using namespace testutil;

namespace
{
// The tallest peak of the phased response within 1.5 semitones of `hz`, on a 1 cent grid.
double peakNear (const TuneParams& p, double centreLog, double hz)
{
    float off[kMaxStages], cut[kMaxStages];
    stageOffsets (p.character, p.stages, p.spread, p.seed, off);
    for (int i = 0; i < p.stages; ++i) cut[i] = std::exp2 ((float) centreLog + off[i]);
    double best = -1.0, at = 0.0;
    for (int k = -150; k <= 150; ++k)
    {
        const double f = hz * std::exp2 (k / 1200.0);
        const auto y = coreResponse (cut, p.stages, p.feedback, f, kFs);
        const double re = p.blend == 0 ? 1.0 + y.re : p.blend == 1 ? 1.0 - y.re : y.re;
        const double im = p.blend == 1 ? -y.im : y.im;
        const double m = re * re + im * im;
        if (m > best) { best = m; at = f; }
    }
    return at;
}
double cents (double a, double b) { return 1200.0 * std::log2 (a / b); }
} // namespace

TEST_CASE ("Tuner: the resonance lands on the note")
{
    double worst = 0.0;
    int n = 0;
    for (auto ch : { Character::clean, Character::classic, Character::vibe, Character::deep })
        for (int stages : { 4, 6, 8, 12, 16, 24 })
            for (float fb : { 0.6f, 0.9f, -0.75f, -0.9f })
                for (int blend : { 0, 1, 2 })
                    for (int note : { 45, 57, 69, 81, 93 })
                    {
                        // Weaker feedback against the blend makes a plateau, not a pitch: nothing to tune.
                        if (std::abs (fb) < 0.7f && blend == 1) continue;
                        TuneParams p;
                        p.on = true; p.character = ch; p.stages = stages; p.feedback = fb; p.blend = blend;
                        p.spread = ch == Character::vibe ? 0.4f : 0.05f; p.scale = kNumScales - 1;
                        Tuner t;
                        t.prepare (kFs);
                        t.setParams (p, 32);
                        const double hz = std::exp2 (Tuner::noteLog2Hz (note));
                        const double c = std::abs (cents (peakNear (p, t.centreForNote (note), hz), hz));
                        if (c > worst) { worst = c; std::printf ("    char %d stages %d fb %.2f blend %d note %d: %.1f cents\n", (int) ch, stages, fb, blend, note, c); }
                        ++n;
                    }
    std::printf ("  tuned peak: worst %.1f cents over %d settings\n", worst, n);
    REQUIRE (worst <= 12.0);
}

TEST_CASE ("Tuner: off returns the sweep untouched, and a held sweep settles on a scale note")
{
    Tuner t;
    t.prepare (kFs);
    TuneParams p;
    for (int b = 0; b < 100; ++b)
    {
        const float raw = 9.0f + 0.01f * (float) b;
        t.setParams (p, 32);
        REQUIRE (t.process (0, 0, raw, 1.0f, 32) == raw);
    }
    p.on = true; p.key = 9; p.scale = 3; p.feedback = 0.85f; p.stages = 8; p.spread = 0.0f;   // A minor pentatonic
    for (float raw = 7.0f; raw < 12.0f; raw += 0.137f)
    {
        float y = 0.0f;
        for (int b = 0; b < 700; ++b) { t.setParams (p, 32); y = t.process (0, 0, raw, 1.0f, 32); }
        const int note = t.midiNote();
        REQUIRE (Tuner::inScale (note, 9, 3));
        REQUIRE (std::abs (y - (float) t.centreForNote (note)) < 0.003f);   // within 4 cents
        REQUIRE (std::abs (y - raw) < 0.35f);                              // and it is a near one
    }
}

TEST_CASE ("Tuner: Glide 0 dwells on notes, Glide 100 keeps sweeping, neither jumps")
{
    float dwell[2] {}, biggest[2] {};
    for (int g = 0; g < 2; ++g)
    {
        Tuner t;
        t.prepare (kFs);
        TuneParams p;
        p.on = true; p.scale = 3; p.stages = 8; p.spread = 0.0f; p.feedback = 0.8f; p.glide = (float) g;
        float last = 0.0f;
        int on = 0, total = 0;
        for (int b = 0; b < 6000; ++b)
        {
            const float raw = 9.6f + 1.5f * std::sin (kTwoPi * 0.35f * (float) b * 32.0f / (float) kFs);
            t.setParams (p, 32);
            const float y = t.process (0, 0, raw, 1.0f, 32);
            if (b > 200)
            {
                biggest[g] = std::max (biggest[g], std::abs (y - last));
                ++total;
                on += std::abs (y - (float) t.centreForNote (t.midiNote())) < 0.025f ? 1 : 0;   // 30 cents
            }
            last = y;
        }
        dwell[g] = (float) on / (float) total;
    }
    std::printf ("  on a note: steps %.0f%%, lean %.0f%% of the time; biggest move per block %.3f / %.3f oct\n",
                 100 * dwell[0], 100 * dwell[1], biggest[0], biggest[1]);
    REQUIRE (dwell[0] > 0.75f);
    REQUIRE (dwell[1] < dwell[0] - 0.2f);
    REQUIRE (biggest[0] < 0.1f);
}

TEST_CASE ("Strike: one trigger per hit, none in a steady tone or between hits")
{
    for (float bpm : { 90.0f, 174.0f })
    {
        StrikeDetector d;
        int hits = 0;
        const double beat = 60.0 / bpm / 2.0;   // eighths
        const int blocks = (int) (8.0 * kFs / 32.0);
        for (int b = 0; b < blocks; ++b)
        {
            const double t = b * 32.0 / kFs, in = std::fmod (t, beat);
            const float drum = 0.7f * (float) std::exp (-in / 0.045);
            const float wobble = 0.02f * (float) std::abs (std::sin (t * 300.0));
            hits += d.advance (drum + wobble, 0.5f, 32, kFs) ? 1 : 0;
        }
        const int expected = (int) std::ceil (8.0 / beat);
        std::printf ("  %.0f bpm eighths: %d hits, %d expected\n", bpm, hits, expected);
        REQUIRE (std::abs (hits - expected) <= 1);
    }
    StrikeDetector d;
    int hits = 0;
    for (int b = 0; b < 6000; ++b)
        hits += d.advance (0.5f * std::abs (std::sin (0.21f * (float) b)), 0.5f, 32, kFs) ? 1 : 0;   // a held low note's peaks
    std::printf ("  held tone: %d hits\n", hits);
    REQUIRE (hits <= 1);
}

TEST_CASE ("Strike: Restart starts the sweep again, eased, free and synced")
{
    for (bool sync : { false, true })
        for (auto motion : { Motion::swing, Motion::rise })
        {
            Current c;
            CurrentParams p;
            p.motion = motion; p.shape = CurrentShape::rampDown; p.rateHz = 0.7f; p.sync = sync; p.stereoPhase = 0.0f;
            Transport t;
            t.sampleRate = kFs; t.playing = true;
            float last = 0.0f;
            double lastPos = 0.0;
            float biggest = 0.0f;
            double biggestPos = 0.0;
            for (int b = 0; b < 1000; ++b)
            {
                if (b == 437) c.strike();
                c.advance (p, t, 32);
                if (b > 0)
                {
                    double dp = c.positionLeft() - lastPos;
                    dp -= std::round (dp);
                    biggest = std::max (biggest, std::abs (c.valueLeft() - last));
                    biggestPos = std::max (biggestPos, std::abs (dp));
                }
                last = c.valueLeft(); lastPos = c.positionLeft();
                t.ppq += t.beatsPerSample() * 32;
                if (b == 437 + 240)   // 160 ms later the ease is long over: the ramp is 160 ms past its top
                {
                    const double cyc = (sync ? 0.5 : 0.7) * 240.0 * 32.0 / kFs;
                    const double ph = c.positionLeft() - std::floor (c.positionLeft());
                    REQUIRE (std::abs (ph - cyc) < 0.003);
                }
            }
            if (motion == Motion::swing) REQUIRE (biggest < 0.12f);
            else                         REQUIRE (biggestPos < 0.03);
            // Synced, the sweep stays on the hit instead of sliding back to the bar.
            if (sync)
            {
                const double want = std::fmod (0.5 * (999 - 437) * 32.0 / kFs, 1.0);
                REQUIRE (std::abs (c.positionLeft() - std::floor (c.positionLeft()) - want) < 0.003);
            }
        }
}

TEST_CASE ("Strike: Once plays one sweep per hit, then rests; releaseLock returns to the grid")
{
    Current c;
    CurrentParams p;
    p.shape = CurrentShape::rampDown; p.rateHz = 2.0f; p.once = true; p.stereoPhase = 0.0f;
    Transport t;
    t.sampleRate = kFs;
    auto run = [&] (double seconds) { for (int b = 0; b < (int) (seconds * kFs / 32); ++b) { c.advance (p, t, 32); t.ppq += t.beatsPerSample() * 32; } };
    run (1.0);
    const float rest = c.valueLeft();
    REQUIRE (c.speed() == 0.0f);
    run (0.7);
    REQUIRE (c.valueLeft() == rest);
    c.strike();
    run (0.25);
    REQUIRE (std::abs (c.valueLeft()) < 0.1f);      // half way down
    run (0.5);
    REQUIRE (c.valueLeft() == rest);
    REQUIRE (c.speed() == 0.0f);

    Current d;
    CurrentParams q;
    q.sync = true; q.division = Div::bar1;
    t.ppq = 0.0;
    for (int b = 0; b < 500; ++b) { d.advance (q, t, 32); t.ppq += t.beatsPerSample() * 32; }
    d.strike();
    for (int b = 0; b < 500; ++b) { d.advance (q, t, 32); t.ppq += t.beatsPerSample() * 32; }
    d.releaseLock();
    for (int b = 0; b < 15000; ++b) { d.advance (q, t, 32); t.ppq += t.beatsPerSample() * 32; }
    const double grid = (t.ppq - t.beatsPerSample() * 32) / 4.0, off = d.positionLeft() - grid;
    REQUIRE (std::abs (off - std::round (off)) < 1.0e-5);
}
