#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace gyre
{
using namespace juce;

namespace
{
const Identifier kSlotType ("SLOT");
const Identifier kSrcProp ("src"), kDstProp ("dst"), kAmtProp ("amt");
} // namespace

// ---------------------------------------------------------------------------
GyreProcessor::GyreProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, &undo, "GYRE", createParameterLayout())
{
    for (int i = 0; i < kNumParams; ++i)
    {
        raw[(size_t) i] = apvts.getRawParameterValue (def (i).id);
        jassert (raw[(size_t) i] != nullptr);
        ranges[(size_t) i] = apvts.getParameterRange (def (i).id);
    }
    lfos[0].setIndex (0);
    lfos[1].setIndex (1);

    ensureStateStructure();
    apvts.state.addListener (this);
    refreshFromState();

    // A loaded state: audio-side data at once from the incoming tree, then the live
    // tree's structure once stateGuard has put it in place on the message thread.
    stateGuard.onDeferredLoad = [this] (const ValueTree& t) { refreshFrom (t); };
    stateGuard.onApplied = [this] { ensureStateStructure(); refreshFromState(); };

    presets.load (0);            // start on the Init preset
    undo.clearUndoHistory();     // loading Init is not an undoable edit
}

GyreProcessor::~GyreProcessor()
{
    apvts.state.removeListener (this);
}

bool GyreProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void GyreProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sampleRateHz = sampleRate;
    takeSound();
    seenSoundChange = soundGate.current();   // a change made while stopped is simply current now
    holdingSound = false;
    transition = transitionTarget = 0.0f;
    transitionOut = (float) (1.0 / (0.010 * sampleRate));   // fade to dry in 10 ms
    transitionIn  = (float) (1.0 / (0.030 * sampleRate));   // back in over 30 ms
    swapHoldSamples = (int) std::lround (sampleRate * kSwapHoldMs * 0.001);
    swapHold = 0;
    engine.prepare (sampleRate);
    output.prepare (sampleRate);
    inGainS.prepare (sampleRate, 20.0f);
    inGainS.snapTo (Decibels::decibelsToGain (cur[(size_t) idx (P::inGain)]));
    dry.setSize (2, samplesPerBlock);
    for (auto& l : lfos) l.reset();
    env.reset();
    drift.reset();
    current.reset();
    whirlRamp = 0.0f;
    vibeLag[0] = vibeLag[1] = 0.0f;
    lastOutPeak = 0.0f;
    hostResetPending = false;
    clearPending = clearFadeIn = wasPlaying = false;

    // Prime every engine with the current settings so nothing glides from zero.
    dsp::Transport t;
    t.sampleRate = sampleRate;
    t.bpm = cur[(size_t) idx (P::tempo)];
    runControl (kControlBlock, 0.0f, t);
}

void GyreProcessor::reset()
{
    // Hosts call this on stop, seek and loop restarts (VST3 setProcessing, CLAP
    // reset), often while the feedback is still ringing and from any thread.
    // 1.0.0 cleared every stage here: a hard cut, heard as static. Now the audio
    // thread decides at its next block (see processBlock): a clean reset from
    // silence; under sound the tails ring on, or fade out with Clear on Stop.
    hostResetPending.store (true, std::memory_order_release);
}

// ---------------------------------------------------------------------------
// Patch data
void GyreProcessor::ensureStateStructure()
{
    auto m = apvts.state.getChildWithName (kMatrixType);
    if (! m.isValid()) { m = ValueTree (kMatrixType); apvts.state.appendChild (m, nullptr); }
    while (m.getNumChildren() < kMatrixSlots)
    {
        ValueTree s (kSlotType);
        s.setProperty (kSrcProp, 0, nullptr);
        s.setProperty (kDstProp, "", nullptr);
        s.setProperty (kAmtProp, 0.0f, nullptr);
        m.appendChild (s, nullptr);
    }
}

ValueTree GyreProcessor::matrixTree() const { return apvts.state.getChildWithName (kMatrixType); }

