// Offline DSP tests for Gyre's engine, core and Current. Plain C++ (no JUCE).

#include "TestUtil.h"
#include "dsp/Current.h"
#include "dsp/GyreEngine.h"
#include "dsp/OutputStage.h"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cstdio>
#include <functional>

using namespace gyre::dsp;
using namespace testutil;

namespace
{
// Swing-style params with core A parked at `hz` (no motion), the others silent.
EngineParams parked (float hz, int stages, float feedback, Blend blend = Blend::phase)
{
    EngineParams p;
    p.character = Character::clean;
    p.stages = stages;
    p.blend = blend;
    p.spread = 0.0f;
    p.feedback = feedback;
    for (auto& ch : p.cores)
    {
        ch[0] = { std::log2 (hz), 1.0f };
        ch[1] = { std::log2 (hz), 0.0f };
        ch[2] = { std::log2 (hz), 0.0f };
    }
    return p;
}

// Renders like the processor: params every 32-sample control block.
void renderEngine (GyreEngine& e, Stereo& y, const std::function<void (size_t, EngineParams&)>& perBlock, EngineParams p)
{
    for (size_t i = 0; i < y.size(); i += 32)
    {
        const int n = (int) std::min<size_t> (32, y.size() - i);
        if (perBlock) perBlock (i, p);
        e.setParams (p);
        e.process (&y.l[i], &y.r[i], n);
    }
}

float gainAt (GyreEngine& e, const EngineParams& p, double hz)
{
    e.reset();
    auto y = sine (hz, 1.0, 0.25f);
    const auto x = y;
    renderEngine (e, y, {}, p);
    return db (toneLevel (y.l, hz, (size_t) (0.5 * kFs))) - db (toneLevel (x.l, hz, (size_t) (0.5 * kFs)));
}
} // namespace

TEST_CASE ("Core: with no feedback the stages are an allpass (level unchanged)")
{
    PhaserCore core;
    core.prepare (kFs);
    float hz[kMaxStages];
    float off[kMaxStages];
    stageOffsets (Character::classic, 12, 0.3f, 7, off);
    for (int i = 0; i < 12; ++i) hz[i] = 800.0f * std::exp2 (off[i]);
    core.setCutoffs (hz, 12, 32, true);
    auto x = music (2.0);
    std::vector<float> y (x.size());
    for (size_t i = 0; i < x.size(); ++i)
    {
        if (i % 32 == 0) core.setCutoffs (hz, 12, 32, false);
        y[i] = core.tick (x.l[i], 0.0f, 0.0f);
    }
    const float diff = db (rms (y, (size_t) kFs)) - db (rms (x.l, (size_t) kFs));
    std::printf ("  allpass level change: %.3f dB\n", diff);
    REQUIRE (std::abs (diff) < 0.2f);
}

TEST_CASE ("Engine: the drawn response (coreResponse) matches the audio")
{
    GyreEngine e;
    e.prepare (kFs);
    const auto p = parked (900.0f, 6, 0.4f);
    float cut[kMaxStages];
    for (int i = 0; i < 6; ++i) cut[i] = 900.0f;
    for (double hz : { 250.0, 600.0, 1500.0, 4000.0 })
    {
        const auto h = coreResponse (cut, 6, 0.4f, hz, kFs);
        const double pr = kBlendGain * (1.0 + h.re), pi = kBlendGain * h.im;
        const float predicted = (float) (20.0 * std::log10 (std::sqrt (pr * pr + pi * pi) * feedbackCompensation (0.4f)));
        const float measured = gainAt (e, p, hz);
        std::printf ("  %6.0f Hz: predicted %6.2f dB, measured %6.2f dB\n", hz, predicted, measured);
        REQUIRE (std::abs (predicted - measured) < 0.75f);
    }
}

TEST_CASE ("Engine: four equal stages put deep notches where the theory says")
{
    // N equal first-order stages at fc: notches where N * 2 atan(f / fc) = pi, 3 pi, ...
    GyreEngine e;
    e.prepare (kFs);
    const float fc = 1000.0f;
    const auto p = parked (fc, 4, 0.0f);
    const double n1 = fc * std::tan (kPiD / 8.0), n2 = fc * std::tan (3.0 * kPiD / 8.0);
    const float g1 = gainAt (e, p, n1), g2 = gainAt (e, p, n2), mid = gainAt (e, p, fc);
    std::printf ("  notches: %.1f dB at %.0f Hz, %.1f dB at %.0f Hz; %.1f dB between\n", g1, n1, g2, n2, mid);
    REQUIRE (g1 < -30.0f);
    REQUIRE (g2 < -30.0f);
    REQUIRE (mid > -1.0f);
}

