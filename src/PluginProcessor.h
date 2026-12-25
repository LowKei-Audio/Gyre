#pragma once
// Gyre's audio processor: reads parameters, runs the modulation system,
// Whirl, Anchor and the macros every 32-sample control block, turns the
// Current (the sweep) into centre frequencies and weights for the phaser
// cores, then drives the engine and the output stage. 1.1 adds Tuned Sweep
// (Tuner.h), Strike (Strike.h), the Key (sidechain) input, Mid/Side, A/B Morph,
// MIDI Learn and the MIDI pads.
//
// Threading: patch data that is not a plain parameter (the mod matrix) lives
// in the APVTS ValueTree (saved with the project, undoable) and is edited on
// the message thread only. Every change is copied into lock-free atomics,
// which are all the audio thread ever reads.

#include "Parameters.h"
#include "dsp/Current.h"
#include "dsp/GyreEngine.h"
#include "dsp/ModSources.h"
#include "dsp/OutputStage.h"
#include "dsp/Strike.h"
#include "dsp/Tuner.h"
#include "presets/PresetManager.h"
#include "state/MidiLearn.h"
#include "state/MidiPads.h"
#include "state/SoundChangeGate.h"
#include "state/StateGuard.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace gyre
{

struct MatrixSlot
{
    Src src = Src::none;
    int dst = -1;          // parameter index, -1 = empty
    float amount = 0.0f;   // -1..1 of the destination's full range
    bool isActive() const noexcept { return src != Src::none && dst >= 0 && amount != 0.0f; }
};

class GyreProcessor : public juce::AudioProcessor, private juce::ValueTree::Listener, private juce::Timer
{
public:
    static constexpr int kControlBlock = 32;

    GyreProcessor();
    ~GyreProcessor() override;

    // Lifecycle -------------------------------------------------------------------------
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    // Editor / info ---------------------------------------------------------------------
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }   // 1.1: MIDI Learn and the pads
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }    // feedback ring-out

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Patch data (message thread) -------------------------------------------------------
    juce::UndoManager undo;
    juce::AudioProcessorValueTreeState apvts;
    mutable lowkei::StateGuard stateGuard { apvts };   // host save/load off the message thread

    MatrixSlot getSlot (int i) const;
    void setSlot (int i, const MatrixSlot& s);
    void clearMatrix();
    int addRoute (Src src, int dst, float amount);   // -1 if the matrix is full
    void removeRoutesTo (int dst);
    juce::Array<int> routesTo (int dst) const;

    juce::ValueTree getPatchState() const;
    void applyPatchState (const juce::ValueTree& tree, bool notifyHost);

    void setParamReal (int i, float real);

    // Sound changes (preset, Spin, A/B, project load): wrap every bulk change in
    // `lowkei::SoundChangeGate::Scope s (proc.soundGate);` so it swaps click-free.
    lowkei::SoundChangeGate soundGate;

    PresetManager presets { *this };

    // 1.1: MIDI Learn and the pads' notes. Session state, saved with the project;
    // presets never carry it.
    lowkei::MidiLearn midiLearn { *this };
    MidiPads midiPads;
    /** The AudioProcessor parameter index (what MIDI Learn stores) of table entry `i`. */
    int hostIndex (int i) const { auto* p = apvts.getParameter (def (i).id); return p != nullptr ? p->getParameterIndex() : -1; }

    // 1.1: A/B Morph. The PresetManager publishes the slot that is not active; the audio
    // thread glides every continuous knob between A and B by the Morph parameter.
    void publishCompare (const juce::ValueTree& other, bool bActive);
    bool morphHasOther() const noexcept { return hasOther.load(); }

    // Panic: clears every tail, buffer and the echo return on the next block.
    void requestKill() noexcept { killRequested.store (true); }

    // Live values for the UI (written by the audio thread, read at 30 fps) ---------------
    std::array<std::atomic<float>, kNumParams> uiNorm {};   // after modulation and Whirl, 0..1
    std::atomic<float> uiLfo[2] {}, uiEnv { 0.0f }, uiDrift { 0.0f }, uiCurrent { 0.0f };
    std::atomic<float> uiWhirl { 0.0f }, uiAnchor { 0.0f }, uiPhase { 0.0f }, uiSpeed { 0.0f };
    std::atomic<float> uiInPeak { 0.0f }, uiOutPeak { 0.0f }, uiGainReduction { 1.0f }, uiBpm { 120.0f };
    std::atomic<float> uiCoreLog[dsp::kAllCores] {}, uiCoreW[dsp::kAllCores] {}, uiFeedback { 0.0f };   // main 0..2, Twin 3..5
    std::array<std::atomic<float>, dsp::kMaxStages> uiOffsets {}, uiTwinOffsets {};
    std::atomic<int> uiTwinStages { 4 }, uiTwinMode { 0 };   // 1.2: the mode the twin plays in
    std::atomic<float> uiTwinMix { 0.0f };
    std::atomic<int> uiStages { 6 }, uiBlend { 0 }, uiMotion { 0 }, uiStep { -1 };
    // 1.1
    std::atomic<int> uiTuneNote { -1 };                            // MIDI note Tuned Sweep leans on, -1 = off
    std::atomic<float> uiStrike { 0.0f }, uiKeyLevel { 0.0f };     // hit envelope, sidechain level
    std::atomic<float> uiDuck { 0.0f };                            // 1.2: how far Duck pulls back (0..1)
    std::atomic<std::uint32_t> uiHits { 0 };                       // strikes so far
    std::atomic<bool> uiKeyConnected { false };

    // State property names.
    static constexpr const char* kPresetNameProp = "presetName";
    static constexpr const char* kMatrixType = "MATRIX";

    // For tests / tools: the effective value of a parameter after modulation and Whirl.
    float effectiveValue (P p) const noexcept { return eff[(size_t) idx (p)]; }
    const dsp::GyreEngine& getEngine() const noexcept { return engine; }
    // For tests / tools: 0 = the sound is fully in, 1 = fully faded to dry for a sound change.
    float getSoundTransition() const noexcept { return transition; }

