// Static / click regression tests (family standard since the Serato report, Nov 2026).
// Each one isolates a change that cannot simply be glided, and checks it against the
// sound itself. The whole-plugin checks (preset switches, loops, Whirl/Anchor) live
// in `gyre_check static`.

#include "TestUtil.h"
#include "dsp/Current.h"
#include "dsp/GyreEngine.h"
#include "dsp/OutputStage.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>

using namespace gyre::dsp;
using namespace testutil;

namespace
{
// Sharpest sample-to-sample bend (|second difference|) from `from` on: a click is a
// bend far above what the sound does on its own.
float maxBend (const std::vector<float>& x, size_t from = 2, size_t to = 0)
{
    to = to == 0 ? x.size() : std::min (to, x.size());
    float m = 0.0f;
    for (size_t i = std::max<size_t> (from, 2); i < to; ++i)
        m = std::max (m, std::abs (x[i] - 2.0f * x[i - 1] + x[i - 2]));
    return m;
}

// A soft tone with no sharp edges of its own.
Stereo softTone (double seconds)
{
    Stereo s ((size_t) (seconds * kFs));
    for (size_t i = 0; i < s.size(); ++i)
    {
        const double ph = 2.0 * kPiD * 233.08 * (double) i / kFs;
        s.l[i] = s.r[i] = 0.35f * (float) (std::sin (ph) + 0.4 * std::sin (2 * ph) + 0.2 * std::sin (3 * ph));
    }
    return s;
}

EngineParams swingAt (float log2Hz, int stages)
{
    EngineParams p;
    p.stages = stages;
    p.feedback = 0.5f;
    for (auto& ch : p.cores) ch = { CoreTarget { log2Hz, 1.0f }, CoreTarget { log2Hz, 0.0f }, CoreTarget { log2Hz, 0.0f } };
    return p;
}

// Renders a slowly sweeping phaser, applying `change` at `at`; returns the switch's
// sharpness relative to the settled sound on both sides.
float switchRatio (const std::function<void (EngineParams&)>& change, EngineParams p)
{
    GyreEngine e;
    e.prepare (kFs);
    auto y = softTone (1.5);
    const size_t at = (size_t) (0.75 * kFs);
    for (size_t i = 0; i < y.size(); i += 32)
    {
        if (i == at) change (p);
        const float sweep = std::log2 (900.0f) + 1.5f * std::sin (2.0f * kPi * 0.3f * (float) i / (float) kFs);
        for (auto& ch : p.cores)
            if (ch[1].weight == 0.0f) ch[0].log2Hz = sweep;
        e.setParams (p);
        e.process (&y.l[i], &y.r[i], (int) std::min<size_t> (32, y.size() - i));
    }
    const float before = maxBend (y.l, (size_t) (0.25 * kFs), at - 960);
    const float after = maxBend (y.l, at + (size_t) (0.2 * kFs), y.size());
    const float sw = maxBend (y.l, at, at + 2400);
    return sw / std::max (before, after);
}
} // namespace

TEST_CASE ("Static: changing the stage count while playing is click-free")
{
    for (int to : { 2, 12, 24 })
    {
        const float r = switchRatio ([to] (EngineParams& p) { p.stages = to; }, swingAt (std::log2 (900.0f), 6));
        std::printf ("  6 -> %d stages: %.2f\n", to, r);
        REQUIRE (r < 1.25f);
    }
}

TEST_CASE ("Static: changing character and blend while playing is click-free")
{
    const float c = switchRatio ([] (EngineParams& p) { p.character = Character::vibe; }, swingAt (std::log2 (900.0f), 8));
    const float b = switchRatio ([] (EngineParams& p) { p.blend = Blend::inverse; }, swingAt (std::log2 (900.0f), 8));
    const float v = switchRatio ([] (EngineParams& p) { p.blend = Blend::vibrato; }, swingAt (std::log2 (900.0f), 8));
    std::printf ("  character %.2f, inverse %.2f, vibrato %.2f\n", c, b, v);
    REQUIRE (c < 1.25f);
    REQUIRE (b < 1.25f);
    REQUIRE (v < 1.25f);
}

TEST_CASE ("Static: switching Swing to the Vortex while playing is click-free")
{
    const float r = switchRatio ([] (EngineParams& p)
    {
        for (auto& ch : p.cores)
            for (int k = 0; k < kCores; ++k)
            {
                const float q = (float) k / kCores + 0.4f;
                const float qq = q - std::floor (q);
                const float h = std::sin (kPi * qq);
                ch[(size_t) k] = { std::log2 (900.0f) + 5.0f * (qq - 0.5f), h * h / 1.5f };
            }
    }, swingAt (std::log2 (900.0f), 8));
    std::printf ("  swing -> rise: %.2f\n", r);
    REQUIRE (r < 1.5f);
}