void GyreProcessor::refreshFrom (const ValueTree& st)
{
    const auto m = st.getChildWithName (kMatrixType);
    for (int i = 0; i < kMatrixSlots; ++i)
    {
        const auto s = m.getChild (i);
        auto& a = slotsA[(size_t) i];
        const int dst = s.isValid() ? findParam (s.getProperty (kDstProp).toString()) : -1;
        a.src.store (s.isValid() ? jlimit (0, kNumSources - 1, (int) s.getProperty (kSrcProp)) : 0);
        a.dst.store (dst >= 0 && def (dst).modulatable ? dst : -1);
        a.amount.store (s.isValid() ? jlimit (-1.0f, 1.0f, (float) s.getProperty (kAmtProp)) : 0.0f);
    }
}

MatrixSlot GyreProcessor::getSlot (int i) const
{
    MatrixSlot s;
    const auto t = matrixTree().getChild (i);
    if (! t.isValid()) return s;
    s.src = (Src) jlimit (0, kNumSources - 1, (int) t.getProperty (kSrcProp));
    s.dst = findParam (t.getProperty (kDstProp).toString());
    s.amount = (float) t.getProperty (kAmtProp);
    return s;
}

void GyreProcessor::setSlot (int i, const MatrixSlot& s)
{
    auto t = matrixTree().getChild (i);
    if (! t.isValid()) return;
    t.setProperty (kSrcProp, (int) s.src, &undo);
    t.setProperty (kDstProp, s.dst >= 0 ? String (def (s.dst).id) : String(), &undo);
    t.setProperty (kAmtProp, jlimit (-1.0f, 1.0f, s.amount), &undo);
}

void GyreProcessor::clearMatrix()
{
    for (int i = 0; i < kMatrixSlots; ++i) setSlot (i, {});
}

int GyreProcessor::addRoute (Src src, int dst, float amount)
{
    if (dst < 0 || ! def (dst).modulatable) return -1;
    for (int i = 0; i < kMatrixSlots; ++i)   // reuse a route with the same source and destination
    {
        const auto s = getSlot (i);
        if (s.src == src && s.dst == dst) { setSlot (i, { src, dst, amount }); return i; }
    }
    for (int i = 0; i < kMatrixSlots; ++i)
        if (! getSlot (i).isActive()) { setSlot (i, { src, dst, amount }); return i; }
    return -1;
}

void GyreProcessor::removeRoutesTo (int dst)
{
    for (int i = 0; i < kMatrixSlots; ++i)
        if (getSlot (i).dst == dst) setSlot (i, {});
}

Array<int> GyreProcessor::routesTo (int dst) const
{
    Array<int> r;
    for (int i = 0; i < kMatrixSlots; ++i)
    {
        const auto& a = slotsA[(size_t) i];
        if (a.dst.load() == dst && a.src.load() != 0 && a.amount.load() != 0.0f) r.add (i);
    }
    return r;
}

void GyreProcessor::setParamReal (int i, float real)
{
    if (auto* p = apvts.getParameter (def (i).id))
    {
        const float n = p->convertTo0to1 (real);
        if (std::abs (p->getValue() - n) < 1.0e-7f) return;
        p->beginChangeGesture();
        p->setValueNotifyingHost (n);
        p->endChangeGesture();
    }
}

ValueTree GyreProcessor::getPatchState() const
{
    return stateGuard.getState();   // safe from any thread (a host may save off the message thread)
}

void GyreProcessor::applyPatchState (const ValueTree& src, bool notifyHost)
{
    if (! src.hasType (stateGuard.stateType())) return;
    lowkei::SoundChangeGate::Scope change (soundGate);   // a new sound: fade, swap, fade

    if (! notifyHost)
    {
        // Parameters now; the tree on the message thread (see stateGuard hooks).
        stateGuard.setState (src);
        return;
    }

    // Through the host-notifying path, so automation and undo stay in sync.
    for (int i = 0; i < kNumParams; ++i)
    {
        if (i == idx (P::clearStop)) continue;   // a setting, not part of a sound: presets, Spin and A/B keep it
        const auto child = src.getChildWithProperty ("id", def (i).id);
        setParamReal (i, child.isValid() ? (float) child.getProperty ("value") : def (i).def);
    }
    auto& st = apvts.state;
    if (src.hasProperty (kPresetNameProp)) st.setProperty (kPresetNameProp, src.getProperty (kPresetNameProp), &undo);

    auto from = src.getChildWithName (kMatrixType);
    auto to = st.getChildWithName (kMatrixType);
    if (from.isValid() && to.isValid()) to.copyPropertiesAndChildrenFrom (from, &undo);
    ensureStateStructure();
    refreshFromState();
}

