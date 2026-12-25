#include "PluginProcessor.h"
#include "PluginEditor.h"

// Without a declared MIDI input the VST3 has no event bus and hosts never send it MIDI,
// so MIDI Learn and the pads would silently do nothing: fail the build instead.
#if defined (JucePlugin_WantsMidiInput) && ! JucePlugin_WantsMidiInput
 #error "Gyre needs NEEDS_MIDI_INPUT TRUE in src/CMakeLists.txt"
#endif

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
                          .withOutput ("Output", AudioChannelSet::stereo(), true)
                          // 1.1: optional and off by default, so hosts and projects that
                          // never use a sidechain see the same layout as 1.0.
                          .withInput  ("Key",    AudioChannelSet::stereo(), false)),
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
    startTimerHz (30);           // MIDI Learn
}

GyreProcessor::~GyreProcessor()
{
    stopTimer();
    apvts.state.removeListener (this);
}

bool GyreProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo())
        return false;
    if (layouts.getMainInputChannelSet() != out)
        return false;
    if (layouts.inputBuses.size() > 1)
    {
        const auto key = layouts.getChannelSet (true, 1);
        if (! key.isDisabled() && key != AudioChannelSet::mono() && key != AudioChannelSet::stereo())
            return false;
    }
    return true;
}

void GyreProcessor::publishCompare (const ValueTree& other, bool bActive)
{
    // Every continuous knob of the other slot, normalised (missing values: the default).
    for (int i = 0; i < kNumParams; ++i)
    {
        const auto child = other.isValid() ? other.getChildWithProperty ("id", def (i).id) : ValueTree();
        const float real = child.isValid() ? (float) child.getProperty ("value") : def (i).def;
        otherNorm[(size_t) i].store (ranges[(size_t) i].convertTo0to1 (jlimit (def (i).min, def (i).max, real)), std::memory_order_relaxed);
    }
    activeIsB.store (bActive);
    hasOther.store (other.isValid());
}

void GyreProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sampleRateHz = sampleRate;
    takeSound (true);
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
    tuner.prepare (sampleRate);
    strikeDetector.reset();
    strikeEnv.reset();
    keyEnv.reset();
    current.rest();
    padWasDown = cur[(size_t) idx (P::strikePad)] > 0.5f;
    lastStrikeMode = (int) cur[(size_t) idx (P::strikeMode)];
    throwGate = 0.0f;
    duckEnv = listenLevel = 0.0f;
    whirlRamp = 0.0f;
    vibeLag[0] = vibeLag[1] = 0.0f;
    lastOutPeak = 0.0f;
    hostResetPending = false;
    clearPending = clearFadeIn = wasPlaying = false;

    // Prime every engine with the current settings so nothing glides from zero.
    dsp::Transport t;
    t.sampleRate = sampleRate;
    t.bpm = cur[(size_t) idx (P::tempo)];
    runControl (kControlBlock, 0.0f, 0.0f, t);
    tuner.reset();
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
        if (isSetting (i)) continue;   // not part of a sound: presets, Spin and A/B keep it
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
    // 1.1 session state: the MIDI map, the pads' notes and the other A/B slot (for Morph).
    midiLearn.writeState (state);
    midiPads.writeState (state);
    presets.writeCompare (state);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void GyreProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (stateGuard.stateType()))
        {
            auto tree = ValueTree::fromXml (*xml);
            // Session state first, then out of the patch: it is not part of the sound.
            midiLearn.readState (tree);
            midiPads.readState (tree);
            const auto compare = tree.getChildWithName ("COMPARE").createCopy();
            for (const auto& tag : { lowkei::MidiLearn::kMidiMap, MidiPads::kNode, Identifier ("COMPARE") })
                tree.removeChild (tree.getChildWithName (tag), nullptr);
            {
                // One sound change: the patch and Morph's other slot swap together.
                lowkei::SoundChangeGate::Scope change (soundGate);
                applyPatchState (tree, false);
                if (MessageManager::getInstanceWithoutCreating() == nullptr || MessageManager::existsAndIsCurrentThread())
                    presets.readCompare (compare);
                else
                {
                    // The PresetManager lives on the message thread. Until it reads the saved
                    // slot, Morph must not lean towards the previous project's.
                    hasOther.store (false);
                    MessageManager::callAsync ([safe = WeakReference<GyreProcessor> (this), compare]
                    {
                        if (safe != nullptr) safe->presets.readCompare (compare);
                    });
                }
            }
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
void GyreProcessor::takeSound (bool snap) noexcept
{
    for (int i = 0; i < kNumParams; ++i) cur[(size_t) i] = raw[(size_t) i]->load (std::memory_order_relaxed);
    for (int i = 0; i < kMatrixSlots; ++i)
    {
        const auto& a = slotsA[(size_t) i];
        slotCur[(size_t) i] = { a.src.load (std::memory_order_relaxed), a.dst.load (std::memory_order_relaxed),
                                a.amount.load (std::memory_order_relaxed) };
    }

    // A/B Morph: at the active slot's end nothing changes (the loop is skipped, so the
    // sound is exactly the knobs'); otherwise every continuous knob moves towards the
    // other slot. Switches and lists stay with the slot you picked.
    const float morph = cur[(size_t) idx (P::abMorph)];
    const float towards = ! hasOther.load() ? 0.0f : activeIsB.load() ? 1.0f - morph : morph;
    if (towards > 0.0f)
        for (int i = 0; i < kNumParams; ++i)
        {
            if (def (i).kind != Kind::flt || isSetting (i) || i == idx (P::tempo)) continue;
            const float n = ranges[(size_t) i].convertTo0to1 (cur[(size_t) i]);
            const float o = otherNorm[(size_t) i].load (std::memory_order_relaxed);
            if (n != o) cur[(size_t) i] = ranges[(size_t) i].convertFrom0to1 (dsp::clamp01 (n + (o - n) * towards));
        }
    glideKnobs (snap);
}

void GyreProcessor::glideKnobs (bool snap) noexcept
{
    const float a = 1.0f - std::exp (-(float) kControlBlock / (0.0075f * (float) sampleRateHz));
    // 1.2: with the Twin playing, two phasers sweep at once and a jumped knob moves both, so
    // the knobs that move the sweep glide 4x slower (30 ms). With the Twin off: as in 1.1.
    const bool twinOn = (int) cur[(size_t) idx (P::twinMode)] != (int) dsp::TwinMode::off;
    const float slowA = 1.0f - std::exp (-(float) kControlBlock / (0.03f * (float) sampleRateHz));
    for (int i = 0; i < kNumParams; ++i)
    {
        if (def (i).kind != Kind::flt || i == idx (P::tempo) || i == idx (P::abMorph)) continue;
        const float ga = twinOn && movesSweep (i) ? slowA : a;
        auto& g = glides[(size_t) i];
        const float real = cur[(size_t) i];
        if (snap) { g = { real, 0.0f, 0.0f, false }; continue; }
        if (! g.moving && real == g.goal) continue;   // at rest: nothing to do (almost always)

        const auto& r = ranges[(size_t) i];
        const float target = r.convertTo0to1 (real);
        if (! g.moving) { g.y1 = g.y2 = r.convertTo0to1 (g.goal); g.moving = true; }
        g.goal = real;
        g.y1 += (target - g.y1) * ga;
        g.y2 += (g.y1 - g.y2) * ga;
        if (std::abs (g.y1 - target) < 1.0e-5f && std::abs (g.y2 - target) < 1.0e-5f) g.moving = false;   // landed
        else cur[(size_t) i] = r.convertFrom0to1 (dsp::clamp01 (g.y2));
    }
}

void GyreProcessor::updateSound() noexcept
{
    // A preset, Spin, A/B or project load started or finished since the last swap:
    // keep the old settings and fade first, rather than letting a block play half-old,
    // half-new settings or change the stage count in one sample.
    // Motion (Swing / Rise / Fall), Linked / Counter and Phase On (Stereo / Mid / Sides)
    // cannot glide either, so they ride the same fade (1.1; the first two used to tick).
    const auto change = soundGate.current();
    bool fieldChanged = false;
    for (auto p : { P::motion, P::stereoMode, P::phaseField })
        fieldChanged = fieldChanged || raw[(size_t) idx (p)]->load (std::memory_order_relaxed) != cur[(size_t) idx (p)];
    if (! holdingSound && (change != seenSoundChange || clearPending || fieldChanged))
    {
        holdingSound = true;
        transitionTarget = 1.0f;
    }
    if (! holdingSound) { takeSound (false); return; }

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
        takeSound (true);
        inGainS.snapTo (Decibels::decibelsToGain (cur[(size_t) idx (P::inGain)]));
        output.snapOnNextParams();
        engine.snapOnNextParams();
        tuner.reset();
        current.rest();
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
void GyreProcessor::runControl (int len, float inPeak, float keyPeak, const dsp::Transport& t)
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
        // 1.1: the Envelope and Strike can follow the Key (sidechain) input instead.
        const bool useKey = cur[(size_t) idx (P::keySource)] > 0.5f && uiKeyConnected.load (std::memory_order_relaxed);
        const float listen = useKey ? keyPeak : inPeak;
        listenLevel = listen;   // 1.2: Duck follows the same source
        srcVal[(int) Src::env] = env.advance (ep, listen, len, sampleRateHz);
        srcVal[(int) Src::key] = keyEnv.advance (ep, keyPeak, len, sampleRateHz);

        // Strike: a hit in the sound, the STRIKE pad (click, automation) or a MIDI note.
        const int mode = (int) cur[(size_t) idx (P::strikeMode)];
        const bool pad = cur[(size_t) idx (P::strikePad)] > 0.5f;
        bool hit = strikeDetector.advance (listen, cur[(size_t) idx (P::strikeSens)], len, sampleRateHz) && mode != (int) dsp::StrikeMode::off;
        hit = (pad && ! padWasDown) || hit;
        hit = midiPads.takeStrikes() > 0 || hit;
        padWasDown = pad;
        if (mode != lastStrikeMode && mode == (int) dsp::StrikeMode::off) current.releaseLock();
        lastStrikeMode = mode;
        if (hit)
        {
            strikeEnv.hit();
            if (mode != (int) dsp::StrikeMode::throwIt) current.strike();
            uiHits.fetch_add (1, std::memory_order_relaxed);
        }
        srcVal[(int) Src::strike] = strikeEnv.advance (cur[(size_t) idx (P::strikeFall)], len, sampleRateHz);
        const float gate = mode == (int) dsp::StrikeMode::throwIt ? 1.0f : 0.0f;
        if (throwGate != gate)
        {
            throwGate += (gate - throwGate) * (1.0f - std::exp (-(float) len / (0.015f * (float) sampleRateHz)));
            if (std::abs (throwGate - gate) < 1.0e-4f) throwGate = gate;
        }
        uiStrike.store (srcVal[(int) Src::strike], std::memory_order_relaxed);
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
    const bool whirlOn = cur[(size_t) idx (P::whirl)] > 0.5f || midiPads.active (MidiPads::whirl);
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
    cp.anchor = b (P::anchor) || midiPads.active (MidiPads::anchor);
    cp.once = i (P::strikeMode) == (int) dsp::StrikeMode::once;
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
    float envOct = v (P::envAmount) * 4.0f * srcVal[(int) Src::env];
    if (throwGate > 0.0f) envOct += throwGate * v (P::strikeAmount) * srcVal[(int) Src::strike];   // Strike's Throw
    const auto motion = (dsp::Motion) i (P::motion);
    const auto tr = dsp::traits (ep.character);

    {
        dsp::TuneParams tp;
        tp.on = eff[(size_t) idx (P::tuneOn)] > 0.5f;
        tp.key = i (P::tuneKey);
        tp.scale = i (P::tuneScale);
        tp.glide = v (P::tuneGlide);
        tp.character = ep.character; tp.stages = ep.stages; tp.spread = ep.spread; tp.seed = ep.seed;
        tp.feedback = ep.feedback; tp.blend = (int) ep.blend;
        tuner.setParams (tp, len);
    }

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
        for (int k = 0; k < dsp::kCores; ++k) cores[(size_t) k].log2Hz = jlimit (4.3f, 14.2f, cores[(size_t) k].log2Hz);
        if (tuner.active())
        {
            const int used = motion == dsp::Motion::swing ? 1 : dsp::kCores;
            for (int k = 0; k < used; ++k)
                cores[(size_t) k].log2Hz = jlimit (4.3f, 14.2f, tuner.process (c, k, cores[(size_t) k].log2Hz, cores[(size_t) k].weight, len));
            for (int k = used; k < dsp::kCores; ++k) cores[(size_t) k].log2Hz = cores[0].log2Hz;
        }

        // Twin (1.2): each twin core follows its main core, Offset octaves away, either the
        // same way or mirrored round the sweep's centre (so in Rise it falls). Whole-octave
        // offsets keep a Tuned Sweep in key.
        {
            const float centre = base + envOct;
            const bool mirror = i (P::twinDir) == 1;
            const float off = v (P::twinOffset);
            for (int k = 0; k < dsp::kCores; ++k)
            {
                const auto& m = cores[(size_t) k];
                const float log2Hz = (mirror ? 2.0f * centre - m.log2Hz : m.log2Hz) + off;
                cores[(size_t) (dsp::kCores + k)] = { jlimit (4.3f, 14.2f, log2Hz), m.weight };
            }
        }
    }

    // 1.2: Twin, Crown, Duck, Wander.
    ep.twinMode = (dsp::TwinMode) jlimit (0, 2, i (P::twinMode));
    ep.twinStages = dsp::stagesFromChoice (i (P::twinStages));
    ep.twinMix = v (P::twinMix);
    ep.crownHz = v (P::crown);
    ep.wander = v (P::wander);
    ep.wanderHz = v (P::wanderRate);
    {
        // Duck: a fast-attack follower on what Gyre listens to; 0 under the threshold, full
        // 12 dB above it, scaled by Duck. The engine smooths it per sample.
        const float amount = v (P::duck);
        const float a = 1.0f - std::exp (-(float) len / (0.004f * (float) sampleRateHz));
        const float r = 1.0f - std::exp (-(float) len / (std::max (0.02f, v (P::duckRelease)) * (float) sampleRateHz));
        duckEnv += (listenLevel > duckEnv ? a : r) * (listenLevel - duckEnv);
        float d = 0.0f;
        if (amount > 0.0f && duckEnv > 1.0e-6f)
            d = amount * dsp::clamp01 ((Decibels::gainToDecibels (duckEnv) - v (P::duckThresh)) / 12.0f);
        ep.duck = d;
        uiDuck.store (d, std::memory_order_relaxed);
    }
    engine.setParams (ep);

    dsp::OutputParams op;
    op.width = v (P::width); op.bassMonoHz = v (P::bassMono); op.mix = v (P::mix);
    op.delta = eff[(size_t) idx (P::delta)] > 0.5f; op.outGain = Decibels::decibelsToGain (v (P::outGain));
    op.limiter = eff[(size_t) idx (P::limiter)] > 0.5f;
    output.setParams (op);
}