TEST_CASE ("Static: the Vortex wrap (top to bottom) is inaudible")
{
    // One core alone through many wraps: the windowed core's output must never step.
    GyreEngine e;
    e.prepare (kFs);
    auto y = softTone (6.0);
    EngineParams p = swingAt (std::log2 (900.0f), 8);
    double pos = 0.0;
    for (size_t i = 0; i < y.size(); i += 32)
    {
        pos += 1.0 * 32.0 / kFs;   // a fast turn: one wrap per second per core
        for (auto& ch : p.cores)
            for (int k = 0; k < kCores; ++k)
            {
                double q = pos + (double) k / kCores;
                q -= std::floor (q);
                const float h = std::sin (kPi * (float) q);
                ch[(size_t) k] = { std::log2 (900.0f) + 6.0f * ((float) q - 0.5f), h * h / 1.5f };
            }
        e.setParams (p);
        e.process (&y.l[i], &y.r[i], (int) std::min<size_t> (32, y.size() - i));
    }
    // The tone's own bend through a full-wet phaser, settled, is the reference: compare
    // each wrap neighbourhood with the median of the whole render.
    std::vector<float> bends;
    for (size_t i = (size_t) kFs; i + 480 < y.size(); i += 480) bends.push_back (maxBend (y.l, i, i + 480));
    std::sort (bends.begin(), bends.end());
    const float median = bends[bends.size() / 2], worst = bends.back();
    std::printf ("  vortex: worst 10 ms window %.2fx the median\n", worst / median);
    REQUIRE (worst < 2.0f * median);
}

TEST_CASE ("Static: the Current is continuous across sync, division and Anchor changes")
{
    Current c;
    CurrentParams p;
    p.rateHz = 0.7f;
    Transport t;
    t.sampleRate = kFs;
    t.playing = true;
    double last = 0.0, lastInc = 0.0;
    bool first = true;
    for (int b = 0; b < 4000; ++b)
    {
        if (b == 800)  p.sync = true;
        if (b == 1600) p.division = Div::d8;
        if (b == 2000) p.anchor = true;
        if (b == 2400) p.anchor = false;
        if (b == 3000) p.sync = false;
        c.advance (p, t, 32);
        const double pos = c.positionLeft();
        if (! first)
        {
            // Never more than a few normal steps from the last block (no jumps).
            REQUIRE (std::abs (pos - last) < std::max (8.0 * lastInc, 2.0e-3));
        }
        lastInc = std::max (lastInc, std::abs (pos - last));
        last = pos;
        first = false;
        t.ppq += t.beatsPerSample() * 32;
    }
}

TEST_CASE ("Static: PhaseGlide eases a playhead jump and is exact otherwise")
{
    PhaseGlide g;
    const double inc = 1.0 / 24000.0;
    double pos = 0.0, incOut = 0.0, prevEnd = 0.0;
    bool first = true;
    for (int b = 0; b < 400; ++b)
    {
        if (b == 200) { pos -= 0.37; g.arm(); }
        const double out = g.process (pos, inc, 32, kFs, incOut);
        if (! first)
        {
            double d = out - prevEnd;
            d -= std::round (d);
            REQUIRE (std::abs (d) < 1.0e-9);   // continuous at every block edge
        }
        if (b < 200) REQUIRE (out == pos);     // exact until something jumps
        if (b == 399) REQUIRE (std::abs (out - pos) < 1.0e-3);   // glided out (133 ms later)
        first = false;
        prevEnd = out + incOut * 32;
        pos += inc * 32;
    }
}

TEST_CASE ("Static: turning Keel on and off while playing is click-free")
{
    for (float from : { 20.0f, 200.0f })
    {
        const float to = from == 20.0f ? 200.0f : 20.0f;
        auto p = swingAt (std::log2 (900.0f), 8);
        p.keelHz = from;
        const float r = switchRatio ([to] (EngineParams& q) { q.keelHz = to; }, p);
        std::printf ("  keel %.0f -> %.0f Hz: %.2f\n", from, to, r);
        REQUIRE (r < 1.25f);
    }
}

TEST_CASE ("Static: turning Bass Mono off while playing is click-free, and off is bit-exact")
{
    OutputStage o;
    o.prepare (kFs);
    OutputParams p;
    p.bassMonoHz = 150.0f;
    auto y = sine (80.0, 1.5, 0.4f);
    for (size_t i = 0; i < y.size(); ++i) y.r[i] = -y.r[i];   // all side: Bass Mono matters
    const auto dry = y;
    const size_t at = (size_t) (0.5 * kFs);
    for (size_t i = 0; i < y.size(); i += 32)
    {
        if (i == at) p.bassMonoHz = 20.0f;
        o.setParams (p);
        o.process (&dry.l[i], &dry.r[i], &y.l[i], &y.r[i], (int) std::min<size_t> (32, y.size() - i));
    }
    const float before = maxBend (y.l, (size_t) (0.2 * kFs), at);
    const float sw = maxBend (y.l, at, at + 4800);
    const float after = maxBend (y.l, at + (size_t) (0.3 * kFs), y.size());
    std::printf ("  bass mono off: switch %.5f, before %.5f, after %.5f\n", sw, before, after);
    REQUIRE (sw < 1.25f * std::max (before, after));
    for (size_t i = at + (size_t) (0.3 * kFs); i < y.size(); ++i) REQUIRE (y.l[i] == dry.l[i]);
}
