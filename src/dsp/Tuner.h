#pragma once
// Tuned Sweep (1.1): bends the sweep so the phaser's resonance lands on the notes
// of a scale instead of sliding straight past them.
//
// Which frequency rings? The core is N allpass stages in a feedback loop, so it
// peaks where the phase round the loop comes back in step: a whole number of turns
// for positive feedback, half a turn off for negative. stageOffsets gives every
// stage's cutoff, and a bilinear allpass has an exact phase (2 atan (tan (w/2) / g)),
// so the centre frequency that puts a peak on a given note can be solved for
// (Newton, a few steps, cached per note). The peak nearest the centre is the one tuned.
//
// How it moves: between two neighbouring notes the sweep follows an S-curve. Glide
// sets its shape, from hard steps (0%) to a light lean into each note (100%). When
// the sweep stands still (a held step, a turning point, Anchor) it settles exactly
// on the nearest note. Everything is slewed, so a step never clicks.
//
// Off is bit-exact: process() returns its input untouched.

#include "Phaser.h"

#include <array>
#include <cstdint>

namespace gyre::dsp
{

struct Scale { const char* name; std::uint16_t mask; };   // bit k = k semitones above the key
inline constexpr Scale kScales[] = {
    { "Major",       0b101010110101 },
    { "Minor",       0b010110101101 },
    { "Maj Pent",    0b001010010101 },
    { "Min Pent",    0b010010101001 },
    { "Blues",       0b010011101001 },
    { "Harm Min",    0b100110101101 },
    { "Dorian",      0b011010101101 },
    { "Mixolydian",  0b011010110101 },
    { "Maj Chord",   0b000010010001 },
    { "Min Chord",   0b000010001001 },
    { "Root + 5th",  0b000010000001 },
    { "Octaves",     0b000000000001 },
    { "Chromatic",   0b111111111111 },
};
inline constexpr int kNumScales = (int) (sizeof (kScales) / sizeof (kScales[0]));

struct TuneParams
{
    bool on = false;
    int key = 0;             // 0 = C .. 11 = B
    int scale = 1;
    float glide = 0.7f;      // 0 = steps, 1 = lean
    Character character = Character::classic;
    int stages = 6;
    float spread = 0.15f;
    std::uint32_t seed = 1;
    float feedback = 0.35f;
    int blend = 0;           // 0 phase, 1 inverse, 2 vibrato
};

class Tuner
{
public:
    static constexpr int kChannels = 2, kMaxCores = 3;

    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        version = 1;
        cacheVersion.fill (0);
        haveVoicing = false;
        reset();
    }

    // Start again from the raw sweep (used at a sound swap, unheard).
    void reset() noexcept
    {
        amount = 0.0f;
        for (auto& ch : voices) for (auto& v : ch) v = {};
        note = -1;
        snapAmount = true;
    }

    // Once per control block, before process().
    void setParams (const TuneParams& p, int n) noexcept
    {
        const float target = p.on ? 1.0f : 0.0f;
        const float step = (float) n / (0.060f * (float) fs);   // switching on / off: 60 ms
        amount = snapAmount ? target : (target > amount ? std::min (target, amount + step) : std::max (target, amount - step));
        snapAmount = false;
        if (amount <= 0.0f) return;

        exponent = 2.0f + 22.0f * (1.0f - clamp01 (p.glide)) * (1.0f - clamp01 (p.glide));
        slew = 1.0f - std::exp (-(float) n / (0.004f * (float) fs));
        stillCoeff = 1.0f - std::exp (-(float) n / (0.025f * (float) fs));

        if (p.key != key || p.scale != scale || numNotes == 0) buildNotes (p.key, p.scale);

        // Which phase does the tallest peak sit at? Peak heights at 0 and half a turn.
        const double fb = std::clamp ((double) p.feedback, -0.95, 0.95);
        const double y0 = 1.0 / (1.0 - fb), yPi = 1.0 / (1.0 + fb);
        double h0 = y0, hPi = yPi;                                   // vibrato: y alone
        if (p.blend == 0)      { h0 = 1.0 + y0;             hPi = std::abs (1.0 - yPi); }
        else if (p.blend == 1) { h0 = std::abs (1.0 - y0);  hPi = 1.0 + yPi; }
        // The phase at the centre is N quarter-turns (N stages at 90 degrees). Take the peak
        // nearest to it; if two are equally near, the lower one.
        // The ringing peak (the loop's own) counts a little extra: it is the one heard as a pitch.
        (fb >= 0.0 ? h0 : hPi) *= 1.0 + std::abs (fb);
        const double turn = 2.0 * kPiD, middle = 0.5 * kPiD * p.stages, all = kPiD * p.stages;
        double t;
        if (h0 >= hPi)
        {
            t = turn * std::max (1.0, std::ceil (middle / turn - 0.5 - 1.0e-9));
            if (t >= all - 1.0e-6) t = kPiD;   // two stages have no peak in between: tune the notch
        }
        else
            t = kPiD + turn * std::max (0.0, std::ceil ((middle - kPiD) / turn - 0.5 - 1.0e-9));

        if (! haveVoicing || t != phase || p.character != character || p.stages != stages || p.seed != seed
            || p.blend != blend || std::abs (p.spread - spread) > 0.002f || std::abs (p.feedback - feedback) > 0.01f)
        {
            phase = t; character = p.character; stages = std::clamp (p.stages, 1, kMaxStages);
            seed = p.seed; spread = p.spread; feedback = p.feedback;
            blend = p.blend;
            stageOffsets (character, stages, spread, seed, offsets.data());
            ++version;
            haveVoicing = true;
        }
    }

