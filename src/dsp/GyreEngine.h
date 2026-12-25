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
// 1.2:
//   Twin   - a second set of cores (its own stage count, an octave Offset from the main
//            sweep, moving the Same way or Mirrored around the centre) in Parallel (the
//            two phasers averaged) or in Series (the twin phases the phased sound). Twin
//            Mix crossfades it in. Off: its cores sleep and the main path is untouched.
//   Crown  - the top-end twin of Keel: everything above it stays dry (an LR4 split), so
//            together they phase only a band. Its dry band passes the Keel's crossover
//            too, so the two bands meet in phase. 20 kHz = off.
//   Duck   - pulls the phased sound back to the input while the listened-to signal is
//            loud (the processor turns level into a 0..1 amount; smoothed here).
//   Wander - every stage drifts slowly on its own (and the whole sweep a little), like
//            aging analogue parts. Seeded: the same seed wanders the same way.
//   With all four at their defaults the engine computes exactly what 1.1 did.
//
// Click safety (family static standard): every continuous control is smoothed per
// sample; stage cutoffs ramp linearly inside 8-sample sub-blocks; a change of stage
// count, character or blend (which cannot be glided) fades the effect to the driven
// dry signal for 6 ms, swaps, and fades back in over 12 ms.

#include "Phaser.h"

namespace gyre::dsp
{

inline constexpr int kCores = 3;
inline constexpr int kAllCores = 2 * kCores;   // main cores 0..2, Twin cores 3..5 (1.2)

enum class Blend : int { phase = 0, inverse, vibrato };
enum class TwinMode : int { off = 0, parallel, series };

/** Wander: how far a stage drifts (octaves) at 100%, and how far the whole sweep does. */
inline constexpr float kWanderStageOct = 0.12f;
inline constexpr float kWanderCommonOct = 0.05f;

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
    std::array<std::array<CoreTarget, kAllCores>, 2> cores {};   // [channel][core]: main 0..2, Twin 3..5