private:
    void valueTreePropertyChanged (juce::ValueTree& t, const juce::Identifier&) override
    {
        if (t.hasType ("SLOT")) refreshFromState();
    }
    void valueTreeChildAdded (juce::ValueTree&, juce::ValueTree&) override { refreshFromState(); }
    void valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree&, int) override { refreshFromState(); }
    void valueTreeRedirected (juce::ValueTree&) override { refreshFromState(); }

    void ensureStateStructure();
    void refreshFromState() { refreshFrom (apvts.state); }
    void refreshFrom (const juce::ValueTree& st);   // the live tree, or a state being loaded
    juce::ValueTree matrixTree() const;
    void timerCallback() override { midiLearn.applyPending(); }   // learned CCs reach the parameters here

    void runControl (int len, float inPeak, float keyPeak, const dsp::Transport& t);
    void handleMidi (const juce::MidiMessage& m) noexcept;
    void takeSound (bool snap) noexcept;   // read every parameter and matrix slot (audio thread)
    void glideKnobs (bool snap) noexcept;
    void updateSound() noexcept;        // sound-change gate: hold, fade, swap (see SoundChangeGate.h)
    float advanceTransition() noexcept; // one sample of the sound-change crossfade
    void pushEngineParams (const dsp::Transport& t, int len);
    dsp::CurrentParams currentParams() const noexcept;

    struct SlotAtomic
    {
        std::atomic<int> src { 0 }, dst { -1 };
        std::atomic<float> amount { 0.0f };
    };
    std::array<SlotAtomic, kMatrixSlots> slotsA;
    std::atomic<bool> killRequested { false };

    // 1.0.1: host resets and Kill never cut sounding tails with a click.
    std::atomic<bool> hostResetPending { false };   // set by reset() on any thread
    bool clearPending = false;                      // fade to dry, clear, fade back in
    bool clearFadeIn = false;                       // the fade back in after a clear (60 ms)
    bool wasPlaying = false;
    static constexpr float kSilence = 3.0e-5f;      // below this nothing audible can click (-90 dBFS)

    // Parameter access (looked up once).
    std::array<std::atomic<float>*, kNumParams> raw {};
    std::array<juce::NormalisableRange<float>, kNumParams> ranges;

    // Audio-thread working state.
    std::array<float, kNumParams> cur {};      // parameter values in use (held during a sound change)
    struct SlotValue { int src = 0, dst = -1; float amount = 0.0f; };
    std::array<SlotValue, kMatrixSlots> slotCur {};
    std::array<float, kNumParams> eff {};      // effective real values for this block
    std::array<float, kNumParams> norm {};     // effective normalised values
    dsp::GyreEngine engine;
    dsp::Current current;
    dsp::OutputStage output;
    dsp::ModLfo lfos[2];
    dsp::EnvFollower env;
    dsp::Chaos drift;
    float srcVal[kNumSources] {};
    float whirlRamp = 0.0f;
    float vibeLag[2] {};          // Vibe character: photocell lag on the swing value
    double freePpq = 0.0;
    float lastOutPeak = 0.0f;       // last block's output peak: is there sound to protect?
    double sampleRateHz = 48000.0;
    juce::AudioBuffer<float> dry;
    dsp::Smoother inGainS;

    // A/B Morph: the slot that is not active, normalised.
    std::array<std::atomic<float>, kNumParams> otherNorm {};
    std::atomic<bool> hasOther { false }, activeIsB { false };

    // Knob glide (1.1): a continuous knob that jumps (automation, a click on a value) eases
    // there over ~30 ms, critically damped, in its own 0..1 travel. Landed, `cur` is exactly
    // the knob's value again, so a settled sound is the same as in 1.0.
    struct Glide { float goal = 0.0f, y1 = 0.0f, y2 = 0.0f; bool moving = false; };
    std::array<Glide, kNumParams> glides {};

    // Tuned Sweep, Strike and the Key input.
    dsp::Tuner tuner;
    dsp::StrikeDetector strikeDetector;
    dsp::StrikeEnv strikeEnv;
    dsp::EnvFollower keyEnv;
    bool padWasDown = false;
    int lastStrikeMode = 0;
    float throwGate = 0.0f;       // eases Throw in and out when the mode changes
    // 1.2: knobs that move the sweep (they glide slower while the Twin plays).
    static bool movesSweep (int i) noexcept
    {
        return i == idx (P::freq) || i == idx (P::depth) || i == idx (P::envAmount) || i == idx (P::stereoPhase)
            || i == idx (P::twinOffset) || i == idx (P::strikeAmount);
    }
    float listenLevel = 0.0f;     // 1.2: this block's level of what Duck listens to (Input or Key)
    float duckEnv = 0.0f;         // 1.2: Duck's level follower (fast attack, Duck Release)

    // Sound changes: every one opens a gate scope (soundGate, above) in applyPatchState,
    // and so does switching Motion, Stereo or Phase On. The audio thread keeps the old sound and fades both the
    // output (to the dry input) and the effect's input (to silence) over 10 ms, holds
    // 10 ms, takes every new value at once, then fades back in over 30 ms.
    std::uint32_t seenSoundChange = 0;
    bool holdingSound = false;
    float transition = 0.0f, transitionTarget = 0.0f;
    float transitionOut = 0.0f, transitionIn = 0.0f;
    int swapHold = 0, swapHoldSamples = 480;
    static constexpr float kSwapHoldMs = 10.0f;

    JUCE_DECLARE_WEAK_REFERENCEABLE (GyreProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GyreProcessor)
};

} // namespace gyre