    bool active() const noexcept { return amount > 0.0f; }

    // log2 (Hz) of one core's raw centre in, the bent centre out. `weight` is the core's level:
    // a silent Vortex core that wraps round jumps with it.
    float process (int ch, int core, float raw, float weight, int n) noexcept
    {
        if (amount <= 0.0f) return raw;
        auto& v = voices[(size_t) ch][(size_t) core];
        if (! v.primed || (std::abs (raw - v.lastRaw) > 1.5f && weight < 0.05f))
        {
            v.primed = true;
            v.lastRaw = raw;
            v.moving = 1.0f;
            v.held = -1;
            v.y1 = v.y2 = (float) bend (v, raw);
            return mixIn (raw, v.y2);
        }
        // How fast is the sweep going (octaves per second)? Below ~0.3 it counts as standing still.
        const float speed = std::abs (raw - v.lastRaw) * (float) (fs / std::max (1, n));
        v.lastRaw = raw;
        v.moving += stillCoeff * (clamp01 (speed / 0.3f) - v.moving);
        const float target = (float) bend (v, raw);
        v.y1 += slew * (target - v.y1);
        v.y2 += slew * (v.y1 - v.y2);
        if (ch == 0 && weight >= 0.33f) note = v.noteNow;
        return mixIn (raw, v.y2);
    }

    int midiNote() const noexcept { return amount > 0.5f ? note : -1; }   // the note the left side leans on, -1 = off

    // For the tests: the centre that puts the tuned peak on a MIDI note.
    double centreForNote (int midi) noexcept { return centre (midi); }
    static double noteLog2Hz (int midi) noexcept { return std::log2 (440.0) + (midi - 69) / 12.0; }
    static bool inScale (int midi, int keyOf, int scaleOf) noexcept
    {
        return ((kScales[(size_t) std::clamp (scaleOf, 0, kNumScales - 1)].mask >> (((midi - keyOf) % 12 + 12) % 12)) & 1) != 0;
    }

private:
    static constexpr double kPiD = 3.14159265358979323846;
    static constexpr int kLowNote = 24, kHighNote = 120;   // C1 (33 Hz) .. C9 (8.4 kHz)

    struct Voice
    {
        bool primed = false;
        float lastRaw = 0.0f, moving = 1.0f, y1 = 0.0f, y2 = 0.0f;
        int index = 0, held = -1, noteNow = -1;
    };

    float mixIn (float raw, float tuned) const noexcept
    {
        const float a = amount * amount * (3.0f - 2.0f * amount);
        return raw + a * (tuned - raw);
    }

    void buildNotes (int k, int s) noexcept
    {
        key = k; scale = s;
        numNotes = 0;
        for (int m = kLowNote; m <= kHighNote; ++m)
            if (inScale (m, k, s)) notes[(size_t) numNotes++] = m;
        for (auto& ch : voices) for (auto& v : ch) { v.held = -1; v.index = std::clamp (v.index, 0, std::max (0, numNotes - 2)); }
    }

