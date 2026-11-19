#pragma once
// Gyre's audio engine (everything between the input gain and the output stage):
//
//   x -> Drive -> [ core A | core B | core C ] -> blend with x -> Tone -> Keel -> out
//                      ^ feedback (inside each core)
//
// Three phaser cores per channel. In Swing only core A plays. In Rise / Fall
// (the Vortex) all three play, a third of a cycle apart: each one sweeps up (or
// down) through Depth octaves while a Hann window fades it in and out, so the
// sum is an endless rise or fall (a barber-pole, the Shepard illusion for notches).
// Hann windows a third apart add up to 1.5 everywhere: the weights sum to 1.
//
// Blend: Phase   = (x + y) / sqrt 2   classic notches
//        Inverse = (x - y) / sqrt 2   peaks where the notches were (thin, nasal)
//        Vibrato = y                  phase only: pitch wobble, no notches
// Tone tilts what the phaser changes (phased minus input): dark keeps the swirl low,
// bright keeps it high; the filtered-away band passes the input untouched.
// Keel keeps everything below its frequency dry (an LR4 crossover), so bass never phases.
//
// Click safety (family static standard): every continuous control is smoothed per
// sample; stage cutoffs ramp linearly inside 8-sample sub-blocks; a change of stage
// count, character or blend (which cannot be glided) fades the effect to the driven
// dry signal for 6 ms, swaps, and fades back in over 12 ms.

#include "Phaser.h"

namespace gyre::dsp
{

inline constexpr int kCores = 3;

enum class Blend : int { phase = 0, inverse, vibrato };

struct CoreTarget
{
    float log2Hz = 9.2f;   // centre frequency, log2(Hz)
    float weight = 0.0f;   // 0..1
};

struct EngineParams
{
    Character character = Character::classic;
    int stages = 6;
    Blend blend = Blend::phase;
    float spread = 0.2f;     // 0..1
    float feedback = 0.3f;   // -0.95..0.95
    float drive = 0.0f;      // 0..1
    float tone = 0.0f;       // -1..1
    float keelHz = 20.0f;    // 20 = off
    std::uint32_t seed = 1;
    std::array<std::array<CoreTarget, kCores>, 2> cores {};   // [channel][core]
};

class GyreEngine
{
public:
    static constexpr int kSub = 8;

    void prepare (double sampleRate)
    {
        fs = (float) sampleRate;
        for (auto& ch : cores) for (auto& c : ch) c.prepare (sampleRate);
        fbS.prepare (sampleRate, 20.0f);
        driveS.prepare (sampleRate, 25.0f);
        toneS.prepare (sampleRate, 25.0f);
        for (int c = 0; c < 2; ++c)
        {
            toneLp[c].prepare (sampleRate); toneLp[c].setCutoff (1200.0f);
            toneHp[c].prepare (sampleRate); toneHp[c].setCutoff (420.0f);
            keelDry[c].prepare (sampleRate);
            keelWet[c].prepare (sampleRate);
        }
        logCoeff = std::exp (-1.0f / (0.005f * fs));
        wCoeff = logCoeff;
        fadeOut = 1.0f / (0.006f * fs);
        fadeIn = 1.0f / (0.012f * fs);
        keelStep = 1.0f / (0.030f * fs);
        primed = false;
        reset();
    }

    void reset()
    {
        for (auto& ch : cores) for (auto& c : ch) c.reset();
        for (int c = 0; c < 2; ++c) { toneLp[c].reset(); toneHp[c].reset(); keelDry[c].reset(); keelWet[c].reset(); }
        dormant = {};
        for (auto& ch : dormant) ch.fill (true);
    }

    // The next setParams jumps straight to its settings and clears the stages (used
    // while the output is fully faded to dry during a sound change: never heard).
    void snapOnNextParams() noexcept { primed = false; }

    void setParams (const EngineParams& p) noexcept
    {
        pending = p;
        if (! primed)
        {
            for (auto& ch : cores) for (auto& c : ch) c.reset();
            voicing = voicingTarget = 0.0f;
            active = p;
            applyVoicing();
            for (int c = 0; c < 2; ++c)
                for (int k = 0; k < kCores; ++k)
                {
                    logCur[c][k] = logTgt[c][k] = p.cores[(size_t) c][(size_t) k].log2Hz;
                    wCur[c][k] = wTgt[c][k] = p.cores[(size_t) c][(size_t) k].weight;
                }
            fbS.snapTo (std::clamp (p.feedback, -0.95f, 0.95f));
            driveS.snapTo (clamp01 (p.drive));
            toneS.snapTo (std::clamp (p.tone, -1.0f, 1.0f));
            keelLin = keelTarget (p.keelHz);
            setKeel (p.keelHz);
            snapCutoffs = true;
            primed = true;
        }

        // Stage count, character and blend cannot glide: fade to dry, swap, fade back.
        if (needsVoicingFade (p)) voicingTarget = 1.0f;

        // Continuous controls.
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < kCores; ++k)
            {
                const auto& t = p.cores[(size_t) c][(size_t) k];
                // A Vortex core wrapping round (top to bottom) does so at zero weight:
                // jump straight there instead of sweeping back through the spectrum.
                if (std::abs (t.log2Hz - logCur[c][k]) > 1.5f && wCur[c][k] < 0.02f && t.weight < 0.02f)
                    logCur[c][k] = t.log2Hz;
                logTgt[c][k] = t.log2Hz;
                wTgt[c][k] = clamp01 (t.weight);
            }
        fbS.setTarget (std::clamp (p.feedback, -0.95f, 0.95f));
        driveS.setTarget (clamp01 (p.drive));
        toneS.setTarget (std::clamp (p.tone, -1.0f, 1.0f));
        keelGoal = keelTarget (p.keelHz);
        if (p.keelHz > 20.0f) setKeel (p.keelHz);   // off: keep the last split while it fades out