    // 1.2
    TwinMode twinMode = TwinMode::off;
    int twinStages = 4;
    float twinMix = 1.0f;        // 0..1
    float crownHz = 20000.0f;    // 20000 = off
    float duck = 0.0f;           // 0..1: how much of the effect is pulled back right now
    float wander = 0.0f;         // 0..1
    float wanderHz = 0.3f;       // how fast the stages wander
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
        twinS.prepare (sampleRate, 30.0f);   // Twin Mix (the knob)
        duckS.prepare (sampleRate, 5.0f);
        for (int c = 0; c < 2; ++c)
        {
            toneLp[c].prepare (sampleRate); toneLp[c].setCutoff (1200.0f);
            toneHp[c].prepare (sampleRate); toneHp[c].setCutoff (420.0f);
            keelDry[c].prepare (sampleRate);
            keelWet[c].prepare (sampleRate);
            crownWet[c].prepare (sampleRate);
            crownDry[c].prepare (sampleRate);
        }
        logCoeff = std::exp (-1.0f / (0.005f * fs));
        // The twin's cores take big jumps (Direction flipped, Offset jumped) over 20 ms: an
        // octave leap of a whole second phaser in 5 ms is a zip.
        twinLogCoeff = std::exp (-1.0f / (0.020f * fs));
        wCoeff = logCoeff;
        fadeOut = 1.0f / (0.006f * fs);
        fadeIn = 1.0f / (0.012f * fs);
        keelStep = 1.0f / (0.030f * fs);
        keelStepDucked = 1.0f / (0.080f * fs);
        crownStep = 1.0f / (0.050f * fs);
        twinStep = 1.0f / (0.040f * fs);   // Twin on / off: a 40 ms S-curve
        crownGlide = std::exp (-1.0f / (0.040f * fs));
        primed = false;
        reset();
    }

    void reset()
    {
        for (auto& ch : cores) for (auto& c : ch) c.reset();
        for (int c = 0; c < 2; ++c)
        {
            toneLp[c].reset(); toneHp[c].reset(); keelDry[c].reset(); keelWet[c].reset();
            crownWet[c].reset(); crownDry[c].reset();
        }
        dormant = {};
        for (auto& ch : dormant) ch.fill (true);
        wanderPhase = {};
        wanderOff = {};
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
            active.twinStages = std::clamp (p.twinStages, 1, kMaxStages);
            applyVoicing();
            updateTwinOffsets();
            twinS.snapTo (clamp01 (p.twinMix));
            twinLin = twinGoal = p.twinMode != TwinMode::off ? 1.0f : 0.0f;
            duckS.snapTo (clamp01 (p.duck));
            wanderAmt = clamp01 (p.wander);
            crownLin = crownTarget (p.crownHz);
            crownLog = crownLogGoal = std::log2 (std::clamp (p.crownHz, 1000.0f, 20000.0f));
            setCrown (p.crownHz);
            for (int c = 0; c < 2; ++c)
                for (int k = 0; k < kAllCores; ++k)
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

        // Twin: while it is fully off, take its mode and stage count straight away (its
        // cores sleep); while it plays, a change of either fades to dry and swaps.
        const bool twinOn = p.twinMode != TwinMode::off;
        if (twinOn && twinSilent())
        {
            const bool stagesChange = p.twinStages != active.twinStages;
            active.twinMode = p.twinMode;
            active.twinStages = std::clamp (p.twinStages, 1, kMaxStages);
            if (stagesChange) updateTwinOffsets();
        }
        twinS.setTarget (clamp01 (p.twinMix));
        twinGoal = twinOn ? 1.0f : 0.0f;

        // Stage count, character and blend cannot glide: fade to dry, swap, fade back.
        if (needsVoicingFade (p)) voicingTarget = 1.0f;

        // Continuous controls.
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < kAllCores; ++k)
            {
                auto t = p.cores[(size_t) c][(size_t) k];
                // Twin: its cores keep playing while the twin fades out, then sleep (so the path
                // never drops out half-faded). They wake at full weight: the S-curve fade alone
                // brings them in, from silence and with no corner.
                if (k >= kCores)
                {
                    if (! twinOn && twinLin <= 0.0f) t.weight = 0.0f;
                    else if (dormant[(size_t) c][(size_t) k] && twinLin <= 0.0f) wCur[c][k] = clamp01 (t.weight);
                }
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
        crownGoal = crownTarget (p.crownHz);
        if (p.crownHz < 20000.0f) crownLogGoal = std::log2 (std::clamp (p.crownHz, 1000.0f, 20000.0f));   // off: keep the last split
        duckS.setTarget (clamp01 (p.duck));
        wanderGoal = clamp01 (p.wander);
        active.wanderHz = std::clamp (p.wanderHz, 0.01f, 5.0f);

        active.spread = p.spread;
        active.seed = p.seed;
        active.keelHz = p.keelHz;
        if (voicingTarget == 0.0f) { updateOffsets(); updateTwinOffsets(); }
    }

    // n <= 32 (one control block).
    void process (float* L, float* R, int n) noexcept
    {
        float* io[2] = { L, R };
        advanceWander (n);
        // Crown's split glides in octaves (~40 ms), so a jumped knob never sweeps the
        // crossover across the spectrum in a few milliseconds.
        if (crownLog != crownLogGoal)
        {
            crownLog = crownLogGoal + std::pow (crownGlide, (float) n) * (crownLog - crownLogGoal);
            if (std::abs (crownLog - crownLogGoal) < 1.0e-4f) crownLog = crownLogGoal;
            setCrown (std::exp2 (crownLog));
        }

        // Centres and weights move in a straight line across the block when the step is
        // small (any sweep, even the Vortex at 20 Hz), so a Vortex core's window stays
        // exactly where the processor put it; a big step (a mode or preset change) glides
        // over ~5 ms instead.
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < kAllCores; ++k)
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
                if (twinLin != twinGoal)
                    twinLin = twinGoal > twinLin ? std::min (twinGoal, twinLin + twinStep) : std::max (twinGoal, twinLin - twinStep);
                const float tm = twinS.next() * twinLin * twinLin * (3.0f - 2.0f * twinLin);   // exactly 0 when off
                float duck = duckS.next();
                if (duck < 1.0e-6f && duckS.getTarget() <= 0.0f) { duckS.snapTo (0.0f); duck = 0.0f; }   // exactly off again
                const float comp = feedbackCompensation (fb);
                // Drive: tanh into the stages, gently auto-levelled (small signals gain at most
                // +4 dB at 100%), blended in from 0 so turning it up from off is seamless.
                const float driveG = 1.0f + 4.0f * drv;
                const float driveNorm = std::pow (driveG, -0.7f);
                const float driveMix = std::min (1.0f, 5.0f * drv);
                const float loop = traits (active.character).loopDrive;

                // Keel fades in and out along an S-curve (the same pattern as Bass Mono).
                // While Duck works the phased sound sits near the dry one, and the Keel's fade is a
                // crossfade between the dry sound and its phase-rotated split: take it slower then
                // (80 ms; 1.1's 30 ms otherwise).
                if (keelLin != keelGoal)
                {
                    const float ks = duck > 0.0f ? keelStepDucked : keelStep;
                    keelLin = keelGoal > keelLin ? std::min (keelGoal, keelLin + ks) : std::max (keelGoal, keelLin - ks);
                }
                const float keel = keelLin * keelLin * (3.0f - 2.0f * keelLin);
                if (crownLin != crownGoal)
                    crownLin = crownGoal > crownLin ? std::min (crownGoal, crownLin + crownStep) : std::max (crownGoal, crownLin - crownStep);
                const float crown = crownLin * crownLin * (3.0f - 2.0f * crownLin);

                float w[2][kAllCores];
                for (int c = 0; c < 2; ++c)
                    for (int k = 0; k < kAllCores; ++k)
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

                    // Twin (1.2). Its cores only run while they have weight, so Off costs nothing.
                    bool twinAwake = false;
                    for (int k = kCores; k < kAllCores; ++k) twinAwake = twinAwake || ! dormant[(size_t) c][(size_t) k];
                    if (twinAwake && active.twinMode == TwinMode::parallel)
                    {
                        float Yt = 0.0f;
                        for (int k = kCores; k < kAllCores; ++k)
                            if (! dormant[(size_t) c][(size_t) k])
                                Yt += w[c][k] * cores[c][k].tick (xd, fb, loop);
                        Y += tm * 0.5f * (Yt - Y);   // the two phasers averaged
                    }

                    float phased = blendWith (xd, Y) * comp;

                    if (twinAwake && active.twinMode == TwinMode::series)
                    {
                        // The twin phases the phased sound.
                        float Yt = 0.0f;
                        for (int k = kCores; k < kAllCores; ++k)
                            if (! dormant[(size_t) c][(size_t) k])
                                Yt += w[c][k] * cores[c][k].tick (phased, fb, loop);
                        phased += tm * (blendWith (phased, Yt) * comp - phased);
                    }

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

                    // Crown (1.2): the top band from the clean input. That input takes the
                    // same Keel crossover as the rest (low + high of the dry filter), so the
                    // two meet in phase. All four filters always run, so Crown fades in clean.
                    const float dryRef = x + keel * (low + keelDry[c].highpass (x) - x);
                    const float body = crownWet[c].lowpass (y);
                    const float top = crownDry[c].highpass (dryRef);
                    const float dryBody = crownDry[c].lowpass (dryRef);
                    if (crown > 0.0f) y += crown * (body + top - y);

                    // Duck (1.2): back towards the input, taken through the same Keel and Crown
                    // splits, so it never crossfades two phase-rotated copies of the dry sound.
                    // With Keel and Crown off that is exactly the input.
                    if (duck > 0.0f)
                    {
                        const float dry = crown > 0.0f ? dryRef + crown * (dryBody + top - dryRef) : dryRef;
                        y += duck * (dry - y);
                    }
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
    float twinMix() const noexcept { return twinS.getCurrent() * twinLin * twinLin * (3.0f - 2.0f * twinLin); }   // as heard
    TwinMode twinMode() const noexcept { return active.twinMode; }
    int twinStages() const noexcept { return active.twinStages; }
    const std::array<float, kMaxStages>& twinOffsets() const noexcept { return twinOff; }
    float duckAmount() const noexcept { return duckS.getCurrent(); }