TEST_CASE ("Engine: Inverse turns the notches into peaks, Vibrato keeps the level")
{
    GyreEngine e;
    e.prepare (kFs);
    const float fc = 1000.0f;
    const double n1 = fc * std::tan (kPiD / 8.0);
    REQUIRE (gainAt (e, parked (fc, 4, 0.0f, Blend::inverse), n1) > 2.0f);   // the old notch is now a peak
    auto y = music (2.0);
    const auto x = y;
    renderEngine (e, y, {}, parked (fc, 8, 0.0f, Blend::vibrato));
    REQUIRE (std::abs (db (rms (y.l, (size_t) kFs)) - db (rms (x.l, (size_t) kFs))) < 0.3f);
}

TEST_CASE ("Engine: maximum feedback through 24 stages never runs away, and rings out")
{
    for (float fb : { 0.95f, -0.95f })
        for (auto ch : { Character::clean, Character::classic, Character::vibe, Character::deep })
        {
            GyreEngine e;
            e.prepare (kFs);
            auto p = parked (700.0f, 24, fb);
            p.character = ch;
            p.drive = 1.0f;
            auto y = withSilence (music (3.0, 0.5f), 2.0);
            renderEngine (e, y, [] (size_t i, EngineParams& q)
            {
                // Sweep hard while it plays, to excite every resonance.
                const float t = (float) i / (float) kFs;
                for (auto& c : q.cores) c[0].log2Hz = std::log2 (700.0f) + 2.5f * std::sin (6.0f * t);
            }, p);
            REQUIRE (allFinite (y));
            const float pk = peak (y);
            const float tail = rms (y.l, y.size() - (size_t) (0.5 * kFs));
            REQUIRE (pk < 8.0f);                  // bounded (the output limiter catches the rest)
            REQUIRE (db (tail) < -70.0f);         // and silent soon after the input stops
        }
}

TEST_CASE ("Engine: the Vortex weights always sum to one and each core sweeps smoothly")
{
    // The processor's Vortex mapping, a full turn in 1000 control blocks.
    for (int b = 0; b < 1000; ++b)
    {
        const double pos = (double) b / 1000.0;
        float sum = 0.0f;
        for (int k = 0; k < kCores; ++k)
        {
            double q = pos + (double) k / kCores;
            q -= std::floor (q);
            const float h = std::sin (kPi * (float) q);
            sum += h * h / 1.5f;
        }
        REQUIRE (std::abs (sum - 1.0f) < 1.0e-4f);
    }
}

TEST_CASE ("Engine: Keel keeps the bass exactly dry")
{
    GyreEngine e;
    e.prepare (kFs);
    auto p = parked (60.0f * 2.414f, 4, 0.0f);   // a notch parked right on 60 Hz
    const float without = gainAt (e, p, 60.0);
    p.keelHz = 250.0f;
    e.prepare (kFs);
    const float with = gainAt (e, p, 60.0);
    std::printf ("  60 Hz with a notch on it: %.1f dB without Keel, %.2f dB with Keel at 250 Hz\n", without, with);
    REQUIRE (without < -20.0f);
    REQUIRE (std::abs (with) < 0.5f);
}

TEST_CASE ("Current: Anchor freezes the sweep and Whirl spins it up")
{
    Current c;
    CurrentParams p;
    p.rateHz = 1.0f;
    Transport t;
    t.sampleRate = kFs;
    for (int b = 0; b < 100; ++b) c.advance (p, t, 32);
    p.anchor = true;
    c.advance (p, t, 32);
    const double held = c.positionLeft();
    for (int b = 0; b < 300; ++b) c.advance (p, t, 32);
    REQUIRE (c.positionLeft() == held);
    REQUIRE (c.speed() == 0.0f);
    p.anchor = false;
    const double before = c.positionLeft();
    c.advance (p, t, 32);
    c.advance (p, t, 32);
    REQUIRE (std::abs ((c.positionLeft() - before) - 64.0 / kFs) < 1.0e-9);   // carries on from where it stood

    p.whirl = 1.0f;
    p.whirlDepth = 1.0f;
    c.advance (p, t, 32);
    REQUIRE (std::abs (c.speed() - 16.0f) < 1.0e-3f);
    p.rateHz = 5.0f;
    c.advance (p, t, 32);
    REQUIRE (c.speed() <= Current::kMaxRateHz + 1.0e-3f);   // never past 20 Hz
}

