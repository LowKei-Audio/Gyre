#include "Parameters.h"
#include "dsp/Current.h"
#include "dsp/Phaser.h"
#include "dsp/Tuner.h"
#include "presets/FactoryPresets.h"

#include <unordered_map>

namespace gyre
{

namespace Choices
{
    const juce::StringArray characters    { "Clean", "Classic", "Vibe", "Deep" };
    const juce::StringArray stages = []
    {
        juce::StringArray s;
        for (int n : dsp::kStageCounts) s.add (juce::String (n));
        return s;
    }();
    const juce::StringArray blends        { "Phase", "Inverse", "Vibrato" };
    const juce::StringArray motions       { "Swing", "Rise", "Fall" };
    const juce::StringArray currentShapes { "Sine", "Triangle", "Ramp Up", "Ramp Down", "Square", "S&H", "Smooth Rnd", "Steps" };
    const juce::StringArray stereoModes   { "Linked", "Counter" };
    const juce::StringArray divisions = []
    {
        juce::StringArray s;
        for (const auto& d : dsp::kDivisions) s.add (d.name);
        return s;
    }();
    const juce::StringArray lfoShapes     { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "S&H", "Smooth Rnd" };
    const juce::StringArray keys          { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const juce::StringArray scales = []
    {
        juce::StringArray s;
        for (const auto& k : dsp::kScales) s.add (k.name);
        return s;
    }();
    const juce::StringArray strikeModes   { "Off", "Restart", "Once", "Throw" };
    const juce::StringArray keySources    { "Input", "Key" };
    const juce::StringArray phaseFields   { "Stereo", "Mid", "Sides" };
    const juce::StringArray twinModes     { "Off", "Parallel", "Series" };
    const juce::StringArray twinDirs      { "Same", "Mirror" };
}

namespace
{
using U = Unit;

ParamDef F (P p, const char* id, const char* name, const char* label, float lo, float hi, float d, float centre,
            Unit u, bool mod, const char* help)
{
    return { p, id, name, label, Kind::flt, lo, hi, d, centre, u, mod, nullptr, help };
}
ParamDef B (P p, const char* id, const char* name, const char* label, bool d, const char* help)
{
    return { p, id, name, label, Kind::boolean, 0, 1, d ? 1.0f : 0.0f, 0, U::plain, false, nullptr, help };
}
ParamDef C (P p, const char* id, const char* name, const char* label, const juce::StringArray& c, int d, const char* help)
{
    return { p, id, name, label, Kind::choice, 0, (float) (c.size() - 1), (float) d, 0, U::plain, false, &c, help };
}
ParamDef I (P p, const char* id, const char* name, const char* label, int lo, int hi, int d, const char* help)
{
    return { p, id, name, label, Kind::integer, (float) lo, (float) hi, (float) d, 0, U::plain, false, nullptr, help };
}

// Default step pattern: a rising, syncopated figure.
constexpr float kStepDefaults[kNumSteps] = { 0.10f, 0.55f, 0.30f, 0.85f, 0.20f, 0.70f, 0.45f, 1.00f,
                                             0.15f, 0.60f, 0.35f, 0.90f, 0.25f, 0.75f, 0.50f, 0.95f };
const char* const kStepIds[kNumSteps] = { "step1", "step2", "step3", "step4", "step5", "step6", "step7", "step8",
                                          "step9", "step10", "step11", "step12", "step13", "step14", "step15", "step16" };
const char* const kStepNames[kNumSteps] = { "Step 1", "Step 2", "Step 3", "Step 4", "Step 5", "Step 6", "Step 7", "Step 8",
                                            "Step 9", "Step 10", "Step 11", "Step 12", "Step 13", "Step 14", "Step 15", "Step 16" };
const char* const kStepLabels[kNumSteps] = { "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16" };

const std::vector<ParamDef>& table()
{
    using namespace Choices;
    static const std::vector<ParamDef> t = []
    {
        std::vector<ParamDef> v = {
        // Global ---------------------------------------------------------------------------------------
        F (P::inGain,  "in_gain",  "Input",  "Input",  -24, 24, 0, 0, U::db, false, "Level going into Gyre"),
        F (P::outGain, "out_gain", "Output", "Output", -24, 24, 0, 0, U::db, false, "Final output level"),
        F (P::mix,     "mix",      "Mix",    "Mix",    0, 1, 1, 0, U::pct, true, "Blend of the original sound and the phased sound"),
        B (P::delta,   "delta",    "Delta Listen", "Delta", false, "Hear only what Gyre adds (the difference)"),
        B (P::limiter, "limiter",  "Safety Limiter", "Limiter", true, "Catches peaks at -0.3 dBFS so a resonant sweep can never blow up"),
        B (P::anchor,  "anchor",   "Anchor", "Anchor", false, "Drops anchor: the sweep stops where it is (a fixed, tuned phaser) until released"),
        B (P::whirl,   "whirl",    "Whirl", "Whirl", false, "Spins the current up like a speaker horn speeding up, then lets it coast back down"),
        F (P::whirlTime,  "whirl_time",  "Whirl Time", "Spin-Up", 0.05f, 6.0f, 1.2f, 1.0f, U::sec, false, "How long Whirl takes to spin up (it coasts down in 1.5x the time)"),
        F (P::whirlDepth, "whirl_depth", "Whirl Depth", "Depth", 0, 1, 0.75f, 0, U::pct, false, "How fast Whirl spins (100% = 16x the rate) and how hard it pushes the feedback"),
        F (P::macro1, "macro1", "Macro 1 Swirl", "Swirl", 0, 1, 0, 0, U::pct, false, "How deep and resonant the phasing is"),
        F (P::macro2, "macro2", "Macro 2 Motion", "Motion", 0, 1, 0, 0, U::pct, false, "How much the current moves: faster when free, deeper and wider when synced"),
        F (P::macro3, "macro3", "Macro 3 Color", "Color", 0, 1, 0, 0, U::pct, false, "Drive, stage spread and tone"),
        F (P::macro4, "macro4", "Macro 4 Width", "Width", 0, 1, 0, 0, U::pct, false, "Stereo spread of the sweep and the image"),
        F (P::tempo,   "tempo", "Free Tempo", "Tempo", 40, 240, 120, 0, U::bpm, false, "Tempo used when the host does not send one (standalone)"),
        I (P::seed,    "seed", "Random Seed", "Seed", 1, 9999, 1, "Same seed = same component tolerances and random patterns every time"),
        F (P::width,   "width", "Width", "Width", 0, 2, 1, 1, U::pct, true, "Stereo width of the processed sound (100% = unchanged)"),
        F (P::bassMono, "bass_mono", "Bass Mono", "Bass Mono", 20, 500, 20, 120, U::hz, false, "Keeps everything below this frequency mono (20 Hz = off)"),

        // Core -----------------------------------------------------------------------------------------
        C (P::character, "character", "Character", "Character", characters, 1,
           "Clean: ideal stages. Classic: analogue mismatch and a warm loop. Vibe: uneven stages and a lagging photocell. Deep: two notch families"),
        C (P::stages,  "stages",   "Stages", "Stages", stages, 2, "Allpass stages: 2 = one gentle notch, 24 = twelve deep notches"),
        C (P::blend,   "blend",    "Blend", "Blend", blends, 0, "Phase: classic notches. Inverse: peaks where the notches were. Vibrato: phase only (pitch wobble)"),
        F (P::freq,    "freq",     "Freq", "Freq", 40, 12000, 700, 700, U::hz, true, "Centre of the sweep: where the notches sit"),
        F (P::depth,   "depth",    "Depth", "Depth", 0, 6, 3, 0, U::oct, true, "How far the notches sweep, in octaves (0 = they stand still)"),
        F (P::spread,  "spread",   "Spread", "Spread", 0, 1, 0.15f, 0, U::pct, true, "How far apart the stages sit: 0 = deep, sharp notches; more = softer, wider"),
        F (P::feedback, "feedback", "Feedback", "Feedback", -0.95f, 0.95f, 0.35f, 0, U::pctBipolar, true,
           "Resonance: + vocal, whooshing peaks; - hollow, metallic"),
        F (P::drive,   "drive",    "Drive", "Drive", 0, 1, 0, 0, U::pct, true, "Warm saturation into the stages (auto-levelled)"),
        F (P::tone,    "tone",     "Tone", "Tone", -1, 1, 0, 0, U::pctBipolar, true, "Dark to bright, on the phased part only"),
        F (P::keel,    "keel",     "Keel", "Keel", 20, 500, 20, 120, U::hz, false, "Everything below this stays dry: the bass never phases (20 Hz = off)"),

        // Motion ---------------------------------------------------------------------------------------
        C (P::motion,  "motion",   "Motion", "Motion", motions, 0, "Swing: sweeps up and down. Rise / Fall: the Vortex, an endless sweep up or down"),
        C (P::curShape, "cur_shape", "Current Shape", "Shape", currentShapes, 0, "Shape of the sweep in Swing (Steps plays the step pattern)"),
        F (P::curRate, "cur_rate", "Current Rate", "Rate", 0.01f, 20, 0.35f, 1.0f, U::hz, true, "Speed of the current (one full sweep or turn per cycle)"),
        B (P::curSync, "cur_sync", "Current Sync", "Sync", false, "Lock the current to the host tempo"),
        C (P::curDiv,  "cur_div",  "Current Division", "Rate", divisions, dsp::Div::bar1, "Synced length of one cycle (Steps: of one step)"),
        C (P::stereoMode, "stereo_mode", "Stereo Mode", "Stereo", stereoModes, 0, "Linked: the right side runs ahead by Stereo Phase. Counter: it turns the other way"),
        F (P::stereoPhase, "stereo_phase", "Stereo Phase", "Phase", 0, 180, 90, 0, U::deg, true, "How far apart the two sides sweep (0 = mono sweep)"),
        F (P::envAmount, "env_amount", "Envelope Amount", "Envelope", -1, 1, 0, 0, U::pctBipolar, true,
           "Your playing moves the notches: + louder sweeps up, - louder sweeps down (up to 4 octaves)"),

        // Steps ----------------------------------------------------------------------------------------
        I (P::stepCount, "step_count", "Step Count", "Steps", 1, 16, 8, "Length of the step pattern"),
        F (P::stepGlide, "step_glide", "Step Glide", "Glide", 0, 1, 0.3f, 0, U::pct, true, "Slide between steps: 0 = rhythmic jumps, 100% = smooth curves"),
        };

        for (int i = 0; i < kNumSteps; ++i)
            v.push_back (F (stepParam (i), kStepIds[i], kStepNames[i], kStepLabels[i], 0, 1, kStepDefaults[i], 0, U::pct, false,
                            "Notch position for this step (drag the bars)"));

        const std::vector<ParamDef> mods = {
        // Modulation sources ---------------------------------------------------------------------------
        C (P::lfo1Shape, "lfo1_shape", "LFO 1 Shape", "Shape", lfoShapes, 0, "LFO 1 waveform"),
        F (P::lfo1Rate,  "lfo1_rate",  "LFO 1 Rate", "Rate", 0.01f, 20, 0.5f, 1.0f, U::hz, true, "LFO 1 speed"),
        B (P::lfo1Sync,  "lfo1_sync",  "LFO 1 Sync", "Sync", false, "Lock LFO 1 to the host tempo"),
        C (P::lfo1Div,   "lfo1_div",   "LFO 1 Division", "Rate", divisions, dsp::Div::bar1, "LFO 1 synced speed"),
        C (P::lfo2Shape, "lfo2_shape", "LFO 2 Shape", "Shape", lfoShapes, 6, "LFO 2 waveform"),
        F (P::lfo2Rate,  "lfo2_rate",  "LFO 2 Rate", "Rate", 0.01f, 20, 2.0f, 1.0f, U::hz, true, "LFO 2 speed"),
        B (P::lfo2Sync,  "lfo2_sync",  "LFO 2 Sync", "Sync", true, "Lock LFO 2 to the host tempo"),
        C (P::lfo2Div,   "lfo2_div",   "LFO 2 Division", "Rate", divisions, dsp::Div::d8, "LFO 2 synced speed"),
        F (P::envAttack,  "env_attack",  "Envelope Attack", "Attack", 0.5f, 500, 10, 30, U::ms, false, "How fast the envelope follows rising level"),
        F (P::envRelease, "env_release", "Envelope Release", "Release", 10, 3000, 250, 300, U::ms, false, "How fast it falls back"),
        F (P::envGain,    "env_gain",    "Envelope Sensitivity", "Sensitivity", -12, 24, 6, 0, U::db, false, "Boosts the envelope for quiet sources"),
        F (P::driftRate,  "drift_rate",  "Drift Rate", "Rate", 0.02f, 20, 0.5f, 1.0f, U::hz, true, "How often Drift picks a new random value"),
        F (P::driftSmooth, "drift_smooth", "Drift Smooth", "Smooth", 0, 1, 0.7f, 0, U::pct, false, "Stepped (0%) to gliding (100%)"),
        };
        v.insert (v.end(), mods.begin(), mods.end());
        // 1.0.1 (appended last): a setting, not part of a sound.
        v.push_back (B (P::clearStop, "clear_stop", "Clear on Stop", "Clear on Stop", false,
                        "When your DAW stops, fade the tails out instead of letting them ring"));
        // 1.1 (appended).
        v.insert (v.end(), {
        B (P::tuneOn,    "tune",       "Tuned Sweep", "Tuned", false,
           "The sweep's resonance leans into the notes of your key. The more Feedback, the clearer the notes"),
        C (P::tuneKey,   "tune_key",   "Tuned Sweep Key", "Key", keys, 0, "Your song's key. Presets, Spin and A/B leave it as you set it"),
        C (P::tuneScale, "tune_scale", "Tuned Sweep Scale", "Scale", scales, 1, "Which notes the sweep lands on"),
        F (P::tuneGlide, "tune_glide", "Tuned Sweep Glide", "Glide", 0, 1, 0.7f, 0, U::pct, true,
           "0% = hard steps from note to note, 100% = a smooth sweep that only leans into the notes"),
        C (P::strikeMode, "strike", "Strike", "Strike", strikeModes, 0,
           "What each hit does. Restart: the sweep starts again. Once: one sweep per hit, then it waits. Throw: the notches jump and fall back"),
        F (P::strikeSens, "strike_sens", "Strike Sensitivity", "Sensitivity", 0, 1, 0.5f, 0, U::pct, false,
           "How small a hit still counts. Turn it down if Strike fires between the beats"),
        F (P::strikeAmount, "strike_throw", "Strike Throw", "Throw", -4, 4, 2, 0, U::oct, true,
           "Throw mode: how far each hit throws the notches, up (+) or down (-), in octaves"),
        F (P::strikeFall, "strike_fall", "Strike Fall", "Fall", 0.03f, 3, 0.4f, 0.4f, U::sec, false,
           "Throw mode: how long the notches take to fall back"),
        B (P::strikePad, "strike_pad", "Strike Pad", "Strike", false,
           "Strike by hand: click it, automate it or play it from a MIDI note. Works in every mode, even with Strike off"),
        C (P::keySource, "key_source", "Listens To", "Listens to", keySources, 0,
           "What the Envelope and Strike follow: this track, or the Key (sidechain) input. With no sidechain connected they follow this track"),
        C (P::phaseField, "phase_field", "Phase On", "Phase on", phaseFields, 0,
           "Phase the whole stereo sound, only the middle (voice, kick, bass) or only the sides. Needs a stereo sound to split"),
        F (P::abMorph, "ab_morph", "A/B Morph", "Morph", 0, 1, 0, 0, U::pct, false,
           "Glide every knob between A (0%) and B (100%). Automate it for transitions"),
        });
        // 1.2 (appended). Every default leaves the sound exactly as in 1.1.
        v.insert (v.end(), {
        C (P::twinMode, "twin", "Twin", "Twin", twinModes, 0,
           "A second phaser. Parallel: the two are mixed. Series: the twin phases the phased sound, for deeper, busier notches"),
        C (P::twinStages, "twin_stages", "Twin Stages", "Stages", stages, 1, "The twin's own stage count"),
        F (P::twinOffset, "twin_offset", "Twin Offset", "Offset", -3, 3, 1, 0, U::oct, true,
           "Where the twin sits from the main sweep, in octaves"),
        C (P::twinDir, "twin_dir", "Twin Direction", "Direction", twinDirs, 1,
           "Same: the twin follows the sweep. Mirror: it moves the other way round the centre (in Rise, it falls)"),
        F (P::twinMix, "twin_mix", "Twin Mix", "Twin Mix", 0, 1, 1, 0, U::pct, true, "How much of the twin you hear"),
        F (P::crown, "crown", "Crown", "Crown", 1000, 20000, 20000, 6000, U::hz, true,
           "Everything above this frequency stays exactly dry, so the air and the hats never phase. 20 kHz = off. With Keel, only a band phases"),
        F (P::duck, "duck", "Duck", "Duck", 0, 1, 0, 0, U::pct, true,
           "The phased sound steps back while the input (or the Key, see Listens to) is loud, and swells back in the gaps"),
        F (P::duckThresh, "duck_thresh", "Duck Threshold", "Threshold", -48, 0, -24, 0, U::db, false,
           "How loud the sound must get before Duck starts"),
        F (P::duckRelease, "duck_release", "Duck Release", "Release", 0.05f, 2, 0.3f, 0.3f, U::sec, false,
           "How long the phaser takes to swell back in"),
        F (P::wander, "wander", "Wander", "Wander", 0, 1, 0, 0, U::pct, true,
           "Every stage drifts slowly on its own, like aging analogue parts: a warmer, living sound"),
        F (P::wanderRate, "wander_rate", "Wander Speed", "Speed", 0.03f, 2, 0.3f, 0.3f, U::hz, true, "How fast the stages wander"),
        });
        return v;
    }();
    return t;
}

const struct TableCheck
{
    TableCheck()
    {
        const auto& t = table();
        jassert ((int) t.size() == kNumParams);
        for (int i = 0; i < (int) t.size(); ++i)
            jassert ((int) t[(size_t) i].p == i);   // table order must match enum P
    }
} tableCheck;
} // namespace

const ParamDef& def (P p) { return table()[(size_t) p]; }

int findParam (const juce::String& id)
{
    static const auto map = []
    {
        std::unordered_map<std::string, int> m;
        for (int i = 0; i < kNumParams; ++i) m[def (i).id] = i;
        return m;
    }();
    const auto it = map.find (id.toStdString());
    return it == map.end() ? -1 : it->second;
}

namespace
{
// Formats v with fine decimals below `limit` and coarse decimals above it.
// The choice is made on the value as it will be printed (rounded), so that
// value -> text -> value -> text is stable (hosts and clap-validator check).
juce::String fmtSplit (float v, float limit, int fineDecimals, int coarseDecimals)
{
    const float scale = std::pow (10.0f, (float) fineDecimals);
    const float shown = std::round (v * scale) / scale;
    return std::abs (shown) < limit ? juce::String (v, fineDecimals) : juce::String (v, coarseDecimals);
}
} // namespace

juce::String formatValue (const ParamDef& d, float v)
{
    using juce::String;
    switch (d.kind)
    {
        case Kind::boolean: return v > 0.5f ? "On" : "Off";
        case Kind::choice:  return (*d.choices)[juce::jlimit (0, d.choices->size() - 1, juce::roundToInt (v))];
        case Kind::integer: return String (juce::roundToInt (v));
        case Kind::flt:     break;
    }
    switch (d.unit)
    {
        case Unit::pct:        return String (juce::roundToInt (v * 100.0f)) + "%";
        case Unit::pctBipolar: { const int k = juce::roundToInt (v * 100.0f); return (k > 0 ? "+" : "") + String (k) + "%"; }
        case Unit::db:         return (v > 0.05f ? "+" : "") + String (v, 1) + " dB";
        case Unit::hz:
            if (std::abs (std::round (v)) >= 1000.0f) return String (v / 1000.0f, 2) + " kHz";
            return fmtSplit (v, 10.0f, 2, 0) + " Hz";
        case Unit::ms:         return fmtSplit (v, 10.0f, 1, 0) + " ms";
        case Unit::sec:        return fmtSplit (v, 10.0f, 2, 1) + " s";
        case Unit::bpm:        return String (v, 1) + " bpm";
        case Unit::oct:        return String (v, 2) + " oct";
        case Unit::deg:        return String (juce::roundToInt (v)) + juce::String::fromUTF8 ("\xc2\xb0");
        case Unit::plain:      return fmtSplit (v, 10.0f, 1, 0);
    }
    return String (v);
}

// The default each parameter reports to the host: its value in the Init preset,
// which is what the plugin loads on startup. Hosts (and clap-validator) expect a
// fresh instance to sit at its reported defaults.
float hostDefault (int i)
{
    for (const auto& [p, val] : factoryPresets().front().values)
        if (idx (p) == i) return val;
    return def (i).def;
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    for (int i = 0; i < kNumParams; ++i)
    {
        const auto& d = def (i);
        const float dflt = hostDefault (i);
        const ParameterID pid { d.id, i > idx (P::clearStop) ? 3 : (i == idx (P::clearStop) ? 2 : 1) };   // 2: added in 1.0.1, 3: in 1.1
        switch (d.kind)
        {
            case Kind::flt:
            {
                NormalisableRange<float> r (d.min, d.max);
                if (d.centre != 0.0f && d.centre > d.min && d.centre < d.max) r.setSkewForCentre (d.centre);
                auto attrs = AudioParameterFloatAttributes()
                                 .withStringFromValueFunction ([&d] (float v, int) { return formatValue (d, v); })
                                 .withValueFromStringFunction ([&d] (const String& s)
                                 {
                                     const float x = s.getFloatValue();
                                     if (d.unit == Unit::pct || d.unit == Unit::pctBipolar) return x / 100.0f;
                                     if (d.unit == Unit::hz && s.containsIgnoreCase ("k")) return x * 1000.0f;
                                     return x;
                                 });
                layout.add (std::make_unique<AudioParameterFloat> (pid, d.name, r, dflt, attrs));
                break;
            }
            case Kind::boolean:
                layout.add (std::make_unique<AudioParameterBool> (pid, d.name, dflt > 0.5f));
                break;
            case Kind::choice:
                layout.add (std::make_unique<AudioParameterChoice> (pid, d.name, *d.choices, (int) dflt));
                break;
            case Kind::integer:
                layout.add (std::make_unique<AudioParameterInt> (pid, d.name, (int) d.min, (int) d.max, (int) dflt));
                break;
        }
    }
    return layout;
}

// ---------------------------------------------------------------------------
const Section kSections[kNumSections] = {
    { "Global",     P::inGain,    P::bassMono },
    { "Core",       P::character, P::keel },
    { "Motion",     P::motion,    P::envAmount },
    { "Steps",      P::stepCount, P::step16 },
    { "Modulators", P::lfo1Shape, P::driftSmooth },
    { "Play",       P::tuneOn,    P::phaseField },
    { "Twin",       P::twinMode,  P::wanderRate },   // 1.2: Twin, Crown, Duck, Wander
};

const juce::StringArray& sourceNames()
{
    static const juce::StringArray s { "None", "LFO 1", "LFO 2", "Envelope", "Drift", "Current",
                                       "Macro 1", "Macro 2", "Macro 3", "Macro 4", "Key Input", "Strike" };
    return s;
}

} // namespace gyre
