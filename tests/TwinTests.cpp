// Tests for the 1.2 units in GyreEngine: Twin, Crown, Duck and Wander.

#include "TestUtil.h"
#include "dsp/GyreEngine.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdio>
#include <functional>
#include <vector>

using namespace gyre::dsp;
using namespace testutil;

namespace
{
// A swinging phaser (one main core per side) with its twin following it.
EngineParams swinging (float centreHz, float depthOct, float phase01)
{
    EngineParams p;
    p.stages = 6;
    p.feedback = 0.5f;
    for (int c = 0; c < 2; ++c)
    {
        auto& ch = p.cores[(size_t) c];
        const float log2Hz = std::log2 (centreHz) + 0.5f * depthOct * std::sin (6.2831853f * phase01);
        ch[0] = { log2Hz, 1.0f };
        ch[1] = { log2Hz, 0.0f };
        ch[2] = { log2Hz, 0.0f };
        for (int k = 0; k < kCores; ++k) ch[(size_t) (kCores + k)] = { log2Hz + 1.0f, ch[(size_t) k].weight };   // twin an octave up
    }
    return p;
}

// Renders like the processor: params every 32-sample control block, the sweep at `rateHz`.
void renderSweep (GyreEngine& e, Stereo& y, EngineParams base, float centreHz, float depthOct, float rateHz,
                  const std::function<void (size_t, EngineParams&)>& tweak = {})
{
    for (size_t i = 0; i < y.size(); i += 32)
    {
        const int n = (int) std::min<size_t> (32, y.size() - i);
        auto p = swinging (centreHz, depthOct, (float) (rateHz * (double) i / kFs));
        p.stages = base.stages; p.feedback = base.feedback; p.blend = base.blend; p.keelHz = base.keelHz;
        p.twinMode = base.twinMode; p.twinStages = base.twinStages; p.twinMix = base.twinMix;
        p.crownHz = base.crownHz; p.duck = base.duck; p.wander = base.wander; p.wanderHz = base.wanderHz; p.seed = base.seed;
        if (tweak) tweak (i, p);
        e.setParams (p);
        e.process (&y.l[i], &y.r[i], n);
    }
}

Stereo run (EngineParams base, const Stereo& in, float centreHz = 900.0f, float depthOct = 3.0f, float rateHz = 0.5f,
            const std::function<void (size_t, EngineParams&)>& tweak = {})
{
    GyreEngine e;
    e.prepare (kFs);
    auto y = in;
    renderSweep (e, y, base, centreHz, depthOct, rateHz, tweak);
    return y;
}

bool same (const Stereo& a, const Stereo& b) { return a.l == b.l && a.r == b.r; }

float maxDiff (const Stereo& a, const Stereo& b, size_t from = 0)
{
    float d = 0.0f;
    for (size_t i = from; i < a.size(); ++i) d = std::max ({ d, std::abs (a.l[i] - b.l[i]), std::abs (a.r[i] - b.r[i]) });
    return d;
}

// Level (dB) of a tone in successive 40 ms windows (toneLevel needs 1024 samples): how much it is swept.
std::vector<float> toneTrack (const std::vector<float>& x, double hz, size_t from)
{
    std::vector<float> t;
    const size_t w = (size_t) (0.04 * kFs);
    for (size_t i = from; i + w <= x.size(); i += w) t.push_back (db (toneLevel (x, hz, i, i + w)));
    return t;
}
float spread (const std::vector<float>& v)
{
    float lo = 1.0e9f, hi = -1.0e9f;
    for (float f : v) { lo = std::min (lo, f); hi = std::max (hi, f); }
    return hi - lo;
}
} // namespace

TEST_CASE ("1.2 defaults: the engine computes exactly what it did before")
{
    const auto in = music (2.0);
    EngineParams base;
    const auto ref = run (base, in);

    // Twin off: its stage count and mix do nothing; Crown at 20 kHz, Duck 0, Wander 0.
    auto q = base;
    q.twinStages = 16; q.twinMix = 0.3f; q.wanderHz = 1.7f;
    REQUIRE (same (ref, run (q, in)));

    // Twin on at 0% mix (Parallel and Series): still exactly the main phaser.
    for (auto mode : { TwinMode::parallel, TwinMode::series })
    {
        auto t = base;
        t.twinMode = mode; t.twinMix = 0.0f;
        REQUIRE (same (ref, run (t, in)));
    }
}

TEST_CASE ("Twin: it changes the sound, Parallel and Series differ, and both stay safe")
{
    const auto in = music (2.0);
    EngineParams base;
    const auto off = run (base, in);
    auto par = base; par.twinMode = TwinMode::parallel;
    auto ser = base; ser.twinMode = TwinMode::series;
    const auto yp = run (par, in), ys = run (ser, in);
    REQUIRE (maxDiff (off, yp, 24000) > 0.01f);
    REQUIRE (maxDiff (off, ys, 24000) > 0.01f);
    REQUIRE (maxDiff (yp, ys, 24000) > 0.01f);

    // Worst case: 24 + 24 stages in Series at full feedback, both directions of feedback.
    for (float fb : { 0.95f, -0.95f })
    {
        auto w = ser;
        w.stages = 24; w.twinStages = 24; w.feedback = fb;
        const auto y = run (w, music (2.0, 0.3f));
        REQUIRE (allFinite (y));
        const float pk = peak (y);
        std::printf ("  Twin Series, 24 + 24 stages, feedback %+.2f: peak %.2f dBFS\n", fb, db (pk));
        REQUIRE (pk < 4.0f);   // loud resonance, but bounded (the output stage's limiter follows)
    }
}