        active.spread = p.spread;
        active.seed = p.seed;
        active.keelHz = p.keelHz;
        if (voicingTarget == 0.0f) updateOffsets();
    }

    // n <= 32 (one control block).
    void process (float* L, float* R, int n) noexcept
    {
        float* io[2] = { L, R };

        // Centres and weights move in a straight line across the block when the step is
        // small (any sweep, even the Vortex at 20 Hz), so a Vortex core's window stays
        // exactly where the processor put it; a big step (a mode or preset change) glides
        // over ~5 ms instead.
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < kCores; ++k)
            {
                const float dl = logTgt[c][k] - logCur[c][k];
                logLinear[c][k] = std::abs (dl) <= 0.5f;
                logInc[c][k] = dl / (float) n;
                const float dw = wTgt[c][k] - wCur[c][k];
                wLinear[c][k] = std::abs (dw) <= 0.12f;
                wInc[c][k] = dw / (float) n;
            }

        for (int start = 0; start < n; start += kSub)
        {
            const int len = std::min (kSub, n - start);
            prepareSub (len);

            for (int i = start; i < start + len; ++i)
            {
                // Voicing fade (stage count / character / blend changes).
                if (voicing != voicingTarget)
                {
                    voicing = voicingTarget > voicing ? std::min (voicingTarget, voicing + fadeOut)
                                                      : std::max (voicingTarget, voicing - fadeIn);
                    if (voicing >= 1.0f && voicingTarget == 1.0f) swapVoicing();
                }
                const float vf = voicing * voicing * (3.0f - 2.0f * voicing);   // 0 = effect, 1 = driven dry

                const float fb = fbS.next(), drv = driveS.next(), tone = toneS.next();
                const float comp = feedbackCompensation (fb);
                // Drive: tanh into the stages, gently auto-levelled (small signals gain at most
                // +4 dB at 100%), blended in from 0 so turning it up from off is seamless.
                const float driveG = 1.0f + 4.0f * drv;
                const float driveNorm = std::pow (driveG, -0.7f);
                const float driveMix = std::min (1.0f, 5.0f * drv);
                const float loop = traits (active.character).loopDrive;

                // Keel fades in and out along an S-curve (the same pattern as Bass Mono).
                if (keelLin != keelGoal)
                    keelLin = keelGoal > keelLin ? std::min (keelGoal, keelLin + keelStep) : std::max (keelGoal, keelLin - keelStep);
                const float keel = keelLin * keelLin * (3.0f - 2.0f * keelLin);

                float w[2][kCores];
                for (int c = 0; c < 2; ++c)
                    for (int k = 0; k < kCores; ++k)
                    {
                        float& wc = wCur[c][k];
                        wc = wLinear[c][k] ? (wInc[c][k] > 0.0f ? std::min (wTgt[c][k], wc + wInc[c][k]) : std::max (wTgt[c][k], wc + wInc[c][k]))
                                           : wTgt[c][k] + wCoeff * (wc - wTgt[c][k]);
                        w[c][k] = wc;
                    }

                for (int c = 0; c < 2; ++c)
                {
                    const float x = io[c][i];
                    const float xd = driveMix > 0.0f ? x + driveMix * (std::tanh (driveG * x) * driveNorm - x) : x;

                    float Y = 0.0f;
                    for (int k = 0; k < kCores; ++k)
                        if (! dormant[(size_t) c][(size_t) k])
                            Y += w[c][k] * cores[c][k].tick (xd, fb, loop);

                    float phased;
                    switch (active.blend)
                    {
                        case Blend::inverse: phased = kBlendGain * (xd - Y); break;
                        case Blend::vibrato: phased = Y; break;
                        case Blend::phase:
                        default:             phased = kBlendGain * (xd + Y); break;
                    }
                    phased *= comp;

                    // Tone: tilts what the phaser changes (phased - x), not the sound itself.
                    // Where it is filtered away the input passes untouched, at its own level.
                    // The filters always run, so Tone never switches them in with stale state.
                    {
                        const float diff = phased - xd;
                        const float lp = toneLp[c].lowpass (diff);
                        const float hp = toneHp[c].highpass (diff);
                        phased = xd + (tone < 0.0f ? diff + -tone * (lp - diff) : diff + tone * (hp - diff));
                    }
                    phased += vf * (xd - phased);

                    // Keel: low band from the clean input, the rest phased. Both splits
                    // always run so the Keel can fade in without a jump.
                    const float low = keelDry[c].lowpass (x);
                    const float high = keelWet[c].highpass (phased);
                    float y = phased + keel * (low + high - phased);
                    io[c][i] = std::isfinite (y) ? y : 0.0f;
                }
            }
        }
    }

    // For the UI: smoothed centre (log2 Hz) and weight of core k on the left channel,
    // and the stage offsets now in use.
    float coreLog2Hz (int ch, int k) const noexcept { return logCur[ch][k]; }
    float coreWeight (int ch, int k) const noexcept { return wCur[ch][k]; }
    const std::array<float, kMaxStages>& offsets() const noexcept { return stageOff; }
    int stages() const noexcept { return active.stages; }
    Character character() const noexcept { return active.character; }
    Blend blend() const noexcept { return active.blend; }
    float feedback() const noexcept { return fbS.getCurrent(); }
    float tone() const noexcept { return toneS.getCurrent(); }