namespace
{
// A saved state must survive save -> load -> save byte for byte (hosts and
// clap-validator compare them). Loading turns each value into the parameter's
// 0..1 position and back, which on skewed ranges can move a value by a few
// millionths, so each value is saved as the point that conversion maps to itself.
void makeParamValuesReloadStable (ValueTree& state, AudioProcessorValueTreeState& apvts)
{
    for (auto child : state)
    {
        if (! child.hasType ("PARAM")) continue;
        auto* p = apvts.getParameter (child.getProperty ("id").toString());
        if (p == nullptr) continue;
        auto v = (float) (double) child.getProperty ("value");
        for (int k = 0; k < 8; ++k)   // converges in one or two steps
        {
            const float next = p->convertFrom0to1 (p->convertTo0to1 (v));
            if (next == v) break;
            v = next;
        }
        child.setProperty ("value", v, nullptr);
    }
}
} // namespace

void GyreProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = getPatchState();
    makeParamValuesReloadStable (state, apvts);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void GyreProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (stateGuard.stateType()))
        {
            applyPatchState (ValueTree::fromXml (*xml), false);
            updateHostDisplay (ChangeDetails().withProgramChanged (true));
            MessageManager::callAsync ([safe = WeakReference<GyreProcessor> (this)]
            {
                if (safe != nullptr) safe->presets.restoreSelectionFromState();
            });
        }
}

AudioProcessorEditor* GyreProcessor::createEditor() { return new GyreEditor (*this); }

// ---------------------------------------------------------------------------
// Sound changes (Serato static report, Nov 2026; same pattern as Starfire 1.0.4).
void GyreProcessor::takeSound() noexcept
{
    for (int i = 0; i < kNumParams; ++i) cur[(size_t) i] = raw[(size_t) i]->load (std::memory_order_relaxed);
    for (int i = 0; i < kMatrixSlots; ++i)
    {
        const auto& a = slotsA[(size_t) i];
        slotCur[(size_t) i] = { a.src.load (std::memory_order_relaxed), a.dst.load (std::memory_order_relaxed),
                                a.amount.load (std::memory_order_relaxed) };
    }
}

void GyreProcessor::updateSound() noexcept
{
    // A preset, Spin, A/B or project load started or finished since the last swap:
    // keep the old settings and fade first, rather than letting a block play half-old,
    // half-new settings or change the stage count in one sample.
    const auto change = soundGate.current();
    if (! holdingSound && (change != seenSoundChange || clearPending))
    {
        holdingSound = true;
        transitionTarget = 1.0f;
    }
    if (! holdingSound) { takeSound(); return; }

    if (! soundGate.busy() && transition >= 1.0f && swapHold >= swapHoldSamples)
    {
        // Fully dry, the effect's input silent for 10 ms and every value written: take
        // the whole new sound at once. Every smoother snaps, unheard.
        seenSoundChange = change;
        holdingSound = false;
        if (clearPending)
        {
            // Kill / Clear on Stop: empty every stage and feedback loop while fully dry,
            // then come back in more gently (60 ms) so the plain input never ticks.
            engine.reset();
            output.reset();
            clearPending = false;
            clearFadeIn = true;
        }
        takeSound();
        inGainS.snapTo (Decibels::decibelsToGain (cur[(size_t) idx (P::inGain)]));
        output.snapOnNextParams();
        engine.snapOnNextParams();
        transitionTarget = 0.0f;
    }
}

// One sample of the sound-change crossfade. Returns the S-curve amount (0 = sound,
// 1 = dry). An S-curve, not a straight line: a linear fade's corners are a small tick.
float GyreProcessor::advanceTransition() noexcept
{
    if (transition != transitionTarget)
        transition = transitionTarget > transition ? std::min (transitionTarget, transition + transitionOut)
                                                   : std::max (transitionTarget, transition - (clearFadeIn ? 0.5f * transitionIn : transitionIn));
    if (transition <= 0.0f && transitionTarget <= 0.0f) clearFadeIn = false;
    swapHold = transition >= 1.0f ? std::min (swapHold + 1, swapHoldSamples) : 0;
    return transition * transition * (3.0f - 2.0f * transition);
}