TEST_CASE ("Twin: switching mode, stages and mix over sound is click-free")
{
    const auto in = sine (220.0, 4.0, 0.4f);
    EngineParams base;
    base.feedback = 0.4f;
    const auto y = run (base, in, 900.0f, 2.0f, 0.3f, [] (size_t i, EngineParams& p)
    {
        const int phase = (int) (i / 9600);   // every 200 ms
        p.twinMode = (TwinMode) (phase % 3);
        p.twinStages = 2 + 2 * ((phase / 3) % 4);
        p.twinMix = phase % 2 ? 1.0f : 0.5f;
    });
    REQUIRE (allFinite (y));
    const float signalStep = (float) (2.0 * kPiD * 220.0 / kFs * 0.4 * 2.0);
    const float step = std::max (maxStep (y.l, 4800), maxStep (y.r, 4800));
    std::printf ("  Twin changes: largest step %.4f (a 220 Hz sine moves %.4f)\n", step, signalStep);
    REQUIRE (step < signalStep * 1.5f);
}

TEST_CASE ("Crown: everything above it stays dry")
{
    // A 10 kHz tone under notches swept right through it: without Crown it is swept,
    // with Crown at 3 kHz it passes at a steady level.
    const auto in = sine (10000.0, 2.0, 0.3f);
    EngineParams base;
    base.stages = 8; base.feedback = 0.6f;
    const auto off = run (base, in, 6000.0f, 3.0f, 2.0f);
    auto c = base; c.crownHz = 3000.0f;
    const auto on = run (c, in, 6000.0f, 3.0f, 2.0f);
    const float sweptOff = spread (toneTrack (off.l, 10000.0, 24000));
    const float sweptOn = spread (toneTrack (on.l, 10000.0, 24000));
    const float levelOn = db (toneLevel (on.l, 10000.0, 24000)) - db (toneLevel (in.l, 10000.0, 24000));
    std::printf ("  10 kHz tone swept by %.1f dB without Crown, %.2f dB with Crown 3 kHz (level %+.2f dB)\n", sweptOff, sweptOn, levelOn);
    REQUIRE (sweptOff > 6.0f);
    REQUIRE (sweptOn < 0.5f);
    REQUIRE (std::abs (levelOn) < 0.3f);

    // With Keel too, only the band between them phases; the low and high bands meet the
    // middle in phase: a low tone (under Keel) and a high one (over Crown) pass unchanged.
    auto band = base; band.keelHz = 200.0f; band.crownHz = 3000.0f;
    for (double hz : { 60.0, 12000.0 })
    {
        const auto x = sine (hz, 2.0, 0.3f);
        const auto y = run (band, x, 900.0f, 3.0f, 1.0f);
        const float g = db (toneLevel (y.l, hz, 24000)) - db (toneLevel (x.l, hz, 24000));
        std::printf ("  Keel 200 Hz + Crown 3 kHz: %.0f Hz passes at %+.2f dB\n", hz, g);
        REQUIRE (std::abs (g) < 0.3f);
    }
}

TEST_CASE ("Crown: turning it on and off over sound is click-free")
{
    const auto in = sine (5000.0, 3.0, 0.3f);
    EngineParams base;
    const auto y = run (base, in, 3000.0f, 2.0f, 0.5f, [] (size_t i, EngineParams& p)
    {
        p.crownHz = ((i / 12000) % 2) ? 2000.0f : 20000.0f;   // on / off every 250 ms
    });
    const float signalStep = (float) (2.0 * kPiD * 5000.0 / kFs * 0.3 * 2.0);
    REQUIRE (std::max (maxStep (y.l, 4800), maxStep (y.r, 4800)) < signalStep * 1.2f);
}

TEST_CASE ("Duck: at 100% the effect steps fully back to the input")
{
    const auto in = music (1.5);
    EngineParams base;
    base.duck = 1.0f;
    const auto y = run (base, in);
    const float d = maxDiff (in, y, 4800);
    std::printf ("  Duck 100%%: output - input = %.2e\n", d);
    REQUIRE (d < 1.0e-5f);

    // Half way: half way between the phased sound and the input.
    auto half = base; half.duck = 0.5f;
    auto none = base; none.duck = 0.0f;
    const auto yh = run (half, in), y0 = run (none, in);
    float worst = 0.0f;
    for (size_t i = 4800; i < in.size(); ++i) worst = std::max (worst, std::abs (yh.l[i] - 0.5f * (y0.l[i] + in.l[i])));
    REQUIRE (worst < 1.0e-4f);
}

TEST_CASE ("Wander: the stages drift, the same seed drifts the same way")
{
    const auto in = music (3.0);
    EngineParams base;
    base.stages = 8;
    const auto ref = run (base, in, 900.0f, 0.0f, 0.0f);   // a standing phaser
    auto w = base; w.wander = 1.0f; w.wanderHz = 1.0f;
    const auto a = run (w, in, 900.0f, 0.0f, 0.0f), b = run (w, in, 900.0f, 0.0f, 0.0f);
    REQUIRE (same (a, b));                        // deterministic
    REQUIRE (maxDiff (ref, a, 48000) > 0.005f);   // it moves a standing phaser
    auto other = w; other.seed = 99;
    REQUIRE (maxDiff (a, run (other, in, 900.0f, 0.0f, 0.0f), 48000) > 0.005f);   // a different unit wanders differently
    REQUIRE (allFinite (a));
    REQUIRE (peak (a) < 1.5f);

    // Turning Wander off glides back to exactly the standing phaser.
    const auto back = run (w, in, 900.0f, 0.0f, 0.0f, [] (size_t i, EngineParams& p) { if (i >= 48000) p.wander = 0.0f; });
    REQUIRE (maxDiff (ref, back, 48000 + 24000) < 1.0e-3f);
}