private:
    float blendWith (float dry, float Y) const noexcept
    {
        switch (active.blend)
        {
            case Blend::inverse: return kBlendGain * (dry - Y);
            case Blend::vibrato: return Y;
            case Blend::phase:
            default:             return kBlendGain * (dry + Y);
        }
    }

    bool twinSilent() const noexcept
    {
        if (twinGoal > 0.0f || twinLin > 0.0f) return false;
        for (const auto& ch : dormant)
            for (int k = kCores; k < kAllCores; ++k) if (! ch[(size_t) k]) return false;
        return true;
    }

    static float crownTarget (float hz) noexcept { return std::clamp ((20000.0f - hz) / 2000.0f, 0.0f, 1.0f); }
    void setCrown (float hz) noexcept
    {
        const float f = std::clamp (hz, 1000.0f, std::min (20000.0f, 0.45f * fs));
        for (int c = 0; c < 2; ++c) { crownWet[c].setCutoff (f); crownDry[c].setCutoff (f); }
    }

    // Wander: per channel and stage, a smooth seeded random walk (cosine between random
    // points), each at its own pace around Wander Speed; plus a slower walk shared by
    // all stages that moves the whole sweep. Advanced once per process() call.
    void advanceWander (int n) noexcept
    {
        if (wanderGoal <= 0.0f && wanderAmt <= 0.0f) return;
        const float a = 1.0f - std::exp (-(float) n / (0.05f * fs));
        wanderAmt += a * (wanderGoal - wanderAmt);
        if (wanderGoal <= 0.0f && wanderAmt < 1.0e-5f) { wanderAmt = 0.0f; wanderOff = {}; return; }
        const double dt = (double) n / (double) fs;
        for (int c = 0; c < 2; ++c)
        {
            const std::uint32_t base = active.seed * 2654435761u + (std::uint32_t) c * 977u;
            auto walk = [&] (int id, float pace)
            {
                double& ph = wanderPhase[(size_t) c][(size_t) id];
                ph += dt * (double) (active.wanderHz * pace);
                const auto i0 = (std::uint32_t) (std::int64_t) std::floor (ph);
                const float f = (float) (ph - std::floor (ph));
                const float p0 = 2.0f * hash01 (base + (std::uint32_t) id * 7919u, i0) - 1.0f;
                const float p1 = 2.0f * hash01 (base + (std::uint32_t) id * 7919u, i0 + 1u) - 1.0f;
                return p0 + (0.5f - 0.5f * std::cos (kPi * f)) * (p1 - p0);
            };
            const float common = kWanderCommonOct * walk (kWanderSlots - 1, 0.45f);
            for (int s = 0; s < kWanderSlots - 1; ++s)
            {
                const float pace = 0.7f + 0.6f * hash01 (base + 31u, (std::uint32_t) s);
                wanderOff[(size_t) c][(size_t) s] = wanderAmt * (kWanderStageOct * walk (s, pace) + common);
            }
        }
    }
    static float keelTarget (float hz) noexcept { return std::clamp ((hz - 20.0f) * 0.1f, 0.0f, 1.0f); }
    void setKeel (float hz) noexcept
    {
        const float f = std::clamp (hz, 20.0f, 500.0f);
        for (int c = 0; c < 2; ++c) { keelDry[c].setCutoff (f); keelWet[c].setCutoff (f); }
    }

    bool needsVoicingFade (const EngineParams& p) const noexcept
    {
        const bool twinChange = p.twinMode != TwinMode::off && ! twinSilent()
                                && (p.twinMode != active.twinMode || p.twinStages != active.twinStages);
        return p.stages != active.stages || p.character != active.character || p.blend != active.blend || twinChange;
    }

    void swapVoicing() noexcept
    {
        const int oldStages = active.stages;
        active.character = pending.character;
        active.blend = pending.blend;
        active.stages = pending.stages;
        applyVoicing();
        if (active.stages > oldStages)
            for (auto& ch : cores) for (int k = 0; k < kCores; ++k) ch[k].clearFrom (oldStages);
        if (pending.twinMode != TwinMode::off)
        {
            // Inaudible here too: clear the twin and take its new mode and stage count.
            const bool twinChanged = pending.twinMode != active.twinMode || pending.twinStages != active.twinStages;
            active.twinMode = pending.twinMode;
            active.twinStages = std::clamp (pending.twinStages, 1, kMaxStages);
            updateTwinOffsets();
            if (twinChanged)
                for (auto& ch : cores) for (int k = kCores; k < kAllCores; ++k) ch[k].reset();
        }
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

    // The twin is its own unit: same character and spread, different part tolerances.
    void updateTwinOffsets() noexcept
    {
        stageOffsets (active.character, active.twinStages, active.spread, active.seed ^ 0x5bd1e995u, twinOff.data());
    }

    // Stage cutoffs for the end of this sub-block (the centre smoother run `len` samples
    // ahead), handed to each core to ramp towards. Wakes or parks cores as weights move.
    void prepareSub (int len) noexcept
    {
        const float ahead = std::pow (logCoeff, (float) len);
        const float twinAhead = std::pow (twinLogCoeff, (float) len);

        float hz[kMaxStages];
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < kAllCores; ++k)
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
                    : logTgt[c][k] + (k >= kCores ? twinAhead : ahead) * (logCur[c][k] - logTgt[c][k]);
                logCur[c][k] = endLog;
                const bool twin = k >= kCores;
                const int numStages = twin ? active.twinStages : active.stages;
                const auto& off = twin ? twinOff : stageOff;
                if (wanderAmt > 0.0f)
                {
                    // Wander slots: main stages 0..23, twin stages offset by 12 (wrapping),
                    // so the twin's parts wander on their own.
                    for (int s = 0; s < numStages; ++s)
                        hz[s] = std::exp2 (std::clamp (endLog + off[(size_t) s]
                                                       + wanderOff[(size_t) c][(size_t) ((s + (twin ? 12 : 0)) % kMaxStages)], 3.3f, 14.6f));
                }
                else
                    for (int s = 0; s < numStages; ++s)
                        hz[s] = std::exp2 (std::clamp (endLog + off[(size_t) s], 3.3f, 14.6f));
                if (sleeping)
                {
                    cores[c][k].reset();   // wakes from silence at zero weight: no stale state
                    sleeping = false;
                    cores[c][k].setCutoffs (hz, numStages, len, true);
                }
                else
                    cores[c][k].setCutoffs (hz, numStages, len, snapCutoffs);
            }
        snapCutoffs = false;
    }

    float fs = 48000.0f;
    EngineParams active, pending;
    PhaserCore cores[2][kAllCores];
    float logCur[2][kAllCores] {}, logTgt[2][kAllCores] {}, logInc[2][kAllCores] {};
    float wCur[2][kAllCores] {}, wTgt[2][kAllCores] {}, wInc[2][kAllCores] {};
    bool logLinear[2][kAllCores] {}, wLinear[2][kAllCores] {};
    float wCoeff = 0.99f;
    Smoother fbS, driveS, toneS, twinS, duckS;
    OnePole toneLp[2], toneHp[2];
    LinkwitzRiley keelDry[2], keelWet[2], crownWet[2], crownDry[2];
    std::array<std::array<bool, kAllCores>, 2> dormant {};
    std::array<float, kMaxStages> stageOff {}, twinOff {};
    static constexpr int kWanderSlots = kMaxStages + 1;   // one per stage, plus the shared walk
    std::array<std::array<double, kWanderSlots>, 2> wanderPhase {};
    std::array<std::array<float, kMaxStages>, 2> wanderOff {};
    float wanderAmt = 0.0f, wanderGoal = 0.0f;
    float crownLin = 0.0f, crownGoal = 0.0f, crownStep = 0.001f;
    float twinLin = 0.0f, twinGoal = 0.0f, twinStep = 0.001f;
    float crownLog = 14.29f, crownLogGoal = 14.29f, crownGlide = 0.999f;
    float logCoeff = 0.99f, twinLogCoeff = 0.99f;
    float voicing = 0.0f, voicingTarget = 0.0f, fadeOut = 0.01f, fadeIn = 0.005f;
    float keelLin = 0.0f, keelGoal = 0.0f, keelStep = 0.001f, keelStepDucked = 0.001f;
    bool primed = false, snapCutoffs = true;
};

} // namespace gyre::dsp