// ---------------------------------------------------------------------------
// Control block: sources -> matrix -> Whirl -> effective values -> Current -> engine.
void GyreProcessor::runControl (int len, float inPeak, const dsp::Transport& t)
{
    const auto seed = (std::uint32_t) cur[(size_t) idx (P::seed)];

    for (int i = 0; i < kNumParams; ++i)
        norm[(size_t) i] = ranges[(size_t) i].convertTo0to1 (cur[(size_t) i]);

    // Sources (LFO / Drift rates use last block's modulated values).
    for (int l = 0; l < 2; ++l)
    {
        const int base = idx (P::lfo1Shape) + l * 4;
        dsp::LfoParams lp;
        lp.shape = (dsp::LfoShape) (int) cur[(size_t) base];
        lp.rateHz = eff[(size_t) base + 1] > 0.0f ? eff[(size_t) base + 1] : cur[(size_t) base + 1];
        lp.sync = cur[(size_t) base + 2] > 0.5f;
        lp.division = (int) cur[(size_t) base + 3];
        srcVal[(int) Src::lfo1 + l] = lfos[l].advance (lp, t, len, seed);
    }
    {
        dsp::EnvParams ep { cur[(size_t) idx (P::envAttack)], cur[(size_t) idx (P::envRelease)],
                            cur[(size_t) idx (P::envGain)] };
        srcVal[(int) Src::env] = env.advance (ep, inPeak, len, sampleRateHz);
    }
    {
        const float rate = eff[(size_t) idx (P::driftRate)] > 0.0f ? eff[(size_t) idx (P::driftRate)] : cur[(size_t) idx (P::driftRate)];
        dsp::ChaosParams cp { rate, cur[(size_t) idx (P::driftSmooth)] };
        srcVal[(int) Src::drift] = drift.advance (cp, len, sampleRateHz, seed);
    }
    srcVal[(int) Src::current] = current.valueLeft();   // last block's sweep
    for (int k = 0; k < kNumMacros; ++k)
        srcVal[(int) Src::macro1 + k] = norm[(size_t) idx (P::macro1) + (size_t) k];

    // Matrix.
    for (const auto& s : slotCur)
    {
        if (s.dst < 0 || s.src == 0) continue;
        norm[(size_t) s.dst] += s.amount * srcVal[s.src];
    }

    // Real values.
    for (int i = 0; i < kNumParams; ++i)
    {
        const auto& d = def (i);
        if (d.kind == Kind::flt)
        {
            norm[(size_t) i] = dsp::clamp01 (norm[(size_t) i]);
            eff[(size_t) i] = ranges[(size_t) i].convertFrom0to1 (norm[(size_t) i]);
        }
        else
        {
            eff[(size_t) i] = cur[(size_t) i];
            norm[(size_t) i] = ranges[(size_t) i].convertTo0to1 (eff[(size_t) i]);
        }
    }

    // Whirl: a smooth spin-up over Whirl Time, a coast-down over 1.5x that. Besides
    // speeding up the Current, it pushes the feedback and the depth a little.
    const bool whirlOn = cur[(size_t) idx (P::whirl)] > 0.5f;
    const float wTime = std::max (0.05f, cur[(size_t) idx (P::whirlTime)]);
    const float step = (float) len / (float) sampleRateHz;
    whirlRamp = whirlOn ? std::min (1.0f, whirlRamp + step / wTime) : std::max (0.0f, whirlRamp - step / (1.5f * wTime));
    const float wr = whirlRamp * whirlRamp * (3.0f - 2.0f * whirlRamp);   // smoothstep
    const float wAmt = wr * cur[(size_t) idx (P::whirlDepth)];
    if (wAmt > 0.0f)
    {
        auto& fb = eff[(size_t) idx (P::feedback)];
        fb = (fb < 0.0f ? -1.0f : 1.0f) * std::min (0.95f, std::abs (fb) + 0.3f * wAmt);
        auto& dp = eff[(size_t) idx (P::depth)];
        dp = std::min (6.0f, dp + 0.6f * wAmt);
        for (auto p : { P::feedback, P::depth })
            norm[(size_t) idx (p)] = ranges[(size_t) idx (p)].convertTo0to1 (eff[(size_t) idx (p)]);
    }
    uiWhirl.store (wr, std::memory_order_relaxed);

    for (int i = 0; i < kNumParams; ++i) uiNorm[(size_t) i].store (norm[(size_t) i], std::memory_order_relaxed);
    for (int l = 0; l < 2; ++l) uiLfo[l].store (srcVal[(int) Src::lfo1 + l], std::memory_order_relaxed);
    uiEnv.store (srcVal[(int) Src::env], std::memory_order_relaxed);
    uiDrift.store (srcVal[(int) Src::drift], std::memory_order_relaxed);

    // The Current.
    auto cp = currentParams();
    cp.whirl = wr;
    current.advance (cp, t, len);

    pushEngineParams (t, len);
}

