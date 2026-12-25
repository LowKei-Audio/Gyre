#pragma once
// Every automatable parameter, defined once in a table (Parameters.cpp):
// ID, display name, range, default, unit and whether the mod matrix can
// reach it. IDs are permanent once shipped (DAW projects and presets store
// them), so rename the display name, never the ID.

#include <juce_audio_processors/juce_audio_processors.h>

namespace gyre
{

// Order matches the table in Parameters.cpp (checked at startup).
enum class P : int
{
    // Global
    inGain, outGain, mix, delta, limiter, anchor, whirl, whirlTime, whirlDepth,
    macro1, macro2, macro3, macro4, tempo, seed, width, bassMono,
    // Core
    character, stages, blend, freq, depth, spread, feedback, drive, tone, keel,
    // Motion (the Current)
    motion, curShape, curRate, curSync, curDiv, stereoMode, stereoPhase, envAmount,
    // Steps
    stepCount, stepGlide,
    step1, step2, step3, step4, step5, step6, step7, step8,
    step9, step10, step11, step12, step13, step14, step15, step16,
    // Modulation sources
    lfo1Shape, lfo1Rate, lfo1Sync, lfo1Div,
    lfo2Shape, lfo2Rate, lfo2Sync, lfo2Div,
    envAttack, envRelease, envGain,
    driftRate, driftSmooth,
    // ---- 1.0.1: fade the tails out when the host transport stops (a setting, not part of a sound)
    clearStop,
    // ---- 1.1 (appended; IDs and order are permanent)
    // Tuned Sweep
    tuneOn, tuneKey, tuneScale, tuneGlide,
    // Strike
    strikeMode, strikeSens, strikeAmount, strikeFall, strikePad,
    // Key (sidechain) input, Mid/Side
    keySource, phaseField,
    // A/B Morph
    abMorph,
    // 1.2 (appended: earlier projects store parameters by ID, presets list values by P)
    twinMode, twinStages, twinOffset, twinDir, twinMix,
    crown,
    duck, duckThresh, duckRelease,
    wander, wanderRate,
    count
};

inline constexpr int kNumParams = (int) P::count;
inline constexpr int idx (P p) noexcept { return (int) p; }
inline constexpr int kNumSteps = 16;
// Settings that belong to the project, not to a sound: presets, Spin and A/B keep them.
// (The song's key, and Morph, which is the A/B control itself.)
inline constexpr bool isSetting (int i) noexcept { return i == idx (P::clearStop) || i == idx (P::tuneKey) || i == idx (P::abMorph); }
inline P stepParam (int i) noexcept { return (P) (idx (P::step1) + juce::jlimit (0, kNumSteps - 1, i)); }

enum class Kind { flt, boolean, choice, integer };
enum class Unit { plain, pct, pctBipolar, db, hz, ms, sec, bpm, oct, deg };

struct ParamDef
{
    P p;
    const char* id;
    const char* name;       // full name (DAW automation lane)
    const char* label;      // short knob legend
    Kind kind;
    float min, max, def;
    float centre;           // skew so this value sits mid-knob (0 = linear)
    Unit unit;
    bool modulatable;       // may be a mod-matrix destination
    const juce::StringArray* choices = nullptr;
    const char* help = "";  // one-line description for tooltips / hint bar
};

const ParamDef& def (P p);
inline const ParamDef& def (int i) { return def ((P) i); }
int findParam (const juce::String& id);   // -1 if unknown

namespace Choices
{
    extern const juce::StringArray characters, stages, blends, motions, currentShapes, stereoModes, divisions, lfoShapes, keys, scales, strikeModes, keySources, phaseFields;
    extern const juce::StringArray twinModes, twinDirs;   // 1.2
}

// Text shown for a value of a parameter (used by the host and the UI).
juce::String formatValue (const ParamDef& d, float value);

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

// ---------------------------------------------------------------------------
// Parameter groups, for menus (mod destinations) and the docs.
struct Section
{
    const char* name;
    P first, last;
};
inline constexpr int kNumSections = 7;
extern const Section kSections[kNumSections];

// ---------------------------------------------------------------------------
// Modulation sources for the matrix. "Current" is Gyre's own sweep (left channel).
enum class Src : int { none = 0, lfo1, lfo2, env, drift, current, macro1, macro2, macro3, macro4,
                         key, strike, count };   // 1.1, appended: saved matrices store these numbers
inline constexpr int kNumSources = (int) Src::count;
const juce::StringArray& sourceNames();
inline bool isBipolar (Src s) noexcept { return s == Src::lfo1 || s == Src::lfo2 || s == Src::drift || s == Src::current; }

inline constexpr int kMatrixSlots = 16;
inline constexpr int kNumMacros = 4;
inline constexpr const char* kMacroNames[kNumMacros] = { "Swirl", "Motion", "Color", "Width" };

} // namespace gyre