// ---------------------------------------------------------------------------
void GyreProcessor::handleMidi (const MidiMessage& m) noexcept
{
    if (m.isController() && ! m.isAllNotesOff() && ! m.isAllSoundOff())
        midiLearn.handleCc (m.getControllerNumber(), m.getControllerValue());
    else
        midiPads.handle (m);
}

void GyreProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    midiPads.syncMode();
    auto nextMidi = midi.cbegin();
    // Everything up to (not including) `before` acts now, so a pad lands within 0.7 ms of its note.
    auto takeMidi = [&] (int before)
    {
        for (; nextMidi != midi.cend() && (*nextMidi).samplePosition < before; ++nextMidi) handleMidi ((*nextMidi).getMessage());
    };
    const int numIn = getMainBusNumInputChannels(), numOut = getMainBusNumOutputChannels();
    const int n = buffer.getNumSamples();
    for (int ch = numIn; ch < numOut; ++ch) buffer.clear (ch, 0, n);
    if (n == 0 || numOut == 0) { takeMidi (std::numeric_limits<int>::max()); midi.clear(); return; }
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
    if (t.playing && ! wasPlaying) current.releaseLock();   // playback starts on the grid, not on the last hit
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

    // The Key (sidechain) input, when the host has one connected.
    const float* key[2] = { nullptr, nullptr };
    if (getBusCount (true) > 1)
        if (auto* bus = getBus (true, 1); bus != nullptr && bus->isEnabled())
        {
            const auto kb = getBusBuffer (buffer, true, 1);
            for (int ch = 0; ch < std::min (2, kb.getNumChannels()); ++ch) key[ch] = kb.getReadPointer (ch);
        }
    uiKeyConnected.store (key[0] != nullptr, std::memory_order_relaxed);
    float keyPeakBlock = 0.0f;

    float inPeakBlock = 0.0f, outPeak = 0.0f, grMin = 1.0f;

    for (int start = 0; start < n; start += kControlBlock)
    {
        const int len = std::min (kControlBlock, n - start);
        float monoR[kControlBlock];
        float* l = L + start;
        float* r = R != nullptr ? R + start : monoR;
        if (R == nullptr) std::copy (l, l + len, monoR);

        takeMidi (start + len);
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

        float keyPk = 0.0f;
        for (const float* kd : key)
            if (kd != nullptr)
                for (int k = 0; k < len; ++k)
                {
                    const float a = std::abs (kd[start + k]);
                    if (a > keyPk && a < 1.0e6f) keyPk = a;   // (also skips NaN)
                }
        keyPeakBlock = std::max (keyPeakBlock, keyPk);

        runControl (len, pk, keyPk, t);

        // Phase On (1.1): Mid or Sides runs through the left core alone; the other half passes dry.
        const int field = (int) cur[(size_t) idx (P::phaseField)];
        if (field == 0)
            engine.process (l, r, len);
        else
        {
            float other[kControlBlock];
            for (int k = 0; k < len; ++k)
            {
                const float m = 0.5f * (l[k] + r[k]), s = 0.5f * (l[k] - r[k]);
                l[k] = r[k] = field == 1 ? m : s;
                other[k] = field == 1 ? s : m;
            }
            engine.process (l, r, len);
            for (int k = 0; k < len; ++k)
            {
                const float phased = l[k], o = other[k];
                l[k] = field == 1 ? phased + o : o + phased;
                r[k] = field == 1 ? phased - o : o - phased;
            }
        }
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
    takeMidi (std::numeric_limits<int>::max());
    midi.clear();   // Gyre passes no MIDI on
    freePpq = t.ppq;
    lastOutPeak = outPeak;

    // UI.
    uiInPeak.store (inPeakBlock, std::memory_order_relaxed);
    uiOutPeak.store (outPeak, std::memory_order_relaxed);
    uiGainReduction.store (grMin, std::memory_order_relaxed);
    uiAnchor.store (std::max (eff[(size_t) idx (P::anchor)], midiPads.active (MidiPads::anchor) ? 1.0f : 0.0f), std::memory_order_relaxed);
    uiTuneNote.store (tuner.midiNote(), std::memory_order_relaxed);
    uiKeyLevel.store (keyPeakBlock, std::memory_order_relaxed);
    uiCurrent.store (current.valueLeft(), std::memory_order_relaxed);
    const double pl = current.positionLeft();
    uiPhase.store ((float) (pl - std::floor (pl)), std::memory_order_relaxed);
    uiSpeed.store (current.speed(), std::memory_order_relaxed);
    for (int k = 0; k < dsp::kAllCores; ++k)
    {
        uiCoreLog[k].store (engine.coreLog2Hz (0, k), std::memory_order_relaxed);
        uiCoreW[k].store (engine.coreWeight (0, k), std::memory_order_relaxed);
    }
    uiFeedback.store (engine.feedback(), std::memory_order_relaxed);
    for (int s = 0; s < dsp::kMaxStages; ++s)
    {
        uiOffsets[(size_t) s].store (engine.offsets()[(size_t) s], std::memory_order_relaxed);
        uiTwinOffsets[(size_t) s].store (engine.twinOffsets()[(size_t) s], std::memory_order_relaxed);
    }
    uiTwinStages.store (engine.twinStages(), std::memory_order_relaxed);
    uiTwinMode.store ((int) engine.twinMode(), std::memory_order_relaxed);
    uiTwinMix.store (engine.twinMix(), std::memory_order_relaxed);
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