private:
    static float keelTarget (float hz) noexcept { return std::clamp ((hz - 20.0f) * 0.1f, 0.0f, 1.0f); }
    void setKeel (float hz) noexcept
    {
        const float f = std::clamp (hz, 20.0f, 500.0f);
        for (int c = 0; c < 2; ++c) { keelDry[c].setCutoff (f); keelWet[c].setCutoff (f); }
    }

    bool needsVoicingFade (const EngineParams& p) const noexcept
    {
        return p.stages != active.stages || p.character != active.character || p.blend != active.blend;
    }

    void swapVoicing() noexcept
    {
        const int oldStages = active.stages;
        active.character = pending.character;
        active.blend = pending.blend;
        active.stages = pending.stages;
        applyVoicing();
        if (active.stages > oldStages)
            for (auto& ch : cores) for (auto& c : ch) c.clearFrom (oldStages);
        snapCutoffs = true;   // inaudible: the effect is fully faded out
        voicingTarget = 0.0f;
    }

    void applyVoicing() noexcept
    {
        active.stages = std::clamp (active.stages, 1, kMaxStages);
        updateOffsets();
    }

    void updateOffsets() noexcept
    {
        stageOffsets (active.character, active.stages, active.spread, active.seed, stageOff.data());
    }

    // Stage cutoffs for the end of this sub-block (the centre smoother run `len` samples
    // ahead), handed to each core to ramp towards. Wakes or parks cores as weights move.
    void prepareSub (int len) noexcept
    {
        const float ahead = std::pow (logCoeff, (float) len);
        float hz[kMaxStages];
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < kCores; ++k)
            {
                bool& sleeping = dormant[(size_t) c][(size_t) k];
                if (wTgt[c][k] <= 0.0f && wCur[c][k] < 1.0e-5f)
                {
                    wCur[c][k] = 0.0f;
                    logCur[c][k] = logTgt[c][k];
                    sleeping = true;
                    continue;
                }
                // The centre moves (linearly, or gliding for a big jump); the cores ramp to where it ends.
                const float endLog = logLinear[c][k]
                    ? (logInc[c][k] > 0.0f ? std::min (logTgt[c][k], logCur[c][k] + logInc[c][k] * (float) len)
                                           : std::max (logTgt[c][k], logCur[c][k] + logInc[c][k] * (float) len))
                    : logTgt[c][k] + ahead * (logCur[c][k] - logTgt[c][k]);
                logCur[c][k] = endLog;
                for (int s = 0; s < active.stages; ++s)
                    hz[s] = std::exp2 (std::clamp (endLog + stageOff[(size_t) s], 3.3f, 14.6f));
                if (sleeping)
                {
                    cores[c][k].reset();   // wakes from silence at zero weight: no stale state
                    sleeping = false;
                    cores[c][k].setCutoffs (hz, active.stages, len, true);
                }
                else
                    cores[c][k].setCutoffs (hz, active.stages, len, snapCutoffs);
            }
        snapCutoffs = false;
    }

    float fs = 48000.0f;
    EngineParams active, pending;
    PhaserCore cores[2][kCores];
    float logCur[2][kCores] {}, logTgt[2][kCores] {}, logInc[2][kCores] {};
    float wCur[2][kCores] {}, wTgt[2][kCores] {}, wInc[2][kCores] {};
    bool logLinear[2][kCores] {}, wLinear[2][kCores] {};
    float wCoeff = 0.99f;
    Smoother fbS, driveS, toneS;
    OnePole toneLp[2], toneHp[2];
    LinkwitzRiley keelDry[2], keelWet[2];
    std::array<std::array<bool, kCores>, 2> dormant {};
    std::array<float, kMaxStages> stageOff {};
    float logCoeff = 0.99f;
    float voicing = 0.0f, voicingTarget = 0.0f, fadeOut = 0.01f, fadeIn = 0.005f;
    float keelLin = 0.0f, keelGoal = 0.0f, keelStep = 0.001f;
    bool primed = false, snapCutoffs = true;
};

} // namespace gyre::dsp