dsp::CurrentParams GyreProcessor::currentParams() const noexcept
{
    auto v = [this] (P p) { return eff[(size_t) idx (p)]; };
    auto i = [this] (P p) { return (int) std::lround (eff[(size_t) idx (p)]); };
    auto b = [this] (P p) { return eff[(size_t) idx (p)] > 0.5f; };

    dsp::CurrentParams cp;
    cp.shape = (dsp::CurrentShape) i (P::curShape);
    cp.motion = (dsp::Motion) i (P::motion);
    cp.rateHz = v (P::curRate);
    cp.sync = b (P::curSync);
    cp.division = i (P::curDiv);
    cp.stepCount = i (P::stepCount);
    cp.stepGlide = v (P::stepGlide);
    for (int s = 0; s < kNumSteps; ++s) cp.steps[(size_t) s] = v (stepParam (s));
    cp.counter = i (P::stereoMode) == 1;
    cp.stereoPhase = v (P::stereoPhase) / 360.0f;
    cp.anchor = b (P::anchor);
    cp.whirlDepth = v (P::whirlDepth);
    cp.seed = (std::uint32_t) i (P::seed);
    return cp;
}

void GyreProcessor::pushEngineParams (const dsp::Transport&, int len)
{
    auto v = [this] (P p) { return eff[(size_t) idx (p)]; };
    auto i = [this] (P p) { return (int) std::lround (eff[(size_t) idx (p)]); };

    dsp::EngineParams ep;
    ep.character = (dsp::Character) jlimit (0, 3, i (P::character));
    ep.stages = dsp::stagesFromChoice (i (P::stages));
    ep.blend = (dsp::Blend) jlimit (0, 2, i (P::blend));
    ep.spread = v (P::spread);
    ep.feedback = v (P::feedback);
    ep.drive = v (P::drive);
    ep.tone = v (P::tone);
    ep.keelHz = v (P::keel);
    ep.seed = (std::uint32_t) i (P::seed);

    const float base = std::log2 (std::max (20.0f, v (P::freq)));
    const float depth = v (P::depth);
    const float envOct = v (P::envAmount) * 4.0f * srcVal[(int) Src::env];
    const auto motion = (dsp::Motion) i (P::motion);
    const auto tr = dsp::traits (ep.character);

    for (int c = 0; c < 2; ++c)
    {
        auto& cores = ep.cores[(size_t) c];
        if (motion == dsp::Motion::swing)
        {
            float val = c == 0 ? current.valueLeft() : current.valueRight();
            if (ep.character == dsp::Character::vibe)
            {
                // The Uni-Vibe's lamp and photocell: brightens fast, fades slowly, and
                // the cell's response bunches the sweep towards the top.
                const float ms = val > vibeLag[c] ? tr.lagUpMs : tr.lagDownMs;
                const float a = 1.0f - std::exp (-(float) len / (0.001f * ms * (float) sampleRateHz));
                vibeLag[c] += a * (val - vibeLag[c]);
                val = 2.0f * std::pow (dsp::clamp01 (0.5f * (vibeLag[c] + 1.0f)), 0.65f) - 1.0f;
            }
            else
                vibeLag[c] = val;
            cores[0] = { base + 0.5f * depth * val + envOct, 1.0f };
            cores[1] = { cores[0].log2Hz, 0.0f };
            cores[2] = { cores[0].log2Hz, 0.0f };
        }
        else
        {
            // The Vortex: three cores a third of a cycle apart, each sweeping through
            // Depth octaves under a Hann window (the windows sum to 1.5).
            const double pos = c == 0 ? current.positionLeft() : current.positionRight();
            for (int k = 0; k < dsp::kCores; ++k)
            {
                double q = pos + (double) k / dsp::kCores;
                q -= std::floor (q);
                const float h = std::sin (dsp::kPi * (float) q);
                cores[(size_t) k] = { base + depth * ((float) q - 0.5f) + envOct, h * h / 1.5f };
            }
        }
        for (auto& ct : cores) ct.log2Hz = jlimit (4.3f, 14.2f, ct.log2Hz);
    }
    engine.setParams (ep);

    dsp::OutputParams op;
    op.width = v (P::width); op.bassMonoHz = v (P::bassMono); op.mix = v (P::mix);
    op.delta = eff[(size_t) idx (P::delta)] > 0.5f; op.outGain = Decibels::decibelsToGain (v (P::outGain));
    op.limiter = eff[(size_t) idx (P::limiter)] > 0.5f;
    output.setParams (op);
}

