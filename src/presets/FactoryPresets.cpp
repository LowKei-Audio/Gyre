#include "FactoryPresets.h"
#include "../dsp/Current.h"
#include "../dsp/Phaser.h"
#include "../dsp/Strike.h"
#include "../dsp/Tuner.h"

namespace gyre
{

// ---------------------------------------------------------------------------
// Standard macro kit, so the four macros always do something meaningful:
//   1 Swirl  - more resonance (in the direction the feedback already leans) and depth
//   2 Motion - a free current turns faster; a synced one sweeps deeper and wider
//   3 Color  - drive, stage spread and a brighter tone
//   4 Width  - the two sides sweep further apart, and the image widens
// Amounts are in normalised units (fractions of each parameter's full range).
std::vector<Route> macroKit (const std::array<float, kNumParams>& v)
{
    const float fbSign = v[(size_t) idx (P::feedback)] < 0.0f ? -1.0f : 1.0f;
    const bool synced = v[(size_t) idx (P::curSync)] > 0.5f;

    std::vector<Route> r;
    r.push_back ({ Src::macro1, P::feedback, 0.22f * fbSign });
    r.push_back ({ Src::macro1, P::depth, 0.2f });
    if (synced)
    {
        r.push_back ({ Src::macro2, P::depth, 0.15f });
        r.push_back ({ Src::macro2, P::stereoPhase, 0.25f });
    }
    else
    {
        r.push_back ({ Src::macro2, P::curRate, 0.3f });
        r.push_back ({ Src::macro2, P::depth, 0.1f });
    }
    r.push_back ({ Src::macro3, P::drive, 0.45f });
    r.push_back ({ Src::macro3, P::spread, 0.3f });
    r.push_back ({ Src::macro3, P::tone, 0.15f });
    r.push_back ({ Src::macro4, P::stereoPhase, 0.45f });
    r.push_back ({ Src::macro4, P::width, 0.2f });
    return r;
}

// ---------------------------------------------------------------------------
namespace
{
using namespace dsp;

// Choice indices, for readability.
namespace Ch { enum { clean = 0, classic, vibe, deep }; }
namespace St { enum { s2 = 0, s4, s6, s8, s10, s12, s16, s20, s24 }; }
namespace Bl { enum { phase = 0, inverse, vibrato }; }
namespace Mo { enum { swing = 0, rise, fall }; }
namespace Sh { enum { sine = 0, tri, rampUp, rampDown, square, sh, smooth, steps }; }
namespace Sc { enum { major = 0, minor, majPent, minPent, blues, harm, dorian, mixo, majChord, minChord, fifths, octaves, chromatic }; }   // Tuner.h
namespace Hit { enum { off = 0, restart, once, throwIt }; }
namespace Fd { enum { stereo = 0, mid, sides }; }
constexpr float fromKey = 1.0f;   // Listens to: Key
namespace Tw { enum { off = 0, parallel, series }; }   // 1.2
constexpr float mirror = 1.0f, same = 0.0f;              // Twin Direction
namespace Lfo { enum { sine = 0, tri, sawUp, sawDown, square, sh, smooth }; }

constexpr float on = 1.0f;

// A step pattern as parameter values.
std::vector<std::pair<P, float>> pattern (std::initializer_list<float> steps)
{
    std::vector<std::pair<P, float>> v;
    int i = 0;
    for (float s : steps) v.push_back ({ stepParam (i++), s });
    v.push_back ({ P::stepCount, (float) i });
    return v;
}

std::vector<std::pair<P, float>> join (std::vector<std::pair<P, float>> a, const std::vector<std::pair<P, float>>& b)
{
    a.insert (a.end(), b.begin(), b.end());
    return a;
}

std::vector<FactoryPreset> build()
{
    std::vector<FactoryPreset> v;

    // ======================================================================= Init
    v.push_back ({ "Init", "Init",
        "A warm six-stage phaser, slowly turning. Try Rise for the endless Vortex, or hold Whirl.",
        {} });

    // ======================================================================= Classic
    v.push_back ({ "Studio Seventy-One", "Classic",
        "A smooth studio phaser in the spirit of the first rackmount units: wide, sweet and slow.",
        { { P::stages, St::s6 }, { P::freq, 900.0f }, { P::depth, 3.6f }, { P::feedback, 0.2f }, { P::spread, 0.08f },
          { P::curRate, 0.22f }, { P::stereoPhase, 90.0f } } });
    v.push_back ({ "Little Orange", "Classic",
        "The four-stage pedal sound: one bouncy notch pair and a gentle throb. Lovely on clean guitar and keys.",
        { { P::stages, St::s4 }, { P::freq, 800.0f }, { P::depth, 3.0f }, { P::feedback, 0.25f }, { P::spread, 0.0f },
          { P::curRate, 0.6f }, { P::stereoPhase, 0.0f } } });
    v.push_back ({ "Pebble", "Classic",
        "Four stages with the colour switch thrown: more feedback, a vocal, quacking sweep.",
        { { P::stages, St::s4 }, { P::freq, 650.0f }, { P::depth, 3.2f }, { P::feedback, 0.62f }, { P::spread, 0.05f },
          { P::curRate, 0.3f }, { P::stereoPhase, 45.0f } } });
    v.push_back ({ "Slow Tide", "Classic",
        "Twelve stages moving like a tide coming in. Pads and strings drift wide across the stereo field.",
        { { P::stages, St::s12 }, { P::freq, 600.0f }, { P::depth, 4.0f }, { P::feedback, 0.45f }, { P::spread, 0.15f },
          { P::curRate, 0.08f }, { P::stereoPhase, 120.0f } } });
    v.push_back ({ "Jet Wash", "Classic",
        "Sixteen stages and heavy feedback: the jet-plane whoosh. Great on drum buses and breakdowns.",
        { { P::stages, St::s16 }, { P::freq, 1200.0f }, { P::depth, 5.0f }, { P::feedback, 0.75f }, { P::spread, 0.05f },
          { P::drive, 0.15f }, { P::curRate, 0.12f }, { P::stereoPhase, 60.0f } } });
    v.push_back ({ "Funk Strum", "Classic",
        "A quick, tight sweep for rhythm guitar and clav. Sits in the groove without washing it out.",
        { { P::stages, St::s4 }, { P::freq, 1100.0f }, { P::depth, 2.4f }, { P::feedback, 0.35f },
          { P::curShape, Sh::tri }, { P::curSync, on }, { P::curDiv, Div::d2 }, { P::stereoPhase, 30.0f } } });
    v.push_back ({ "Clean Glass", "Classic",
        "Ideal, mismatch-free stages: precise notches with no colour of their own. A clean reference phaser.",
        { { P::character, Ch::clean }, { P::stages, St::s8 }, { P::freq, 1000.0f }, { P::depth, 3.5f },
          { P::feedback, 0.3f }, { P::spread, 0.0f }, { P::curRate, 0.2f } } });

    // ======================================================================= Vibe
    v.push_back ({ "Lamp and Cell", "Vibe",
        "Uneven stages and a lagging photocell: the throbbing, liquid swirl of the classic vibe pedal.",
        { { P::character, Ch::vibe }, { P::stages, St::s4 }, { P::freq, 500.0f }, { P::depth, 2.6f }, { P::feedback, 0.0f },
          { P::spread, 0.5f }, { P::curRate, 1.4f }, { P::stereoPhase, 20.0f } } });
    v.push_back ({ "Vibe Vibrato", "Vibe",
        "Phase only, no dry signal: the vibe's warbling vibrato setting. Push Motion for seasick depth.",
        { { P::character, Ch::vibe }, { P::stages, St::s4 }, { P::blend, Bl::vibrato }, { P::freq, 600.0f }, { P::depth, 2.2f },
          { P::feedback, 0.0f }, { P::spread, 0.5f }, { P::curRate, 5.0f }, { P::stereoPhase, 0.0f } } });
    v.push_back ({ "Throb", "Vibe",
        "A fast, chewy pulse that breathes with the beat. Made for lead guitar and Rhodes.",
        { { P::character, Ch::vibe }, { P::stages, St::s4 }, { P::freq, 450.0f }, { P::depth, 3.0f }, { P::feedback, 0.15f },
          { P::spread, 0.4f }, { P::curRate, 3.2f }, { P::stereoPhase, 30.0f }, { P::drive, 0.2f } } });
    v.push_back ({ "Slow Cell", "Vibe",
        "Eight vibe stages turning slowly. The lag makes every sweep rise quickly and sink lazily.",
        { { P::character, Ch::vibe }, { P::stages, St::s8 }, { P::freq, 550.0f }, { P::depth, 3.0f }, { P::feedback, 0.2f },
          { P::spread, 0.35f }, { P::curRate, 0.6f }, { P::stereoPhase, 90.0f } } });
    v.push_back ({ "Rotary Dream", "Vibe",
        "A slow, chorale-like swirl. Hold Whirl to spin it up like a rotating speaker going fast.",
        { { P::character, Ch::vibe }, { P::stages, St::s6 }, { P::freq, 700.0f }, { P::depth, 2.4f }, { P::feedback, 0.1f },
          { P::spread, 0.45f }, { P::curRate, 0.7f }, { P::stereoPhase, 150.0f }, { P::whirlTime, 1.6f }, { P::whirlDepth, 0.9f } } });

    // ======================================================================= Vortex
    v.push_back ({ "Endless Rise", "Vortex",
        "The Vortex: notches climb forever and never arrive. A barber-pole sweep for builds and risers.",
        { { P::motion, Mo::rise }, { P::character, Ch::clean }, { P::stages, St::s8 }, { P::freq, 900.0f }, { P::depth, 5.0f },
          { P::feedback, 0.4f }, { P::curRate, 0.08f }, { P::stereoPhase, 30.0f } } });
    v.push_back ({ "Endless Fall", "Vortex",
        "The same endless sweep, falling. Pulls a mix down and inward without ever bottoming out.",
        { { P::motion, Mo::fall }, { P::character, Ch::clean }, { P::stages, St::s8 }, { P::freq, 900.0f }, { P::depth, 5.0f },
          { P::feedback, 0.4f }, { P::curRate, 0.08f }, { P::stereoPhase, 30.0f } } });
    v.push_back ({ "Counter Gyre", "Vortex",
        "Two currents turning against each other: the left side rises while the right side falls.",
        { { P::motion, Mo::rise }, { P::stereoMode, 1.0f }, { P::stereoPhase, 0.0f }, { P::stages, St::s12 }, { P::freq, 800.0f },
          { P::depth, 5.0f }, { P::feedback, 0.5f }, { P::curRate, 0.06f } } });
    v.push_back ({ "Maelstrom", "Vortex",
        "Deep stages, heavy feedback and drive, spiralling upward. Big, dark and relentless.",
        { { P::motion, Mo::rise }, { P::character, Ch::deep }, { P::stages, St::s16 }, { P::freq, 700.0f }, { P::depth, 6.0f },
          { P::feedback, 0.8f }, { P::drive, 0.3f }, { P::curRate, 0.2f }, { P::stereoPhase, 60.0f } } });
    v.push_back ({ "Spiral Staircase", "Vortex",
        "One full turn every four bars, locked to your tempo. A rise that never stops for long builds.",
        { { P::motion, Mo::rise }, { P::curSync, on }, { P::curDiv, Div::bars4 }, { P::stages, St::s10 }, { P::freq, 1000.0f },
          { P::depth, 5.0f }, { P::feedback, 0.55f }, { P::stereoPhase, 45.0f } } });
    v.push_back ({ "Drain", "Vortex",
        "Hollow, negative feedback circling downward, darkened. Like the sound is slipping away.",
        { { P::motion, Mo::fall }, { P::stages, St::s12 }, { P::freq, 800.0f }, { P::depth, 4.5f }, { P::feedback, -0.6f },
          { P::tone, -0.4f }, { P::curRate, 0.3f }, { P::stereoPhase, 90.0f } } });
    v.push_back ({ "Laser Fall", "Vortex",
        "Fast, resonant and endlessly falling: a sci-fi zap that keeps on firing.",
        { { P::motion, Mo::fall }, { P::character, Ch::clean }, { P::stages, St::s16 }, { P::freq, 1500.0f }, { P::depth, 6.0f },
          { P::feedback, 0.85f }, { P::curRate, 1.5f }, { P::stereoPhase, 20.0f } } });

    // ======================================================================= Rhythmic
    v.push_back ({ "Step Current", "Rhythmic",
        "An eight-step pattern on sixteenths: the notches jump in rhythm. Draw your own on the MOTION page.",
        join ({ { P::curShape, Sh::steps }, { P::curSync, on }, { P::curDiv, Div::d16 }, { P::stepGlide, 0.15f },
                { P::stages, St::s8 }, { P::freq, 900.0f }, { P::depth, 4.0f }, { P::feedback, 0.5f }, { P::stereoPhase, 0.0f } },
              pattern ({ 0.1f, 0.8f, 0.35f, 1.0f, 0.15f, 0.6f, 0.4f, 0.9f })) });
    v.push_back ({ "Gated Tide", "Rhythmic",
        "A square current on eighths: the sweep snaps between two positions like a gate.",
        { { P::curShape, Sh::square }, { P::curSync, on }, { P::curDiv, Div::d8 }, { P::stages, St::s8 }, { P::freq, 1000.0f },
          { P::depth, 3.0f }, { P::feedback, 0.5f }, { P::stereoPhase, 0.0f } } });
    v.push_back ({ "Triplet Swirl", "Rhythmic",
        "A triangle sweep on quarter-note triplets that rolls against straight beats.",
        { { P::curShape, Sh::tri }, { P::curSync, on }, { P::curDiv, Div::d4T }, { P::stages, St::s6 }, { P::freq, 800.0f },
          { P::depth, 3.5f }, { P::feedback, 0.4f }, { P::stereoPhase, 90.0f } } });
    v.push_back ({ "Random Currents", "Rhythmic",
        "Sample-and-hold on eighths: a new notch position every step, different on each side.",
        { { P::curShape, Sh::sh }, { P::curSync, on }, { P::curDiv, Div::d8 }, { P::stages, St::s8 }, { P::freq, 900.0f },
          { P::depth, 3.5f }, { P::feedback, 0.55f }, { P::stereoPhase, 180.0f } } });
    v.push_back ({ "Hat Shimmer", "Rhythmic",
        "Inverse blend with a half-bar ramp: thin, airy movement made for hi-hats and shakers.",
        { { P::blend, Bl::inverse }, { P::curShape, Sh::rampUp }, { P::curSync, on }, { P::curDiv, Div::d2 }, { P::stages, St::s4 },
          { P::freq, 4000.0f }, { P::depth, 2.5f }, { P::feedback, 0.3f }, { P::keel, 300.0f }, { P::mix, 0.7f } } });
    v.push_back ({ "Bounce Steps", "Rhythmic",
        "Sixteen gliding steps over one bar: a melodic, bouncing sweep for synth leads.",
        join ({ { P::curShape, Sh::steps }, { P::curSync, on }, { P::curDiv, Div::d16 }, { P::stepGlide, 0.6f },
                { P::stages, St::s10 }, { P::freq, 1100.0f }, { P::depth, 3.5f }, { P::feedback, 0.6f }, { P::stereoPhase, 45.0f } },
              pattern ({ 0.0f, 0.5f, 1.0f, 0.5f, 0.2f, 0.7f, 0.9f, 0.4f, 0.1f, 0.6f, 1.0f, 0.3f, 0.25f, 0.8f, 0.55f, 0.95f })) });

    // ======================================================================= Expressive
    v.push_back ({ "Touch Sweep", "Expressive",
        "Your playing moves the notches: dig in and they rise, ease off and they fall. A phaser-wah.",
        { { P::depth, 0.0f }, { P::envAmount, 0.8f }, { P::freq, 300.0f }, { P::stages, St::s8 }, { P::feedback, 0.6f },
          { P::envAttack, 5.0f }, { P::envRelease, 200.0f }, { P::envGain, 9.0f }, { P::stereoPhase, 0.0f } } });
    v.push_back ({ "Duck Dive", "Expressive",
        "Louder notes push the sweep down; it floats back up in the gaps. Great on bass and plucks.",
        { { P::envAmount, -0.6f }, { P::freq, 2500.0f }, { P::depth, 1.0f }, { P::curRate, 0.15f }, { P::stages, St::s6 },
          { P::feedback, 0.45f }, { P::envAttack, 8.0f }, { P::envRelease, 350.0f } } });
    v.push_back ({ "Pump Phase", "Expressive",
        "Kick-driven: each hit throws the notches down, then they swell back. Sidechain feel, no routing.",
        { { P::envAmount, -0.75f }, { P::freq, 1800.0f }, { P::depth, 1.5f }, { P::curRate, 0.1f }, { P::stages, St::s8 },
          { P::feedback, 0.5f }, { P::envAttack, 2.0f }, { P::envRelease, 180.0f }, { P::envGain, 6.0f }, { P::keel, 90.0f } } });

    // ======================================================================= Deep & Resonant
    v.push_back ({ "Metal Throat", "Deep & Resonant",
        "Negative feedback through deep stages: hollow, metallic and talking. Turn Swirl for more bite.",
        { { P::character, Ch::deep }, { P::stages, St::s16 }, { P::freq, 900.0f }, { P::depth, 2.0f }, { P::feedback, -0.85f },
          { P::curRate, 0.2f }, { P::stereoPhase, 60.0f } } });
    v.push_back ({ "Whoosh Vocal", "Deep & Resonant",
        "Strong positive feedback for a singing, vowel-like sweep that rides on top of the sound.",
        { { P::stages, St::s12 }, { P::freq, 800.0f }, { P::depth, 3.5f }, { P::feedback, 0.85f }, { P::curRate, 0.15f },
          { P::stereoPhase, 90.0f } } });
    v.push_back ({ "Twelve Notches", "Deep & Resonant",
        "All 24 stages, perfectly matched: twelve razor-sharp notches combing through the sound.",
        { { P::character, Ch::clean }, { P::stages, St::s24 }, { P::spread, 0.0f }, { P::freq, 700.0f }, { P::depth, 2.5f },
          { P::feedback, 0.5f }, { P::curRate, 0.1f }, { P::stereoPhase, 30.0f } } });
    v.push_back ({ "Tuned Hollow", "Deep & Resonant",
        "A still phaser: no sweep, high feedback, tuned near A. A resonant colour. Turn Freq to retune it.",
        { { P::depth, 0.0f }, { P::freq, 440.0f }, { P::stages, St::s8 }, { P::feedback, 0.8f }, { P::spread, 0.0f },
          { P::stereoPhase, 0.0f } } });
    v.push_back ({ "Inverse Throat", "Deep & Resonant",
        "Inverse blend turns notches into peaks: a thin, nasal, talking sweep.",
        { { P::blend, Bl::inverse }, { P::stages, St::s8 }, { P::freq, 1000.0f }, { P::depth, 3.0f }, { P::feedback, 0.6f },
          { P::curRate, 0.5f }, { P::keel, 150.0f } } });

    // ======================================================================= Mix Tools
    v.push_back ({ "Gentle Air", "Mix Tools",
        "Barely there: a slow, bright shimmer on the top end, with the lows kept dry. Safe on anything.",
        { { P::mix, 0.4f }, { P::stages, St::s4 }, { P::freq, 3000.0f }, { P::depth, 2.0f }, { P::feedback, 0.1f },
          { P::curRate, 0.15f }, { P::keel, 150.0f }, { P::tone, 0.3f } } });
    v.push_back ({ "Bus Motion", "Mix Tools",
        "Subtle movement for a whole mix or a group: slow, wide and low-safe.",
        { { P::mix, 0.3f }, { P::stages, St::s6 }, { P::freq, 1200.0f }, { P::depth, 2.5f }, { P::feedback, 0.15f },
          { P::curRate, 0.08f }, { P::keel, 200.0f }, { P::width, 1.2f }, { P::stereoPhase, 120.0f } } });
    v.push_back ({ "808 Safe Swirl", "Mix Tools",
        "A deep phaser that never touches the sub: the Keel keeps the 808 solid while the top swirls.",
        { { P::keel, 180.0f }, { P::bassMono, 120.0f }, { P::stages, St::s8 }, { P::freq, 900.0f }, { P::depth, 3.5f },
          { P::feedback, 0.5f }, { P::curRate, 0.25f } } });
    v.push_back ({ "Wide Pad Shimmer", "Mix Tools",
        "The two sides sweep in opposite directions for a huge, moving stereo pad.",
        { { P::stereoPhase, 180.0f }, { P::width, 1.4f }, { P::stages, St::s10 }, { P::freq, 1000.0f }, { P::depth, 3.5f },
          { P::feedback, 0.35f }, { P::curRate, 0.07f }, { P::keel, 120.0f } } });

    // ======================================================================= Sound Design
    v.push_back ({ "Broken Lamp", "Sound Design",
        "A vibe with a failing bulb: random, driven and unpredictable.",
        { { P::character, Ch::vibe }, { P::stages, St::s6 }, { P::curShape, Sh::smooth }, { P::curRate, 2.0f }, { P::drive, 0.5f },
          { P::freq, 600.0f }, { P::depth, 3.5f }, { P::feedback, 0.3f }, { P::stereoPhase, 120.0f } } });
    v.push_back ({ "Spin Cycle", "Sound Design",
        "Set up for Whirl: hold it and the current spins up to a blur, let go and it coasts down.",
        { { P::stages, St::s8 }, { P::freq, 900.0f }, { P::depth, 3.0f }, { P::feedback, 0.5f }, { P::curRate, 0.5f },
          { P::whirlTime, 2.5f }, { P::whirlDepth, 1.0f }, { P::stereoPhase, 90.0f } } });
    v.push_back ({ "Cassette Warble", "Sound Design",
        "Vibrato blend with a drifting, random current: worn tape wow and flutter.",
        { { P::blend, Bl::vibrato }, { P::stages, St::s6 }, { P::curShape, Sh::smooth }, { P::curRate, 1.2f }, { P::depth, 0.8f },
          { P::freq, 900.0f }, { P::feedback, 0.0f }, { P::stereoPhase, 40.0f }, { P::driftRate, 0.4f }, { P::tone, -0.3f } },
        { { Src::drift, P::freq, 0.06f } } });
    v.push_back ({ "Underwater", "Sound Design",
        "Dark, deep and slow: the sound heard from below the surface.",
        { { P::tone, -0.8f }, { P::stages, St::s12 }, { P::feedback, 0.6f }, { P::freq, 400.0f }, { P::depth, 2.5f },
          { P::curRate, 0.2f }, { P::stereoPhase, 140.0f } } });
    v.push_back ({ "Radio Ghost", "Sound Design",
        "Driven, thin and bright: a phased transmission from somewhere far away.",
        { { P::blend, Bl::inverse }, { P::drive, 0.6f }, { P::tone, 0.6f }, { P::stages, St::s4 }, { P::keel, 300.0f },
          { P::freq, 1800.0f }, { P::depth, 2.0f }, { P::feedback, 0.45f }, { P::curRate, 0.35f } },
        { { Src::lfo2, P::feedback, 0.08f } } });
    v.push_back ({ "Tidal Lock", "Sound Design",
        "LFO 1 slowly moves the Freq while the current spins fast: a sweep within a sweep.",
        { { P::stages, St::s10 }, { P::freq, 900.0f }, { P::depth, 1.2f }, { P::feedback, 0.6f }, { P::curRate, 4.0f },
          { P::lfo1Rate, 0.07f }, { P::stereoPhase, 90.0f } },
        { { Src::lfo1, P::freq, 0.3f } } });

    // ---------------------------------------------------------------- 1.1
    // New presets go after the old ones, so saved positions in the list never move.
    // Set your song's Key once: presets leave it alone.

    // ======================================================================= Tuned
    v.push_back ({ "Singing Swell", "Tuned",
        "A slow sweep that leans into every note of your key. Set Key to your song, then play pads through it.",
        { { P::outGain, 3.5f }, { P::tuneOn, on }, { P::tuneScale, Sc::minor }, { P::tuneGlide, 0.75f }, { P::stages, St::s8 }, { P::freq, 700.0f },
          { P::depth, 2.6f }, { P::feedback, 0.8f }, { P::spread, 0.0f }, { P::curRate, 0.12f }, { P::stereoPhase, 40.0f } } });
    v.push_back ({ "Pentatonic Steps", "Tuned",
        "Sixteenth steps that always land on pentatonic notes: a melody hiding inside your chords. Redraw it on MOTION.",
        join ({ { P::tuneOn, on }, { P::tuneScale, Sc::minPent }, { P::tuneGlide, 0.1f }, { P::curShape, Sh::steps }, { P::curSync, on },
                { P::curDiv, Div::d16 }, { P::stepGlide, 0.05f }, { P::stages, St::s8 }, { P::spread, 0.0f }, { P::freq, 900.0f },
                { P::depth, 2.6f }, { P::feedback, 0.86f }, { P::stereoPhase, 0.0f } },
              pattern ({ 0.05f, 0.4f, 0.25f, 0.65f, 0.4f, 0.85f, 0.65f, 0.5f, 0.05f, 0.4f, 0.55f, 0.75f, 1.0f, 0.75f, 0.5f, 0.25f })) });
    v.push_back ({ "Chord Climber", "Tuned",
        "The Vortex climbs the notes of a minor chord forever. Endless tension that stays in tune.",
        { { P::tuneOn, on }, { P::tuneScale, Sc::minChord }, { P::tuneGlide, 0.45f }, { P::motion, Mo::rise }, { P::character, Ch::clean },
          { P::stages, St::s8 }, { P::spread, 0.0f }, { P::freq, 800.0f }, { P::depth, 4.0f }, { P::feedback, 0.82f }, { P::curRate, 0.07f },
          { P::stereoPhase, 20.0f } } });
    v.push_back ({ "Octave Bells", "Tuned",
        "Random steps that only ever land on the root and fifth. Glassy accents over drums or keys.",
        { { P::tuneOn, on }, { P::tuneScale, Sc::fifths }, { P::tuneGlide, 0.0f }, { P::curShape, Sh::sh }, { P::curSync, on },
          { P::curDiv, Div::d8 }, { P::character, Ch::clean }, { P::stages, St::s8 }, { P::spread, 0.0f }, { P::freq, 1300.0f }, { P::depth, 4.0f },
          { P::feedback, 0.88f }, { P::stereoPhase, 180.0f }, { P::mix, 0.8f } } });
    v.push_back ({ "Drone Tuner", "Tuned",
        "Stands still on one note of your key. Turn Freq to walk it up and down the scale like a resonator.",
        { { P::outGain, 3.5f }, { P::tuneOn, on }, { P::tuneScale, Sc::minPent }, { P::tuneGlide, 0.3f }, { P::depth, 0.0f }, { P::freq, 440.0f },
          { P::character, Ch::clean }, { P::stages, St::s8 }, { P::spread, 0.0f }, { P::feedback, 0.92f }, { P::stereoPhase, 0.0f } } });
    v.push_back ({ "Blues Wah", "Tuned",
        "Your playing sweeps through blues notes: a wah that never lands on a wrong one.",
        { { P::tuneOn, on }, { P::tuneScale, Sc::blues }, { P::tuneGlide, 0.6f }, { P::depth, 0.0f }, { P::envAmount, 0.6f }, { P::freq, 320.0f },
          { P::stages, St::s4 }, { P::spread, 0.0f }, { P::feedback, 0.82f }, { P::envAttack, 8.0f }, { P::envRelease, 260.0f }, { P::envGain, 9.0f },
          { P::stereoPhase, 0.0f }, { P::drive, 0.15f } } });
    v.push_back ({ "Slow Aurora", "Tuned",
        "A wide, wandering shimmer on major pentatonic notes, different on each side. Ambient pads and guitars.",
        { { P::tuneOn, on }, { P::tuneScale, Sc::majPent }, { P::tuneGlide, 0.85f }, { P::curShape, Sh::smooth }, { P::curRate, 0.18f },
          { P::stages, St::s12 }, { P::spread, 0.02f }, { P::freq, 1100.0f }, { P::depth, 3.2f }, { P::feedback, 0.78f }, { P::stereoPhase, 180.0f },
          { P::width, 1.25f }, { P::keel, 140.0f } } });

    // ======================================================================= Strike
    v.push_back ({ "Restart Swirl", "Strike",
        "Every hit starts the sweep again from the same place, so each chord or drum hit gets the same swirl.",
        { { P::outGain, 1.0f }, { P::strikeMode, Hit::restart }, { P::strikeSens, 0.5f }, { P::curShape, Sh::rampDown }, { P::curRate, 0.9f }, { P::stages, St::s8 },
          { P::freq, 900.0f }, { P::depth, 3.6f }, { P::feedback, 0.6f }, { P::stereoPhase, 30.0f } } });
    v.push_back ({ "One Shot Dive", "Strike",
        "One dive per hit, then it waits for the next. Made for snares, claps and stabs.",
        { { P::outGain, 1.5f }, { P::strikeMode, Hit::once }, { P::curShape, Sh::rampDown }, { P::curRate, 1.6f }, { P::stages, St::s12 }, { P::freq, 1100.0f },
          { P::depth, 4.5f }, { P::feedback, 0.72f }, { P::stereoPhase, 0.0f } } });
    v.push_back ({ "Snare Throw", "Strike",
        "Hits throw the notches up two octaves and they fall straight back: a phased crack on every snare.",
        { { P::strikeMode, Hit::throwIt }, { P::strikeAmount, 2.2f }, { P::strikeFall, 0.3f }, { P::freq, 600.0f }, { P::depth, 0.6f },
          { P::curRate, 0.2f }, { P::stages, St::s6 }, { P::feedback, 0.65f }, { P::stereoPhase, 40.0f } } });
    v.push_back ({ "Zap Drop", "Strike",
        "A fast, resonant fall from high above on every hit. Laser drums.",
        { { P::strikeMode, Hit::throwIt }, { P::strikeAmount, 2.4f }, { P::strikeFall, 0.2f }, { P::freq, 600.0f }, { P::depth, 0.4f }, { P::curRate, 0.3f },
          { P::character, Ch::clean }, { P::stages, St::s12 }, { P::spread, 0.0f }, { P::feedback, 0.8f }, { P::stereoPhase, 0.0f } } });
    v.push_back ({ "Tuned Pluck", "Strike",
        "Each note throws the resonance up and lets it fall back down the scale, step by step.",
        { { P::outGain, 2.5f }, { P::strikeMode, Hit::throwIt }, { P::strikeAmount, 2.5f }, { P::strikeFall, 0.9f }, { P::tuneOn, on }, { P::tuneScale, Sc::minPent },
          { P::tuneGlide, 0.35f }, { P::freq, 520.0f }, { P::depth, 0.0f }, { P::stages, St::s8 }, { P::spread, 0.0f }, { P::feedback, 0.84f },
          { P::stereoPhase, 0.0f } } });
    v.push_back ({ "New Weather", "Strike",
        "Every hit picks a new random place for the notches and holds it. No two bars alike.",
        { { P::strikeMode, Hit::restart }, { P::curShape, Sh::sh }, { P::curRate, 0.05f }, { P::stages, St::s10 }, { P::freq, 1000.0f },
          { P::depth, 4.0f }, { P::feedback, 0.62f }, { P::stereoPhase, 0.0f } } });

    // ======================================================================= Sidechain
    v.push_back ({ "Kick Throw", "Sidechain",
        "Send your kick to the Key input: every kick throws the notches down and they swell back up.",
        { { P::keySource, fromKey }, { P::strikeMode, Hit::throwIt }, { P::strikeAmount, -2.4f }, { P::strikeFall, 0.45f }, { P::freq, 1800.0f },
          { P::depth, 0.8f }, { P::curRate, 0.1f }, { P::stages, St::s8 }, { P::feedback, 0.55f }, { P::keel, 90.0f }, { P::stereoPhase, 60.0f } } });
    v.push_back ({ "Pad Meets Drums", "Sidechain",
        "The drums on the Key input restart a wide sweep on the pad, so it moves with the groove.",
        { { P::keySource, fromKey }, { P::strikeMode, Hit::restart }, { P::strikeSens, 0.35f }, { P::curShape, Sh::tri }, { P::curRate, 0.8f },
          { P::stages, St::s10 }, { P::freq, 1000.0f }, { P::depth, 3.2f }, { P::feedback, 0.5f }, { P::stereoPhase, 120.0f }, { P::keel, 120.0f } } });
    v.push_back ({ "Vocal Shadow", "Sidechain",
        "The voice on the Key input pushes the notches of this track out of its way while it sings.",
        { { P::keySource, fromKey }, { P::envAmount, 0.5f }, { P::envAttack, 25.0f }, { P::envRelease, 400.0f }, { P::envGain, 6.0f },
          { P::freq, 900.0f }, { P::depth, 1.0f }, { P::curRate, 0.12f }, { P::stages, St::s6 }, { P::feedback, 0.3f }, { P::keel, 150.0f },
          { P::mix, 0.7f } } });

    // ======================================================================= Performance
    v.push_back ({ "Sides Only Air", "Performance",
        "Only the sides move: voice, kick and bass in the middle stay untouched. Safe on a whole mix.",
        { { P::phaseField, Fd::sides }, { P::stages, St::s6 }, { P::freq, 1600.0f }, { P::depth, 3.2f }, { P::feedback, 0.4f }, { P::curRate, 0.1f },
          { P::width, 1.15f } } });
    v.push_back ({ "Mid Sweep", "Performance",
        "Sweeps just the middle while the stereo sides stay wide and clear. A DJ filter with a difference.",
        { { P::phaseField, Fd::mid }, { P::stages, St::s8 }, { P::freq, 1000.0f }, { P::depth, 4.0f }, { P::feedback, 0.6f }, { P::curSync, on },
          { P::curDiv, Div::bars2 }, { P::keel, 110.0f } } });
    v.push_back ({ "DJ Launchpad", "Performance",
        "Whirl, Anchor and Strike all set up to play by hand or from MIDI notes C1, C#1 and D1.",
        { { P::stages, St::s8 }, { P::freq, 1000.0f }, { P::depth, 3.4f }, { P::feedback, 0.6f }, { P::curSync, on }, { P::curDiv, Div::bar1 },
          { P::curShape, Sh::tri }, { P::whirlTime, 0.8f }, { P::whirlDepth, 0.85f }, { P::stereoPhase, 45.0f }, { P::keel, 100.0f } } });
    v.push_back ({ "Morph Ready", "Performance",
        "A gentle start for A/B Morph: click B, turn Swirl and Motion up, then ride the Morph slider.",
        { { P::outGain, 1.0f }, { P::stages, St::s8 }, { P::freq, 700.0f }, { P::depth, 1.6f }, { P::feedback, 0.2f }, { P::curRate, 0.15f }, { P::stereoPhase, 40.0f },
          { P::mix, 0.85f } } });

    // ======================================================================= Twin (1.2)
    v.push_back ({ "Twin Pedals", "Twin",
        "Two phasers in parallel, the second an octave up and sweeping the other way. Wide and busy.",
        { { P::twinMode, Tw::parallel }, { P::twinStages, St::s4 }, { P::twinOffset, 1.0f }, { P::twinDir, mirror }, { P::stages, St::s6 },
          { P::freq, 600.0f }, { P::depth, 3.0f }, { P::feedback, 0.45f }, { P::curRate, 0.3f }, { P::stereoPhase, 60.0f } } });
    v.push_back ({ "Stacked Twelve", "Twin",
        "A 4-stage pedal into a 12-stage studio phaser, in series: deep, dense notches that crawl.",
        { { P::outGain, 1.5f }, { P::twinMode, Tw::series }, { P::twinStages, St::s12 }, { P::twinOffset, 0.0f }, { P::twinDir, same },
          { P::stages, St::s4 }, { P::freq, 800.0f }, { P::depth, 2.8f }, { P::feedback, 0.35f }, { P::curRate, 0.15f }, { P::stereoPhase, 90.0f } } });
    v.push_back ({ "Crossing Lines", "Twin",
        "The twin mirrors the sweep, so the two sets of notches pass through each other twice a cycle.",
        { { P::twinMode, Tw::parallel }, { P::twinStages, St::s6 }, { P::twinOffset, 0.0f }, { P::twinDir, mirror }, { P::stages, St::s6 },
          { P::freq, 900.0f }, { P::depth, 4.0f }, { P::feedback, 0.55f }, { P::curShape, Sh::tri }, { P::curSync, on }, { P::curDiv, Div::bar1 },
          { P::stereoPhase, 0.0f } } });
    v.push_back ({ "Up and Down Vortex", "Twin",
        "Rise on one phaser, fall on the other: an endless sweep in both directions at once.",
        { { P::motion, Mo::rise }, { P::twinMode, Tw::parallel }, { P::twinStages, St::s8 }, { P::twinOffset, 0.0f }, { P::twinDir, mirror },
          { P::stages, St::s8 }, { P::freq, 900.0f }, { P::depth, 5.0f }, { P::feedback, 0.5f }, { P::curRate, 0.08f }, { P::keel, 90.0f } } });
    v.push_back ({ "Octave Choir", "Twin",
        "A tuned sweep doubled an octave higher. With resonance, it sings in two registers.",
        { { P::outGain, 2.0f }, { P::tuneOn, on }, { P::tuneScale, Sc::minPent }, { P::tuneGlide, 0.6f }, { P::twinMode, Tw::parallel },
          { P::twinStages, St::s8 }, { P::twinOffset, 1.0f }, { P::twinDir, same }, { P::stages, St::s8 }, { P::spread, 0.0f },
          { P::freq, 500.0f }, { P::depth, 2.5f }, { P::feedback, 0.82f }, { P::curRate, 0.2f } } });
    v.push_back ({ "Sub and Sky", "Twin",
        "One phaser low in the body, its twin two octaves up in the air. The middle stays clear.",
        { { P::twinMode, Tw::parallel }, { P::twinStages, St::s4 }, { P::twinOffset, 2.0f }, { P::twinDir, same }, { P::stages, St::s4 },
          { P::freq, 300.0f }, { P::depth, 2.0f }, { P::feedback, 0.5f }, { P::curRate, 0.25f }, { P::stereoPhase, 90.0f }, { P::keel, 60.0f } } });
    v.push_back ({ "Series Jet", "Twin",
        "Two resonant phasers in series, sweeping together: the classic jet, twice as deep.",
        { { P::outGain, 1.5f }, { P::twinMode, Tw::series }, { P::twinStages, St::s8 }, { P::twinOffset, 0.5f }, { P::twinDir, same },
          { P::stages, St::s8 }, { P::spread, 0.05f }, { P::freq, 1200.0f }, { P::depth, 4.0f }, { P::feedback, 0.7f },
          { P::curShape, Sh::tri }, { P::curRate, 0.12f }, { P::stereoPhase, 20.0f } } });

    // ======================================================================= Vintage (1.2: Wander)
    v.push_back ({ "Old Pedal", "Vintage",
        "A worn four-stage pedal: every part drifts a little on its own, so the sweep never quite repeats.",
        { { P::wander, 0.55f }, { P::wanderRate, 0.3f }, { P::character, Ch::classic }, { P::stages, St::s4 }, { P::freq, 700.0f },
          { P::depth, 3.0f }, { P::feedback, 0.4f }, { P::curRate, 0.5f }, { P::drive, 0.25f } } });
    v.push_back ({ "Tape Wobble Phase", "Vintage",
        "A standing phaser that wanders like old tape. Barely moving, never still.",
        { { P::wander, 0.8f }, { P::wanderRate, 0.6f }, { P::depth, 0.3f }, { P::freq, 1100.0f }, { P::stages, St::s8 },
          { P::feedback, 0.5f }, { P::curRate, 0.05f }, { P::stereoPhase, 0.0f } } });
    v.push_back ({ "Living Vibe", "Vintage",
        "The vibe character with aging parts: the throb drifts and breathes like the real pedal.",
        { { P::wander, 0.45f }, { P::wanderRate, 0.2f }, { P::character, Ch::vibe }, { P::stages, St::s4 }, { P::freq, 900.0f },
          { P::depth, 2.2f }, { P::feedback, 0.25f }, { P::curRate, 2.2f } } });
    v.push_back ({ "Dusty Studio", "Vintage",
        "A twelve-stage studio phaser on a rack that has seen some years. Slow, warm, alive.",
        { { P::wander, 0.35f }, { P::wanderRate, 0.12f }, { P::stages, St::s12 }, { P::freq, 800.0f }, { P::depth, 3.4f },
          { P::feedback, 0.45f }, { P::curRate, 0.08f }, { P::tone, -0.3f }, { P::drive, 0.3f }, { P::keel, 80.0f } } });
    v.push_back ({ "Drifting Twins", "Vintage",
        "Two old pedals side by side, each wandering its own way.",
        { { P::wander, 0.5f }, { P::wanderRate, 0.25f }, { P::twinMode, Tw::parallel }, { P::twinStages, St::s4 }, { P::twinOffset, 0.5f },
          { P::twinDir, same }, { P::stages, St::s4 }, { P::freq, 650.0f }, { P::depth, 2.6f }, { P::feedback, 0.5f }, { P::curRate, 0.35f } } });
    v.push_back ({ "Warped Steps", "Vintage",
        "The step pattern played on worn parts: every step lands a little differently.",
        { { P::wander, 0.6f }, { P::wanderRate, 0.5f }, { P::curShape, Sh::steps }, { P::curSync, on }, { P::curDiv, Div::d8 },
          { P::stepGlide, 0.3f }, { P::stages, St::s6 }, { P::freq, 900.0f }, { P::depth, 3.0f }, { P::feedback, 0.55f } } });

    // ======================================================================= Mix Tools (1.2: Duck, Crown)
    v.push_back ({ "Ducked Vocal Swirl", "Mix Tools",
        "The phaser steps back while the vocal sings and swirls into the gaps. Words stay clear.",
        { { P::duck, 0.85f }, { P::duckThresh, -30.0f }, { P::duckRelease, 0.4f }, { P::stages, St::s6 }, { P::freq, 1000.0f },
          { P::depth, 3.0f }, { P::feedback, 0.5f }, { P::curRate, 0.25f }, { P::keel, 120.0f }, { P::crown, 9000.0f } } });
    v.push_back ({ "Band Phaser", "Mix Tools",
        "Only the mids phase: the bass stays dry below Keel and the air stays dry above Crown.",
        { { P::keel, 200.0f }, { P::crown, 4000.0f }, { P::stages, St::s8 }, { P::freq, 900.0f }, { P::depth, 2.0f },
          { P::feedback, 0.5f }, { P::curRate, 0.3f } } });
    v.push_back ({ "Kick Ducks Phaser", "Mix Tools",
        "Send your kick to the Key input: the phaser on this track ducks under every kick and blooms after it.",
        { { P::keySource, fromKey }, { P::duck, 1.0f }, { P::duckThresh, -24.0f }, { P::duckRelease, 0.25f }, { P::stages, St::s8 },
          { P::freq, 900.0f }, { P::depth, 3.5f }, { P::feedback, 0.55f }, { P::curSync, on }, { P::curDiv, Div::bar1 }, { P::keel, 100.0f } } });
    v.push_back ({ "Clean Top Bus", "Mix Tools",
        "A gentle swirl for a whole mix: hats, cymbals and air stay exactly dry above 6 kHz.",
        { { P::crown, 6000.0f }, { P::keel, 140.0f }, { P::stages, St::s4 }, { P::freq, 700.0f }, { P::depth, 2.0f },
          { P::feedback, 0.25f }, { P::curRate, 0.12f }, { P::mix, 0.7f } } });
    v.push_back ({ "Lead Space Maker", "Mix Tools",
        "A deep phaser on a lead that ducks while it plays, so the tails fill the space between phrases.",
        { { P::duck, 0.7f }, { P::duckThresh, -20.0f }, { P::duckRelease, 0.8f }, { P::stages, St::s12 }, { P::freq, 1200.0f },
          { P::depth, 4.0f }, { P::feedback, 0.7f }, { P::curRate, 0.2f }, { P::stereoPhase, 120.0f } } });
    v.push_back ({ "Guitar Body Only", "Mix Tools",
        "Phases the guitar's body and leaves the pick attack and string sparkle untouched.",
        { { P::crown, 2500.0f }, { P::keel, 90.0f }, { P::character, Ch::classic }, { P::stages, St::s4 }, { P::freq, 500.0f },
          { P::depth, 2.4f }, { P::feedback, 0.45f }, { P::curRate, 0.6f } } });
    v.push_back ({ "Breathing Drum Bus", "Mix Tools",
        "The drums duck their own phaser on every hit, so the swirl breathes between the beats.",
        { { P::duck, 0.9f }, { P::duckThresh, -18.0f }, { P::duckRelease, 0.15f }, { P::twinMode, Tw::parallel }, { P::twinStages, St::s4 },
          { P::twinOffset, 1.0f }, { P::twinDir, mirror }, { P::stages, St::s6 }, { P::freq, 800.0f }, { P::depth, 3.0f }, { P::feedback, 0.5f },
          { P::curSync, on }, { P::curDiv, Div::d2 }, { P::keel, 110.0f }, { P::crown, 10000.0f } } });

    return v;
}
} // namespace

const std::vector<FactoryPreset>& factoryPresets()
{
    static const std::vector<FactoryPreset> presets = build();
    return presets;
}

} // namespace gyre