    // Where between its two neighbouring notes the raw sweep is, bent towards them.
    double bend (Voice& v, float raw) noexcept
    {
        if (numNotes < 2) return raw;
        int i = std::clamp (v.index, 0, numNotes - 2);
        while (i < numNotes - 2 && raw >= centre (notes[(size_t) i + 1])) ++i;
        while (i > 0 && raw < centre (notes[(size_t) i])) --i;
        v.index = i;
        const double a = centre (notes[(size_t) i]), b = centre (notes[(size_t) i + 1]);
        const float u = clamp01 ((float) ((raw - a) / std::max (1.0e-6, b - a)));
        const float s = u < 0.5f ? 0.5f * std::pow (2.0f * u, exponent) : 1.0f - 0.5f * std::pow (2.0f * (1.0f - u), exponent);
        // The nearest note, with a little stickiness so a value on the fence never flutters.
        const int nearest = u > 0.5f ? i + 1 : i;
        if (v.held != i && v.held != i + 1) v.held = nearest;
        else if (v.held == i && u > 0.56f)     v.held = i + 1;
        else if (v.held == i + 1 && u < 0.44f) v.held = i;
        v.noteNow = notes[(size_t) v.held];
        const double leaning = a + s * (b - a), settled = v.held == i ? a : b;
        return settled + (leaning - settled) * (double) v.moving;
    }

    // Height (squared) of the phased sound where the stages have turned `phi` in total; w is
    // the loop's one sample of delay. The chain is allpass, so this is all that matters.
    double height (double phi, double w) const noexcept
    {
        const double lr = 1.0 - feedback * std::cos (phi + w), li = feedback * std::sin (phi + w);   // 1 - fb z^-1 H
        const double den = std::max (1.0e-9, lr * lr + li * li);
        const double c = std::cos (phi), s = -std::sin (phi);
        const double yr = (c * lr + s * li) / den, yi = (s * lr - c * li) / den;
        const double re = blend == 0 ? 1.0 + yr : blend == 1 ? 1.0 - yr : yr, im = blend == 1 ? -yi : yi;
        return re * re + im * im;
    }

    // The exact top of the peak near the loop's resonance (parabola steps).
    double peakPhase (double w) const noexcept
    {
        const double start = phase - w * std::abs ((double) feedback);
        double x = start;
        for (int it = 0; it < 5; ++it)
        {
            constexpr double h = 0.01;
            const double a = height (x - h, w), b = height (x, w), c = height (x + h, w), curve = a - 2.0 * b + c;
            if (curve >= -1.0e-12) return start;   // no peak here (hardly any feedback): the phase itself
            x = std::clamp (x + std::clamp (0.5 * h * (a - c) / curve, -0.1, 0.1), start - 0.5, start + 0.5);
        }
        return x;
    }

    // log2 of the centre frequency that puts the tuned peak on this note (cached).
    double centre (int midi) noexcept
    {
        const auto c = (size_t) (midi - kLowNote);
        if (cacheVersion[c] == version) return cache[c];
        const double hz = std::exp2 (noteLog2Hz (midi));
        const double w = 2.0 * kPiD * hz / fs, th = std::tan (0.5 * w), want = peakPhase (w);
        double L = cacheVersion[c] != 0 ? cache[c] : std::log2 (hz);   // start from the last answer
        for (int it = 0; it < 24; ++it)
        {
            double sum = 0.0, slope = 0.0;
            for (int i = 0; i < stages; ++i)
            {
                const double f = std::clamp (std::exp2 (L + offsets[(size_t) i]), 10.0, 0.45 * fs);
                const double g = std::tan (kPiD * f / fs);
                sum += 2.0 * std::atan (th / g);
                slope -= 2.0 * th * (1.0 + g * g) * kPiD * f / fs * 0.69314718056 / (g * g + th * th);
            }
            const double step = slope < -1.0e-9 ? std::clamp ((sum - want) / -slope, -1.0, 1.0) : 0.0;
            L += step;
            if (std::abs (step) < 1.0e-5) break;
        }
        cache[c] = std::clamp (L, 2.0, 16.0);
        cacheVersion[c] = version;
        return cache[c];
    }

    double fs = 48000.0;
    float amount = 0.0f, exponent = 4.0f, slew = 0.1f, stillCoeff = 0.02f;
    bool snapAmount = true, haveVoicing = false;
    int key = -1, scale = -1, numNotes = 0, note = -1;
    std::array<int, 128> notes {};
    std::array<double, 128> cache {};
    std::array<std::uint32_t, 128> cacheVersion {};
    std::uint32_t version = 1;
    double phase = 0.0;
    int blend = 0;
    Character character = Character::classic;
    int stages = 6;
    float spread = 0.0f, feedback = 0.0f;
    std::uint32_t seed = 0;
    std::array<float, kMaxStages> offsets {};
    std::array<std::array<Voice, kMaxCores>, kChannels> voices {};
};

} // namespace gyre::dsp