// ---------------------------------------------------------------------------
void GyreProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const int numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels();
    const int n = buffer.getNumSamples();
    for (int ch = numIn; ch < numOut; ++ch) buffer.clear (ch, 0, n);
    if (n == 0 || numOut == 0) return;
    // Kill, host resets and Clear on Stop. From silence a clear is instant (nothing to
    // click); under sound it rides the sound-change fade: dry, clear, back in.
    {
        const bool silent = lastOutPeak <= kSilence;
        const bool clearOnStop = raw[(size_t) idx (P::clearStop)]->load (std::memory_order_relaxed) > 0.5f;
        auto clear = [&] { if (silent) { engine.reset(); output.reset(); } else clearPending = true; };
        if (killRequested.exchange (false)) clear();
        if (hostResetPending.exchange (false, std::memory_order_acq_rel) && (silent || clearOnStop)) clear();
    }

    // Tempo and position. When the host is stopped (or sends nothing, as in
    // the standalone app) a free-running clock keeps synced effects moving.
    double bpm = cur[(size_t) idx (P::tempo)];
    bool playing = false;
    double hostPpq = 0.0;
    bool hasPpq = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bp = pos->getBpm()) bpm = *bp;
            playing = pos->getIsPlaying();
            if (auto p = pos->getPpqPosition()) { hostPpq = *p; hasPpq = true; }
        }
    bpm = jlimit (20.0, 999.0, bpm);
    uiBpm.store ((float) bpm, std::memory_order_relaxed);

    dsp::Transport t;
    t.bpm = bpm;
    t.sampleRate = sampleRateHz;
    t.playing = playing && hasPpq;
    t.ppq = t.playing ? hostPpq : freePpq;

    // Clear on Stop also covers hosts that stop without calling reset().
    if (wasPlaying && ! t.playing && lastOutPeak > kSilence
        && raw[(size_t) idx (P::clearStop)]->load (std::memory_order_relaxed) > 0.5f)
        clearPending = true;
    wasPlaying = t.playing;

    // Playhead jumps: a loop wrapping round, a locate, or play starting somewhere other
    // than where the clock was heading (the free clock keeps running while stopped).
    // More than ~1.3 ms away is a real jump. Over sound, synced clocks ease onto the
    // new position instead of snapping (heard as a click on every loop in Serato).
    // From silence they land exactly on the grid, so playback still matches a bounce.
    if (t.playing && std::abs (t.ppq - freePpq) > 64.0 * t.beatsPerSample() && lastOutPeak > 1.0e-4f)
    {
        for (auto& l : lfos) l.armGlide();
        current.armGlide();
    }

    // Mono runs as dual-mono through the second scratch channel.
    if (dry.getNumSamples() < n) dry.setSize (2, n, false, false, true);   // host exceeded its block size
    float* L = buffer.getWritePointer (0);
    float* R = numOut >= 2 ? buffer.getWritePointer (1) : nullptr;

    float inPeakBlock = 0.0f, outPeak = 0.0f, grMin = 1.0f;

    for (int start = 0; start < n; start += kControlBlock)
    {
        const int len = std::min (kControlBlock, n - start);
        float monoR[kControlBlock];
        float* l = L + start;
        float* r = R != nullptr ? R + start : monoR;
        if (R == nullptr) std::copy (l, l + len, monoR);

        updateSound();
        inGainS.setTarget (Decibels::decibelsToGain (cur[(size_t) idx (P::inGain)]));

        // Sound-change crossfade for this control block (all zeros when none is running).
        float fade[kControlBlock], inL[kControlBlock], inR[kControlBlock];
        bool fading = false;
        for (int k = 0; k < len; ++k)
        {
            fade[k] = advanceTransition();
            fading = fading || fade[k] > 0.0f;
        }

        // Input gain, then keep the dry reference for Mix / Delta. During a sound change
        // the effect's input fades with the output, so the swap happens on silence.
        float pk = 0.0f;
        float* dl = dry.getWritePointer (0, start);
        float* dr = dry.getWritePointer (1, start);
        for (int k = 0; k < len; ++k)
        {
            inL[k] = l[k]; inR[k] = r[k];
            const float g = inGainS.next();
            l[k] *= g; r[k] *= g;
            dl[k] = l[k]; dr[k] = r[k];
            pk = std::max ({ pk, std::abs (l[k]), std::abs (r[k]) });
            if (fading) { const float feed = 1.0f - fade[k]; l[k] *= feed; r[k] *= feed; }
        }
        inPeakBlock = std::max (inPeakBlock, pk);

        runControl (len, pk, t);
        engine.process (l, r, len);
        output.process (dl, dr, l, r, len);
        if (fading)
            for (int k = 0; k < len; ++k)
            {
                l[k] += (inL[k] - l[k]) * fade[k];
                r[k] += (inR[k] - r[k]) * fade[k];
            }
        grMin = std::min (grMin, output.gainReduction());
        t.ppq += t.beatsPerSample() * len;

        for (int k = 0; k < len; ++k) outPeak = std::max ({ outPeak, std::abs (l[k]), std::abs (r[k]) });
        if (R == nullptr)
            for (int k = 0; k < len; ++k) l[k] = 0.5f * (l[k] + r[k]);
    }
    freePpq = t.ppq;
    lastOutPeak = outPeak;

    // UI.
    uiInPeak.store (inPeakBlock, std::memory_order_relaxed);
    uiOutPeak.store (outPeak, std::memory_order_relaxed);
    uiGainReduction.store (grMin, std::memory_order_relaxed);
    uiAnchor.store (eff[(size_t) idx (P::anchor)], std::memory_order_relaxed);
    uiCurrent.store (current.valueLeft(), std::memory_order_relaxed);
    const double pl = current.positionLeft();
    uiPhase.store ((float) (pl - std::floor (pl)), std::memory_order_relaxed);
    uiSpeed.store (current.speed(), std::memory_order_relaxed);
    for (int k = 0; k < dsp::kCores; ++k)
    {
        uiCoreLog[k].store (engine.coreLog2Hz (0, k), std::memory_order_relaxed);
        uiCoreW[k].store (engine.coreWeight (0, k), std::memory_order_relaxed);
    }
    uiFeedback.store (engine.feedback(), std::memory_order_relaxed);
    for (int s = 0; s < dsp::kMaxStages; ++s) uiOffsets[(size_t) s].store (engine.offsets()[(size_t) s], std::memory_order_relaxed);
    uiStages.store (engine.stages(), std::memory_order_relaxed);
    uiBlend.store ((int) engine.blend(), std::memory_order_relaxed);
    uiMotion.store ((int) std::lround (eff[(size_t) idx (P::motion)]), std::memory_order_relaxed);
    {
        const bool steps = (int) std::lround (eff[(size_t) idx (P::curShape)]) == (int) dsp::CurrentShape::steps
                           && uiMotion.load (std::memory_order_relaxed) == 0;
        const int count = jlimit (1, kNumSteps, (int) std::lround (eff[(size_t) idx (P::stepCount)]));
        uiStep.store (steps ? jlimit (0, count - 1, (int) (uiPhase.load (std::memory_order_relaxed) * (float) count)) : -1,
                      std::memory_order_relaxed);
    }
}

} // namespace gyre

// Plugin entry point.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new gyre::GyreProcessor();
}