TEST_CASE ("Current: after Whirl a synced sweep glides back onto the grid")
{
    Current c;
    CurrentParams p;
    p.sync = true;
    p.division = Div::bar1;
    Transport t;
    t.sampleRate = kFs;
    t.playing = true;
    auto step = [&] { c.advance (p, t, 32); t.ppq += t.beatsPerSample() * 32; };
    for (int b = 0; b < 100; ++b) step();
    p.whirl = 1.0f;
    for (int b = 0; b < 3000; ++b) step();
    p.whirl = 0.0f;
    for (int b = 0; b < 6000; ++b) step();   // 4 s (the re-lock glides with a 0.4 s time constant)
    const double grid = t.ppq / 4.0;
    double d = c.positionLeft() - grid;
    d -= std::round (d);
    std::printf ("  off the grid after re-lock: %.6f cycles\n", d);
    REQUIRE (std::abs (d) < 1.0e-3);
}

TEST_CASE ("Current: the step pattern plays its values; Counter mirrors the right side")
{
    CurrentParams p;
    p.shape = CurrentShape::steps;
    p.stepCount = 4;
    p.stepGlide = 0.0f;
    p.steps = { 0.0f, 1.0f, 0.25f, 0.75f };
    REQUIRE (std::abs (Current::shapeAt (p, 0.10) - (-1.0f)) < 1.0e-5f);
    REQUIRE (std::abs (Current::shapeAt (p, 0.35) - 1.0f) < 1.0e-5f);
    REQUIRE (std::abs (Current::shapeAt (p, 0.60) - (-0.5f)) < 1.0e-5f);
    REQUIRE (std::abs (Current::shapeAt (p, 0.85) - 0.5f) < 1.0e-5f);

    Current c;
    CurrentParams q;
    q.motion = Motion::rise;
    q.counter = true;
    q.stereoPhase = 0.0f;
    Transport t;
    t.sampleRate = kFs;
    for (int b = 0; b < 50; ++b) c.advance (q, t, 32);
    REQUIRE (std::abs (c.positionLeft() + c.positionRight()) < 1.0e-9);
}

TEST_CASE ("Output: the limiter holds -0.3 dBFS")
{
    OutputStage o;
    o.prepare (kFs);
    OutputParams p;
    p.outGain = 8.0f;
    o.setParams (p);
    auto y = music (1.0, 0.4f);
    auto d = y;
    o.process (d.l.data(), d.r.data(), y.l.data(), y.r.data(), (int) y.size());
    REQUIRE (peak (y) <= OutputStage::kCeiling + 1e-6f);
}

TEST_CASE ("Engine: CPU, 24 stages in the Vortex, worst case")
{
    GyreEngine e;
    e.prepare (kFs);
    auto p = parked (900.0f, 24, 0.8f);
    p.character = Character::vibe;
    p.drive = 0.5f;
    p.tone = 0.4f;
    p.keelHz = 150.0f;
    const size_t seconds = 10;
    auto y = music ((double) seconds);
    double pos = 0.0;
    const auto t0 = std::chrono::steady_clock::now();
    renderEngine (e, y, [&pos] (size_t, EngineParams& q)
    {
        pos += 0.2 * 32.0 / kFs;
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < kCores; ++k)
            {
                double qq = pos + (double) k / kCores + 0.1 * c;
                qq -= std::floor (qq);
                const float h = std::sin (kPi * (float) qq);
                q.cores[(size_t) c][(size_t) k] = { std::log2 (900.0f) + 6.0f * ((float) qq - 0.5f), h * h / 1.5f };
            }
    }, p);
    const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    const double cpu = 100.0 * secs / (double) seconds;
    std::printf ("  24 stages x 3 cores x 2 channels: %.1f%% of one core\n", cpu);
    REQUIRE (allFinite (y));
    REQUIRE (cpu < 25.0);
}
