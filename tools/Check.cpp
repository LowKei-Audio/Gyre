// gyre_check: headless verification of the real processor + editor.
//
//   gyre_check snapshot <out.png> [width] [view] [preset]
//        view: easy | easy-whirl | easy-anchor | easy-browser | core | motion | play | twin | mod | global
//   gyre_check presets     every factory preset as saved, with Whirl
//                            engaged and with all four macros at 100%: no
//                            NaN, no runaway level, no silence, tails that
//                            decay (as saved)
//   gyre_check state       save/restore round trip, undo, Whirl and Anchor,
//                            preset data integrity, randomizer safety
//   gyre_check static      clicks and static (Serato report, Nov 2026):
//                            every preset switch, Spin, A/B and project
//                            load while audio plays; every preset through a
//                            transport that jumps (loop wrap) and restarts
//                            over sound; Whirl and Anchor toggled over sound
//                            (or STRIKE hit); every knob and Morph jumped end to end
//   gyre_check play        1.1: Key input, Phase On, Strike, Tuned Sweep, Morph, MIDI
//                            and 1.0.1 projects
//   gyre_check host <Gyre.vst3>   hosts the built VST3: MIDI and sidechain get through
//   gyre_check static-pair <a> <b>
//                            diagnostic: one preset switch (not run by CI)
//
// Exits non-zero on any failure: CI treats that as a failed build.

#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <functional>

using namespace gyre;

namespace
{
void setParam (GyreProcessor& p, P param, float real)
{
    auto* prm = p.apvts.getParameter (def (param).id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (real));
}

struct Render
{
    float peak = 0.0f;
    double rmsDb = -200.0, dryDb = -200.0, tailDb = -200.0, earlyTailDb = -200.0;
    bool finite = true;
};

// 3 s of a chord-like test signal with a little noise, then `tailSeconds` of silence.
Render render (GyreProcessor& proc, double tailSeconds, std::function<void()> atOneSecond = {},
              std::function<void()> atTailStart = {})
{
    const double fs = 48000.0;
    const int block = 512;
    proc.prepareToPlay (fs, block);
    proc.reset();

    juce::MidiBuffer midi;
    const int signalLen = (int) (fs * 3.0), total = signalLen + (int) (fs * tailSeconds);
    juce::AudioBuffer<float> buf (2, block);
    juce::Random rng (1);
    double sumOut = 0.0, sumIn = 0.0, tail = 0.0, early = 0.0;
    Render r;

    for (int pos = 0; pos < total; pos += block)
    {
        if (atOneSecond && pos >= (int) fs && pos < (int) fs + block) atOneSecond();
        if (atTailStart && pos >= signalLen - block && pos < signalLen) atTailStart();
        for (int s = 0; s < block; ++s)
        {
            const int n = pos + s;
            float x = 0.0f;
            if (n < signalLen)
            {
                const float t = (float) n / (float) fs;
                // Plucked chord: re-triggers every half second so dynamics and gates have something to do.
                const float env = std::exp (-6.0f * std::fmod (t, 0.5f));
                x = env * 0.14f * (std::sin (6.2832f * 110.0f * t) + std::sin (6.2832f * 220.5f * t)
                                 + std::sin (6.2832f * 329.6f * t) + 0.5f * std::sin (6.2832f * 1318.0f * t))
                    + 0.01f * (rng.nextFloat() * 2.0f - 1.0f);
                sumIn += (double) x * x;
            }
            buf.setSample (0, s, x);
            buf.setSample (1, s, x);
        }
        proc.processBlock (buf, midi);
        for (int s = 0; s < block; ++s)
        {
            const float l = buf.getSample (0, s), rr = buf.getSample (1, s);
            r.finite = r.finite && std::isfinite (l) && std::isfinite (rr);
            r.peak = std::max ({ r.peak, std::abs (l), std::abs (rr) });
            const double e = 0.5 * ((double) l * l + (double) rr * rr);
            const int n = pos + s;
            if (n < signalLen) sumOut += e;
            if (n >= total - (int) fs) tail += e;
            if (n >= signalLen && n < signalLen + (int) fs) early += e;
        }
    }
    const auto db = [] (double ms) { return 10.0 * std::log10 (ms + 1e-20); };
    r.rmsDb = db (sumOut / (fs * 3.0));
    r.dryDb = db (sumIn / (fs * 3.0));
    r.tailDb = db (tail / fs);
    r.earlyTailDb = db (early / fs);
    return r;
}

juce::String judge (const Render& r, bool checkTail, double quietDb = 14.0)
{
    if (! r.finite)                 return "NaN/Inf";
    if (r.peak > 0.97f)             return "over ceiling";   // limiter must hold -0.3 dBFS
    if (r.rmsDb < r.dryDb - quietDb) return "too quiet";
    if (r.rmsDb > r.dryDb + 8.0)    return "too loud";
    if (checkTail && r.tailDb > -70.0 && (r.tailDb > r.earlyTailDb - 20.0 || r.tailDb > r.rmsDb - 30.0))
        return "tail does not decay";
    return {};
}

int checkPresets()
{
    GyreProcessor proc;
    int failures = 0;
    const auto& entries = proc.presets.getEntries();
    std::printf ("%-20s %-16s %8s %8s %8s %8s  %s\n", "preset", "category", "dry dB", "saved", "whirl", "macros", "result");

    for (int i = 0; i < entries.size(); ++i)
    {
        if (entries[i].factoryIndex < 0) continue;

        proc.presets.load (i);
        const auto normal = render (proc, 3.0);

        // Whirl engaged after a second of audio, the way it is played.
        proc.presets.load (i);
        const auto whirled = render (proc, 2.0, [&] { setParam (proc, P::whirl, 1.0f); });
        setParam (proc, P::whirl, 0.0f);

        proc.presets.load (i);
        for (auto m : { P::macro1, P::macro2, P::macro3, P::macro4 }) setParam (proc, m, 1.0f);
        const auto macros = render (proc, 2.0);

        juce::String problem = judge (normal, true);
        if (problem.isEmpty()) { problem = judge (whirled, false); if (problem.isNotEmpty()) problem = "whirl: " + problem; }
        if (problem.isEmpty()) { problem = judge (macros, false);    if (problem.isNotEmpty()) problem = "macros: " + problem; }

        std::printf ("%-20s %-16s %8.1f %8.1f %8.1f %8.1f  %s\n", entries[i].name.toRawUTF8(), entries[i].category.toRawUTF8(),
                     normal.dryDb, normal.rmsDb, whirled.rmsDb, macros.rmsDb,
                     problem.isEmpty() ? "ok" : ("FAIL: " + problem).toRawUTF8());
        failures += problem.isNotEmpty() ? 1 : 0;
    }
    std::printf ("%d preset(s) failed\n", failures);
    return failures == 0 ? 0 : 1;
}

int fail (const char* what) { std::printf ("FAIL: %s\n", what); return 1; }

int checkState()
{
    int failures = 0;

    // The editor reopens at the size saved with the project.
    {
        GyreProcessor a;
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (a.createEditor());
            ed->setSize (1500, 950);
        }
        juce::MemoryBlock mb;
        a.getStateInformation (mb);
        GyreProcessor b;
        b.setStateInformation (mb.getData(), (int) mb.getSize());
        std::unique_ptr<juce::AudioProcessorEditor> ed (b.createEditor());
        if (ed->getWidth() != 1500) failures += fail ("editor reopens at the saved size");
        else std::printf ("editor reopens at the saved size: ok\n");
    }
    std::printf ("factory presets: %d\n", (int) factoryPresets().size());

    // Preset data integrity: unique names, valid routes, matrix fits.
    {
        GyreProcessor proc;
        juce::StringArray names;
        for (const auto& fp : factoryPresets())
        {
            if (names.contains (fp.name)) { std::printf ("  duplicate preset name %s\n", fp.name); ++failures; }
            names.add (fp.name);
            for (const auto& r : fp.routes) if (! def (r.dst).modulatable) { std::printf ("  unmodulatable route in %s\n", fp.name); ++failures; }
            auto t = proc.presets.buildFactoryPatch (fp);
            auto m = t.getChildWithName (GyreProcessor::kMatrixType);
            int used = 0;
            for (int s = 0; s < m.getNumChildren(); ++s) used += (int) m.getChild (s).getProperty ("src") != 0 ? 1 : 0;
            if (m.getNumChildren() != kMatrixSlots) { std::printf ("  matrix size wrong in %s\n", fp.name); ++failures; }
            std::array<float, kNumParams> vals {};
            for (int i = 0; i < kNumParams; ++i) vals[(size_t) i] = def (i).def;
            for (const auto& [p, val] : fp.values) vals[(size_t) idx (p)] = val;
            if (fp.macroKit && macroKit (vals).size() + fp.routes.size() > (size_t) kMatrixSlots)
            { std::printf ("  too many routes in %s\n", fp.name); ++failures; }
            for (const auto& [p, val] : fp.values)
            {
                const auto& d = def (p);
                if (val < d.min - 1e-4f || val > d.max + 1e-4f) { std::printf ("  %s out of range in %s\n", d.id, fp.name); ++failures; }
            }
            (void) used;
        }
        std::printf ("preset integrity: %s\n", failures == 0 ? "ok" : "FAILED");
    }

    // Round trip: load a preset, tweak, save, restore into a fresh instance.
    {
        GyreProcessor a;
        a.presets.load (8);
        setParam (a, P::depth, 4.25f);
        setParam (a, P::character, 3.0f);
        setParam (a, stepParam (5), 0.33f);
        a.addRoute (Src::lfo2, idx (P::feedback), -0.4f);

        juce::MemoryBlock mb;
        a.getStateInformation (mb);
        GyreProcessor b;
        b.setStateInformation (mb.getData(), (int) mb.getSize());

        if (std::abs (b.apvts.getRawParameterValue ("depth")->load() - 4.25f) > 0.01f) failures += fail ("param round trip");
        if (std::abs (b.apvts.getRawParameterValue ("character")->load() - 3.0f) > 0.01f) failures += fail ("choice round trip");
        if (std::abs (b.apvts.getRawParameterValue ("step6")->load() - 0.33f) > 0.01f) failures += fail ("step round trip");
        bool found = false;
        for (int slot : b.routesTo (idx (P::feedback)))
        {
            const auto s = b.getSlot (slot);
            found = found || (s.src == Src::lfo2 && std::abs (s.amount + 0.4f) < 1e-4f);
        }
        if (! found) failures += fail ("matrix round trip");
        // Save -> load -> save must be byte-identical (hosts compare states).
        juce::MemoryBlock mb2;
        b.getStateInformation (mb2);
        if (mb != mb2) failures += fail ("state is not reload-stable");
        std::printf ("state round trip: done\n");
    }

    // Whirl and a macro actually move the audio-side values.
    {
        GyreProcessor p;
        p.presets.load (0);
        juce::AudioBuffer<float> buf (2, 256);
        buf.clear();
        juce::MidiBuffer midi;
        p.prepareToPlay (48000.0, 256);
        p.processBlock (buf, midi);
        const float fb0 = p.effectiveValue (P::feedback);
        const float speed0 = p.uiSpeed.load();
        setParam (p, P::whirlTime, 0.05f);
        setParam (p, P::whirl, 1.0f);
        for (int k = 0; k < 20; ++k) p.processBlock (buf, midi);
        if (p.effectiveValue (P::feedback) <= fb0 + 0.1f) failures += fail ("whirl pushes the feedback");
        if (p.uiSpeed.load() < speed0 * 8.0f) failures += fail ("whirl spins the current up");
        setParam (p, P::whirl, 0.0f);
        for (int k = 0; k < 200; ++k) p.processBlock (buf, midi);
        if (std::abs (p.effectiveValue (P::feedback) - fb0) > 1e-3f) failures += fail ("whirl coasts back down");
        if (std::abs (p.uiSpeed.load() - speed0) > 1e-3f) failures += fail ("whirl returns to the set speed");
        setParam (p, P::macro1, 1.0f);
        for (int k = 0; k < 20; ++k) p.processBlock (buf, midi);   // knobs glide over ~30 ms (1.1)
        if (p.effectiveValue (P::feedback) <= fb0 + 0.2f) failures += fail ("macro 1 raises the feedback");
        std::printf ("whirl and macros: done\n");
    }

    // Anchor: the sweep stands still while it is down, and moves again after.
    {
        GyreProcessor p;
        p.presets.load (0);
        setParam (p, P::curRate, 2.0f);
        juce::AudioBuffer<float> buf (2, 256);
        buf.clear();
        juce::MidiBuffer midi;
        p.prepareToPlay (48000.0, 256);
        for (int k = 0; k < 10; ++k) p.processBlock (buf, midi);
        setParam (p, P::anchor, 1.0f);
        p.processBlock (buf, midi);
        const float held = p.uiCurrent.load();
        for (int k = 0; k < 40; ++k) p.processBlock (buf, midi);
        if (std::abs (p.uiCurrent.load() - held) > 1e-4f) failures += fail ("anchor holds the sweep");
        setParam (p, P::anchor, 0.0f);
        for (int k = 0; k < 10; ++k) p.processBlock (buf, midi);
        if (std::abs (p.uiCurrent.load() - held) < 1e-3f) failures += fail ("anchor releases the sweep");
        std::printf ("anchor: done\n");
    }

    // Undo restores a parameter change and a matrix edit.
    {
        GyreProcessor p;
        p.undo.clearUndoHistory();
        p.undo.beginNewTransaction ("route");
        p.addRoute (Src::drift, idx (P::freq), 0.3f);
        p.undo.beginNewTransaction();
        p.undo.undo();
        if (! p.routesTo (idx (P::freq)).isEmpty()) failures += fail ("undo matrix edit");
        std::printf ("undo: done\n");
    }

    // Randomizer: always produces a safe patch.
    {
        GyreProcessor p;
        int bad = 0;
        for (std::uint32_t s = 1; s <= 25; ++s)
        {
            p.presets.randomize (s);
            const auto r = render (p, 1.0);
            const auto problem = judge (r, false);
            if (problem.isNotEmpty()) { std::printf ("  random seed %u: %s\n", s, problem.toRawUTF8()); ++bad; }
        }
        failures += bad;
        std::printf ("randomizer (25 seeds): %s\n", bad == 0 ? "ok" : "FAILED");
    }

    // Clear on Stop (1.0.1) is a setting, not part of a sound: presets, Spin and A/B
    // keep it, and a project restores it.
    {
        GyreProcessor p;
        auto on = [&] (GyreProcessor& q) { return q.apvts.getRawParameterValue ("clear_stop")->load() > 0.5f; };
        setParam (p, P::clearStop, 1.0f);
        int bad = 0;
        p.presets.load (3);        if (! on (p)) { std::printf ("  preset load turned Clear on Stop off\n"); ++bad; }
        p.presets.randomize (7);   if (! on (p)) { std::printf ("  Spin turned Clear on Stop off\n"); ++bad; }
        p.presets.selectSlot (1);  if (! on (p)) { std::printf ("  A/B turned Clear on Stop off\n"); ++bad; }
        p.presets.selectSlot (0);  if (! on (p)) { std::printf ("  A/B back turned Clear on Stop off\n"); ++bad; }
        juce::MemoryBlock mb;
        p.getStateInformation (mb);
        GyreProcessor q;
        q.setStateInformation (mb.getData(), (int) mb.getSize());
        if (! on (q)) { std::printf ("  a project did not restore Clear on Stop\n"); ++bad; }
        setParam (p, P::clearStop, 0.0f);
        p.getStateInformation (mb);
        q.setStateInformation (mb.getData(), (int) mb.getSize());
        if (on (q)) { std::printf ("  a project did not restore Clear on Stop off\n"); ++bad; }

        // A 1.0.0 project (no Clear on Stop) opens with it off, even into an instance where it was on.
        {
            GyreProcessor old;
            juce::MemoryBlock omb;
            old.getStateInformation (omb);
            auto xml = juce::AudioProcessor::getXmlFromBinary (omb.getData(), (int) omb.getSize());
            std::function<bool (juce::XmlElement&)> strip = [&] (juce::XmlElement& x)
            {
                for (auto* e = x.getFirstChildElement(); e != nullptr; e = e->getNextElement())
                    if (e->getStringAttribute ("id") == "clear_stop") { x.removeChildElement (e, true); return true; }
                    else if (strip (*e)) return true;
                return false;
            };
            const bool removed = strip (*xml);
            juce::MemoryBlock legacy;
            juce::AudioProcessor::copyXmlToBinary (*xml, legacy);
            GyreProcessor r;
            setParam (r, P::clearStop, 1.0f);
            r.setStateInformation (legacy.getData(), (int) legacy.getSize());
            if (! removed || on (r)) { std::printf ("  a 1.0.0 project did not open with Clear on Stop off\n"); ++bad; }
        }
        failures += bad;
        std::printf ("Clear on Stop kept by presets, Spin and A/B, restored by projects: %s\n", bad == 0 ? "ok" : "FAILED");
    }

    std::printf ("%d state check(s) failed\n", failures);
    return failures == 0 ? 0 : 1;
}

int snapshot (const juce::String& path, int width, const juce::String& view, int presetIndex)
{
    GyreProcessor proc;
    proc.prepareToPlay (48000.0, 512);
    if (presetIndex >= 0) proc.presets.load (presetIndex);
    if (view.endsWith ("whirl"))  setParam (proc, P::whirl, 1.0f);
    if (view.endsWith ("anchor")) setParam (proc, P::anchor, 1.0f);

    // Run some audio so meters, the response ring and modulation have live values.
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    for (int b = 0; b < 90; ++b)
    {
        for (int i = 0; i < 512; ++i)
        {
            const float t = (float) (b * 512 + i) / 48000.0f;
            const float env = std::exp (-5.0f * std::fmod (t, 0.5f));
            const float x = env * (0.25f * std::sin (6.2832f * 110.0f * t) + 0.15f * std::sin (6.2832f * 330.0f * t));
            buf.setSample (0, i, x);
            buf.setSample (1, i, x);
        }
        proc.processBlock (buf, midi);
    }

    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    auto* editor = dynamic_cast<GyreEditor*> (ed.get());
    auto& content = editor->getContent();
    if (view.startsWith ("easy")) content.setView (false);
    else if (view == "core") content.showProPage (0);
    else if (view == "motion") content.showProPage (1);
    else if (view == "play") content.showProPage (2);
    else if (view == "twin") content.showProPage (3);
    else if (view == "mod") content.showProPage (4);
    else if (view == "global") content.showProPage (5);
    if (view == "easy-browser") content.showBrowser (true);
    for (int k = 0; k < 4; ++k) content.tick();

    editor->setSize (width, width * GyreEditor::kDesignH / GyreEditor::kDesignW);
    auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);

    juce::File out (path);
    out.deleteFile();
    juce::FileOutputStream stream (out);
    juce::PNGImageFormat png;
    const bool ok = stream.openedOk() && png.writeImageToStream (image, stream);
    std::printf ("%s %s (%dx%d)\n", ok ? "wrote" : "FAILED", path.toRawUTF8(), image.getWidth(), image.getHeight());
    return ok ? 0 : 1;
}

// ---------------------------------------------------------------------------
// Static / clicks (Serato report, Nov 2026; same method as Starfire 1.0.4).
// Metric: the sharpest sample-to-sample bend of the output (|second difference|)
// near an event, relative to what the sound does on its own. A held soft tone
// gives ~1; an audible click is well above 2.

// A host transport the test drives block by block.
struct TestPlayHead : juce::AudioPlayHead
{
    double ppq = 0.0, bpm = 120.0;
    bool playing = false;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i;
        i.setBpm (bpm);
        i.setIsPlaying (playing);
        i.setPpqPosition (ppq);
        return i;
    }
};

// Soft 3-harmonic tone (no sharp edges of its own) with a short fade-in.
struct SoftTone
{
    double ph = 0.0;
    long n = 0;
    void fill (juce::AudioBuffer<float>& b)
    {
        for (int i = 0; i < b.getNumSamples(); ++i, ++n)
        {
            const float v = 0.35f * (float) (std::sin (ph) + 0.4 * std::sin (2 * ph) + 0.2 * std::sin (3 * ph))
                          * (float) std::min (1.0, (double) n / 240.0);
            ph += 2.0 * juce::MathConstants<double>::pi * 233.08 / 48000.0;
            b.setSample (0, i, v);
            b.setSample (1, i, v);
        }
    }
};

struct Recorder
{
    std::vector<float> l, r;
    void add (const juce::AudioBuffer<float>& b)
    {
        l.insert (l.end(), b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
        r.insert (r.end(), b.getReadPointer (1), b.getReadPointer (1) + b.getNumSamples());
    }
    std::vector<float> bend() const
    {
        std::vector<float> d (l.size(), 0.0f);
        for (size_t i = 2; i < l.size(); ++i)
            d[i] = std::max (std::abs (l[i] - 2 * l[i - 1] + l[i - 2]), std::abs (r[i] - 2 * r[i - 1] + r[i - 2]));
        return d;
    }
};

float sharpest (const std::vector<float>& d, int a, int b)
{
    a = std::max (a, 2); b = std::min (b, (int) d.size());
    return a < b ? *std::max_element (d.begin() + a, d.begin() + b) : 0.0f;
}

bool verboseStatic() { return std::getenv ("GYRE_VERBOSE") != nullptr; }

// Sharpest moment a patch makes on its own: rendered alone from a fresh plugin for
// 1.5 s, measured after the first 0.3 s (its own start-up is not a switch).
float soloSharpness (const juce::ValueTree& patch)
{
    GyreProcessor proc;
    TestPlayHead head;
    head.playing = true;
    proc.setPlayHead (&head);
    const int block = 512, n = 144 * block;
    proc.prepareToPlay (48000.0, block);
    proc.applyPatchState (patch.createCopy(), true);
    SoftTone tone;
    Recorder rec;
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buf (2, block);
    for (int done = 0; done < n; done += block)
    {
        tone.fill (buf);
        proc.processBlock (buf, midi);
        rec.add (buf);
        head.ppq += block * head.bpm / 60.0 / 48000.0;
    }
    const auto d = rec.bend();
    return sharpest (d, 28 * block, n);
}

// Sound changes while audio plays. Each switch is watched for 250 ms (the fade out,
// the swap, the fade in and the 150 ms the detectors settle) and compared with the
// sharpest moment either sound makes on its own (rendered alone from a fresh plugin,
// and in this run: the old sound's last second, the new one from 0.5 s on) and with
// the dry input itself, which the switch passes through at the swap. A switch must
// never be sharper than that.
int checkSoundChanges (float& worstOut)
{
    GyreProcessor proc;
    TestPlayHead head;
    proc.setPlayHead (&head);
    const int block = 512, segment = 144 * block;   // ~1.5 s per sound
    proc.prepareToPlay (48000.0, block);
    SoftTone tone;
    Recorder rec;
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buf (2, block);
    auto play = [&] (int samples)
    {
        for (int done = 0; done < samples; done += block)
        {
            tone.fill (buf);
            proc.processBlock (buf, midi);
            rec.add (buf);
            head.ppq += block * head.bpm / 60.0 / 48000.0;
        }
    };

    struct Change { int at; juce::String name; juce::ValueTree from, to; };
    std::vector<Change> changes;
    auto change = [&] (const juce::String& name, const std::function<void()>& f)
    {
        Change c { (int) rec.l.size(), name, proc.getPatchState(), {} };
        f();
        c.to = proc.getPatchState();
        changes.push_back (c);
        play (segment);
    };

    head.playing = true;
    const auto& entries = proc.presets.getEntries();
    proc.presets.load (0);
    play (segment);
    for (int i = 1; i < entries.size(); ++i)
        if (entries[i].factoryIndex >= 0)
            change ("preset " + entries[i].name, [&] { proc.presets.load (i); });
    for (std::uint32_t s = 1; s <= 6; ++s)
        change ("Spin " + juce::String ((int) s), [&] { proc.presets.randomize (s * 101); });
    proc.presets.load (3);
    play (segment);
    proc.presets.copyActiveToOther();
    proc.presets.selectSlot (1);
    change ("Spin into B", [&] { proc.presets.randomize (77); });
    change ("A/B to A", [&] { proc.presets.selectSlot (0); });
    change ("A/B to B", [&] { proc.presets.selectSlot (1); });
    {
        GyreProcessor other;   // a project saved with another preset, loaded while playing
        other.presets.load (entries.size() / 2);
        juce::MemoryBlock mb;
        other.getStateInformation (mb);
        change ("project load", [&] { proc.setStateInformation (mb.getData(), (int) mb.getSize()); });
    }

    // The dry input itself: the switch passes it through at the swap, which is never a click.
    float toneSharpness = 0.0f;
    {
        SoftTone t2;
        juce::AudioBuffer<float> b2 (2, 48000);
        t2.fill (b2);
        Recorder r2;
        r2.add (b2);
        const auto d2 = r2.bend();
        toneSharpness = sharpest (d2, 480, 48000);
    }

    const auto d = rec.bend();
    int fails = 0;
    float worst = 0.0f;
    for (const auto& c : changes)
    {
        const float ref = std::max ({ toneSharpness, soloSharpness (c.from), soloSharpness (c.to),
                                      sharpest (d, c.at - 96 * block, c.at - block),
                                      sharpest (d, c.at + 48 * block, c.at + segment - block) }) + 1.0e-6f;
        const auto it = std::max_element (d.begin() + c.at - 16, d.begin() + c.at + 24 * block);
        const float ratio = *it / ref;
        worst = std::max (worst, ratio);
        const bool bad = ratio >= 1.25f;
        fails += bad ? 1 : 0;
        if (bad || verboseStatic())
            std::printf ("  %-4s %-40s %6.2f  (%.1f ms)\n", bad ? "FAIL" : "ok", c.name.toRawUTF8(), ratio,
                         (double) (it - d.begin() - c.at) / 48.0);
        // Diagnostic: VX_DUMP=<file> VX_DUMP_AT=<change name> writes that change's left
        // channel (raw float32, from 0.3 s before it) for plotting.
        if (const char* at = std::getenv ("VX_DUMP_AT"))
            if (c.name == juce::String (at))
                if (auto* f = std::fopen (std::getenv ("VX_DUMP"), "wb"))
                {
                    std::fwrite (rec.l.data() + c.at - 14400, sizeof (float), 14400 + (size_t) segment, f);
                    std::fclose (f);
                }
    }
    std::printf ("sound changes: %d of %d clicked, worst %.2f (limit 1.25)\n", fails, (int) changes.size(), worst);
    worstOut = worst;
    return fails;
}

// One preset through a transport that jumps back while playing, as a loop wrap does.
// The jump (2.37 beats) is deliberately off the grid of every synced division, so
// a synced LFO or slosh lands somewhere new (a whole-bar loop would hide that for
// divisions of a bar or less, but a 1-beat loop in Serato against a 1-bar LFO
// would not). With `gap`, the host also reports "stopped" for the block before
// the jump, as a restart over sound does.
// Returns the sharpest bend near the jump relative to a control render of the same
// preset without the jump (same moment), so a preset's own evolving texture (random
// currents, steps) is not mistaken for a loop click.
std::vector<float> loopRender (int presetIndex, bool jump, bool gap, int at, int total)
{
    GyreProcessor proc;
    TestPlayHead head;
    proc.setPlayHead (&head);
    const int block = 512;
    proc.prepareToPlay (48000.0, block);
    proc.presets.load (presetIndex);
    SoftTone tone;
    Recorder rec;
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buf (2, block);
    head.ppq = 8.0;
    for (int pos = 0; pos < total; pos += block)
    {
        if (jump && pos == at) head.ppq -= 2.37;
        head.playing = ! (gap && pos == at - block);
        tone.fill (buf);
        proc.processBlock (buf, midi);
        rec.add (buf);
        head.ppq += block * 2.0 / 48000.0;
    }
    return rec.bend();
}

float loopSpike (int presetIndex, bool gap)
{
    const int block = 512, at = 96 * block, total = at + 64 * block;
    const auto d = loopRender (presetIndex, true, gap, at, total);
    const auto c = loopRender (presetIndex, false, false, at, total);
    std::vector<float> ref (c.begin() + at / 3, c.begin() + at - 4800);
    std::sort (ref.begin(), ref.end());
    const float floorRef = ref[(size_t) (0.999 * (double) (ref.size() - 1))];
    const float control = std::max (floorRef, sharpest (c, at - block - 16, at + 2400)) + 1.0e-6f;
    return sharpest (d, at - block - 16, at + 2400) / control;
}

// A performance button switched on and off over sound, compared with the sound itself
// once settled in each state (a press must not be sharper than either settled state).
// Whirl Time is set to 0.5 s so the full spin is reached and measured, and the ramp
// is at its steepest.
float toggleSpike (int presetIndex, P button)
{
    GyreProcessor proc;
    TestPlayHead head;
    head.playing = true;
    proc.setPlayHead (&head);
    const int block = 512, seg = 256 * block;   // ~2.7 s per state
    proc.prepareToPlay (48000.0, block);
    proc.presets.load (presetIndex);
    setParam (proc, P::whirlTime, 0.5f);
    SoftTone tone;
    Recorder rec;
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buf (2, block);
    std::vector<int> at;
    for (int k = 0; k < 5; ++k)
    {
        if (k > 0) { at.push_back ((int) rec.l.size()); setParam (proc, button, k % 2 == 1 ? 1.0f : 0.0f); }
        for (int done = 0; done < seg; done += block)
        {
            tone.fill (buf);
            proc.processBlock (buf, midi);
            rec.add (buf);
            head.ppq += block * 2.0 / 48000.0;
        }
    }
    // Diagnostic: VX_DUMP=<file> VX_DUMP_TOGGLE=<preset index>anchor|whirl writes the whole render
    // (left channel, raw float32; toggles every 256 blocks).
    if (const char* which = std::getenv ("VX_DUMP_TOGGLE"))
        if (juce::String (which) == juce::String (presetIndex) + (button == P::anchor ? "anchor" : "whirl"))
            if (auto* f = std::fopen (std::getenv ("VX_DUMP"), "wb"))
            {
                std::fwrite (rec.l.data(), sizeof (float), rec.l.size(), f);
                std::fclose (f);
            }
    const auto d = rec.bend();
    float worst = 0.0f;
    for (size_t k = 0; k < at.size(); ++k)
    {
        const int a = at[k];
        // A Strike sets the sweep moving, and a fast sweep is sharper than one at rest: that is
        // the sound. So the hit itself (60 ms) is compared with the sweep it starts as well.
        const bool hit = button == P::strikePad;
        const int from = a + (hit ? 6 : 64) * block, watch = (hit ? 6 : 64) * block;
        const float ref = std::max (sharpest (d, a - seg + 64 * block, a - block), sharpest (d, from, a + seg - block)) + 1.0e-6f;
        const auto it = std::max_element (d.begin() + a - 16, d.begin() + a + watch);
        const float r = *it / ref;
        worst = std::max (worst, r);
        if (std::getenv ("VX_TOGGLE_DETAIL") != nullptr && r >= 1.25f)   // detail from 1.25 up
            std::printf ("    preset %d %s %s: %.2f at %.1f ms\n", presetIndex, def (button).label,
                         k % 2 == 0 ? "on" : "off", r, (double) (it - d.begin() - a) / 48.0);
    }
    return worst;
}

constexpr float kToggleLimit = 1.5f;

// How long a sound change takes, from the preset load until the new sound is fully
// in (fade to dry, hold, swap, fade in). README promises about 50 ms.
int checkChangeTime()
{
    GyreProcessor proc;
    TestPlayHead head;
    head.playing = true;
    proc.setPlayHead (&head);
    const int block = 64;   // a small host block, so the time is measured finely
    proc.prepareToPlay (48000.0, block);
    proc.presets.load (1);
    SoftTone tone;
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buf (2, block);
    for (int b = 0; b < 200; ++b) { tone.fill (buf); proc.processBlock (buf, midi); }
    proc.presets.load (5);
    int samples = 0;
    bool started = false;
    for (int b = 0; b < 400; ++b)
    {
        tone.fill (buf);
        proc.processBlock (buf, midi);
        samples += block;
        started = started || proc.getSoundTransition() > 0.0f;
        if (started && proc.getSoundTransition() == 0.0f) break;
    }
    const double ms = samples / 48.0;
    std::printf ("sound change time: %.1f ms from load to fully in (limit 64)\n", ms);
    // (1.0.1) A clear over sound (Kill, Clear on Stop): fade to dry, clear, back in over
    // 60 ms. README and the release notes promise about 80 ms.
    for (int b = 0; b < 200; ++b) { tone.fill (buf); proc.processBlock (buf, midi); }
    proc.requestKill();
    int clearSamples = 0;
    bool clearStarted = false;
    for (int b = 0; b < 400; ++b)
    {
        tone.fill (buf);
        proc.processBlock (buf, midi);
        clearSamples += block;
        clearStarted = clearStarted || proc.getSoundTransition() > 0.0f;
        if (clearStarted && proc.getSoundTransition() == 0.0f) break;
    }
    const double clearMs = clearSamples / 48.0;
    std::printf ("clear time: %.1f ms from Kill to fully back in (limit 96)\n", clearMs);
    return started && ms <= 64.0 && clearStarted && clearMs <= 96.0 ? 0 : 1;
}

// (1.0.1) Host resets and Kill over sound. Hosts call reset() on stop, seek and loop
// restarts (VST3 setProcessing, CLAP reset), often while the tails ring; 1.0.0
// cleared every buffer there, a hard cut heard as static. Events:
//   0 host reset (Clear on Stop off: the tails ring on)
//   1 Kill
//   2 host reset with Clear on Stop (fade to dry, clear, fade back in)
//   3 transport stop with Clear on Stop and no reset (hosts that never call it)
// The event is compared with the same preset settled before it and after it, and
// with the plain input: a clear passes the dry tone through for a moment, and a
// dry signal is never a click (a dark preset can be gentler than its own input).
constexpr float kResetLimit = 1.25f;
const char* const kResetNames[] = { "host reset", "Kill", "reset + Clear on Stop", "stop + Clear on Stop" };

float plainToneSharpness()
{
    SoftTone t;
    juce::AudioBuffer<float> b (2, 48000);
    t.fill (b);
    Recorder r;
    r.add (b);
    return sharpest (r.bend(), 480, 48000);
}

std::vector<float> resetRender (int presetIndex, int kind);

// The event's sharpest bend relative to the preset's own sound: settled before and
// after the event, and the same moment of a control render with no event at all (a
// preset's evolving texture, such as Choir in a Jar, can be sharper there than in
// the second before). A host reset with Clear on Stop off changes nothing: 1.00.
float resetSpike (int presetIndex, int kind, float toneSharpness)
{
    const int block = 512, at = 192 * block, post = 192 * block;
    const auto d = resetRender (presetIndex, kind);
    const auto c = resetRender (presetIndex, -1);
    const float own = std::max ({ sharpest (d, at - at / 2, at - block),           // the sound before
                                  sharpest (d, at + 24 * block, at + post - block), // and settled after
                                  sharpest (c, at - 16, at + 24 * block) });        // and with no event
    const float m = sharpest (d, at - 16, at + 24 * block);
    return std::min (m / (own + 1.0e-6f), m / std::max (1.0e-6f, toneSharpness));
}

std::vector<float> resetRender (int presetIndex, int kind)
{
    GyreProcessor proc;
    TestPlayHead head;
    head.playing = true;
    proc.setPlayHead (&head);
    const int block = 512, pre = 192 * block, post = 192 * block;   // 2 s each side
    proc.presets.load (presetIndex);
    proc.prepareToPlay (48000.0, block);
    if (kind >= 2)
        if (auto* cs = proc.apvts.getParameter ("clear_stop")) cs->setValueNotifyingHost (1.0f);
    SoftTone tone;
    Recorder rec;
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buf (2, block);
    for (int pos = 0; pos < pre + post; pos += block)
    {
        if (pos == pre)
        {
            if (kind == 0 || kind == 2) proc.reset();
            if (kind == 1) proc.requestKill();
            if (kind == 3) head.playing = false;   // kind -1: no event (control render)
        }
        tone.fill (buf);
        proc.processBlock (buf, midi);
        rec.add (buf);
        if (head.playing) head.ppq += block * 2.0 / 48000.0;
    }
    if (const char* f = std::getenv ("GY_RESET_DUMP"))
        if (auto* fp = std::fopen ((juce::String (f) + juce::String (kind) + ".raw").toRawUTF8(), "wb"))
        { std::fwrite (rec.l.data(), sizeof (float), rec.l.size(), fp); std::fclose (fp); }
    return rec.bend();
}

int checkResets()
{
    GyreProcessor probe;
    const auto& entries = probe.presets.getEntries();
    const float tone = plainToneSharpness();
    float worst[4] = {};
    int fails = 0, presets = 0;
    for (int i = 0; i < entries.size(); ++i)
    {
        if (entries[i].factoryIndex < 0) continue;
        ++presets;
        float r[4];
        bool bad = false;
        for (int k = 0; k < 4; ++k)
        {
            r[k] = resetSpike (i, k, tone);
            worst[k] = std::max (worst[k], r[k]);
            bad = bad || ! (r[k] < kResetLimit);   // NaN fails too
        }
        fails += bad ? 1 : 0;
        if (bad || verboseStatic())
            std::printf ("  %-4s %-22s reset %6.2f  Kill %6.2f  reset+clear %6.2f  stop+clear %6.2f\n",
                         bad ? "FAIL" : "ok", entries[i].name.toRawUTF8(), r[0], r[1], r[2], r[3]);
    }
    std::printf ("host reset / Kill: %d of %d presets clicked, worst", fails, presets);
    for (int k = 0; k < 4; ++k) std::printf ("%s %s %.2f", k ? "," : "", kResetNames[k], worst[k]);
    std::printf (" (limit %.2f)\n", kResetLimit);
    return fails;
}

// ---------------------------------------------------------------------------
// 1.1: Tuned Sweep, Strike, the Key input, Phase On, MIDI, Morph and project compatibility.

// Runs `seconds` of a generator through the plugin: fill (sample index, L, R, keyL, keyR).
using Fill = std::function<void (long, float&, float&, float&, float&)>;
Recorder runPlugin (GyreProcessor& proc, double seconds, const Fill& fill, const std::function<void (int, juce::MidiBuffer&)>& perBlock = {},
                    juce::AudioPlayHead* head = nullptr)
{
    proc.setPlayHead (head);
    Recorder rec;
    const int block = 256, chans = std::max (proc.getTotalNumInputChannels(), proc.getTotalNumOutputChannels());
    juce::AudioBuffer<float> buf (chans, block);
    long n = 0;
    for (int b = 0; b < (int) (seconds * 48000.0 / block); ++b)
    {
        for (int i = 0; i < block; ++i, ++n)
        {
            float x[4] {};
            fill (n, x[0], x[1], x[2], x[3]);
            for (int c = 0; c < chans; ++c) buf.setSample (c, i, x[std::min (c, 3)]);
        }
        juce::MidiBuffer midi;
        if (perBlock) perBlock (b, midi);
        proc.processBlock (buf, midi);
        rec.add (buf);
    }
    return rec;
}

float toneAt (long n, double hz, float amp) { return amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * (double) n / 48000.0); }
float kickAt (long n) { const double t = std::fmod ((double) n / 48000.0, 0.5); return (float) (0.8 * std::exp (-t / 0.05) * std::sin (6.2832 * 55.0 * t)); }

bool setKeyBus (GyreProcessor& p, juce::AudioChannelSet set)
{
    auto l = p.getBusesLayout();
    l.inputBuses.getReference (1) = set;
    return p.setBusesLayout (l);
}

// bench: real-time cost of 20 s of stereo noise at 48 kHz / 256, 1.1 setups against the 1.2 ones.
int bench()
{
    struct Case { const char* name; std::function<void (GyreProcessor&)> set; };
    const std::vector<Case> cases {
        { "Default (1.1 sound)", [] (GyreProcessor&) {} },
        { "24 stages, Vortex", [] (GyreProcessor& p) { setParam (p, P::stages, 8.0f); setParam (p, P::motion, 1.0f); } },
        { "24+24 Twin Parallel, Vortex", [] (GyreProcessor& p) { setParam (p, P::stages, 8.0f); setParam (p, P::motion, 1.0f);
                                                                    setParam (p, P::twinMode, 1.0f); setParam (p, P::twinStages, 8.0f); } },
        { "24+24 Twin Series, Vortex, all on", [] (GyreProcessor& p) { setParam (p, P::stages, 8.0f); setParam (p, P::motion, 1.0f);
                                                                    setParam (p, P::twinMode, 2.0f); setParam (p, P::twinStages, 8.0f);
                                                                    setParam (p, P::crown, 4000.0f); setParam (p, P::duck, 0.5f);
                                                                    setParam (p, P::wander, 0.7f); } },
    };
    for (const auto& k : cases)
    {
        GyreProcessor p;
        p.presets.load (0);
        k.set (p);
        p.prepareToPlay (48000.0, 256);
        juce::Random rng (7);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        runPlugin (p, 20.0, [&] (long, float& l, float& r, float&, float&) { l = rng.nextFloat() * 0.2f - 0.1f; r = l; });
        const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
        std::printf ("%-36s %6.2f%% of real time\n", k.name, 100.0 * ms / 20000.0);
    }
    return 0;
}

double rmsOf (const std::vector<float>& v, size_t from)
{
    double a = 0.0;
    for (size_t i = from; i < v.size(); ++i) a += (double) v[i] * v[i];
    return std::sqrt (a / (double) std::max<size_t> (1, v.size() - from));
}

int checkPlay()
{
    int failures = 0;
    auto report = [&] (const char* what, bool ok) { std::printf ("%s: %s\n", what, ok ? "ok" : "FAILED"); failures += ok ? 0 : 1; };
    auto presetNamed = [] (GyreProcessor& p, const char* name)
    {
        for (int i = 0; i < p.presets.getEntries().size(); ++i)
            if (p.presets.getEntries()[i].name == name) { p.presets.load (i); return true; }
        return false;
    };

    // Buses: the Key input is optional, off until the host asks, mono or stereo.
    {
        GyreProcessor p;
        bool ok = p.getBusCount (true) == 2 && ! p.getBus (true, 1)->isEnabled() && p.getTotalNumInputChannels() == 2;
        ok = ok && setKeyBus (p, juce::AudioChannelSet::stereo()) && p.getTotalNumInputChannels() == 4;
        ok = ok && setKeyBus (p, juce::AudioChannelSet::mono()) && p.getTotalNumInputChannels() == 3;
        ok = ok && setKeyBus (p, juce::AudioChannelSet::disabled()) && p.getTotalNumInputChannels() == 2;
        ok = ok && ! setKeyBus (p, juce::AudioChannelSet::create5point1());
        ok = ok && p.acceptsMidi() && ! p.producesMidi();
        report ("buses (Key off, mono, stereo) and MIDI in", ok);
    }

    // Key: kicks on the sidechain fire Strike and move the Envelope; the key itself is never heard.
    // Not connected, the same preset follows the track instead.
    for (int layout = 0; layout < 3; ++layout)   // 0 = off, 1 = mono, 2 = stereo
    {
        GyreProcessor p;
        setKeyBus (p, layout == 0 ? juce::AudioChannelSet::disabled() : layout == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo());
        presetNamed (p, "Kick Throw");
        p.prepareToPlay (48000.0, 256);
        const auto hits0 = p.uiHits.load();
        float keyMax = 0.0f, envMax = 0.0f;
        // The track: silent. Only the key plays.
        const auto rec = runPlugin (p, 4.0, [] (long n, float& l, float& r, float& kl, float& kr) { l = r = 0.0f; kl = kr = kickAt (n); },
                                    [&] (int, juce::MidiBuffer&) { keyMax = std::max (keyMax, p.uiKeyLevel.load()); envMax = std::max (envMax, p.uiEnv.load()); });
        const int hits = (int) (p.uiHits.load() - hits0);
        const double leak = rmsOf (rec.l, 0);
        const bool ok = layout == 0 ? hits == 0 && keyMax == 0.0f : hits == 8 && keyMax > 0.3f && envMax > 0.3f && leak < 1.0e-9;
        std::printf ("  key %s: %d hits in 8 kicks, level %.2f, envelope %.2f, leak %.1e\n",
                     layout == 0 ? "not connected" : layout == 1 ? "mono" : "stereo", hits, keyMax, envMax, leak);
        report ("Key input", ok);
        if (layout == 0)
        {
            const auto h1 = p.uiHits.load();
            runPlugin (p, 4.0, [] (long n, float& l, float& r, float&, float&) { l = r = kickAt (n); });
            report ("Key not connected: follows the track", (int) (p.uiHits.load() - h1) == 8);
        }
    }

    // Phase On: Mid leaves the sides alone, Sides leaves the middle alone (exactly, but for the
    // loop back through left and right), and the half it does phase really changes.
    for (int field : { 1, 2 })
    {
        GyreProcessor p;
        p.presets.load (5);
        setParam (p, P::phaseField, (float) field);
        p.prepareToPlay (48000.0, 256);
        juce::Random rng (3);
        std::vector<float> inL, inR;
        const auto rec = runPlugin (p, 2.0, [&] (long, float& l, float& r, float&, float&)
        {
            l = 0.2f * (rng.nextFloat() * 2.0f - 1.0f); r = 0.2f * (rng.nextFloat() * 2.0f - 1.0f);
            inL.push_back (l); inR.push_back (r);
        });
        double kept = 0.0, moved = 0.0;
        for (size_t i = 0; i < rec.l.size(); ++i)
        {
            const double dm = 0.5 * ((rec.l[i] + rec.r[i]) - (inL[i] + inR[i])), ds = 0.5 * ((rec.l[i] - rec.r[i]) - (inL[i] - inR[i]));
            kept = std::max (kept, std::abs (field == 1 ? ds : dm));
            moved = std::max (moved, std::abs (field == 1 ? dm : ds));
        }
        std::printf ("  phase on %s: other half moves %.1e, this half %.2f\n", field == 1 ? "Mid" : "Sides", kept, moved);
        report ("Phase On", kept < 1.0e-6 && moved > 0.05);
    }

    // Strike: the pad fires once per press, in every mode, even with Strike off.
    {
        GyreProcessor p;
        p.prepareToPlay (48000.0, 256);
        auto tone = [] (long n, float& l, float& r, float&, float&) { l = r = toneAt (n, 220.0, 0.2f); };
        runPlugin (p, 0.5, tone);
        const auto h0 = p.uiHits.load();
        for (int k = 0; k < 3; ++k)
        {
            setParam (p, P::strikePad, 1.0f); runPlugin (p, 0.2, tone);
            setParam (p, P::strikePad, 0.0f); runPlugin (p, 0.2, tone);
        }
        report ("STRIKE pad: one hit per press", p.uiHits.load() - h0 == 3);
    }

    // Tuned Sweep in the plugin: Drone Tuner rings on a note of the key, and the key is the user's.
    {
        GyreProcessor p;
        setParam (p, P::tuneKey, 5.0f);   // F
        presetNamed (p, "Drone Tuner");
        p.prepareToPlay (48000.0, 256);
        bool ok = p.apvts.getRawParameterValue ("tune_key")->load() == 5.0f;
        juce::Random rng (5);
        const auto rec = runPlugin (p, 4.0, [&] (long, float& l, float& r, float&, float&) { l = r = 0.05f * (rng.nextFloat() * 2.0f - 1.0f); });
        const int note = p.uiTuneNote.load();
        ok = ok && note >= 0 && dsp::Tuner::inScale (note, 5, 3);
        // The loudest frequency near the note, measured from the audio.
        double best = 0.0, at = 0.0;
        const double hz = std::exp2 (dsp::Tuner::noteLog2Hz (note));
        for (int c = -100; c <= 100; c += 2)
        {
            const double f = hz * std::exp2 (c / 1200.0);
            double sum = 0.0;
            for (size_t s = 48000; s + 24000 <= rec.l.size(); s += 6000)   // averaged half-second frames
            {
                double re = 0.0, im = 0.0;
                for (int i = 0; i < 24000; ++i)
                {
                    const double w = 0.5 - 0.5 * std::cos (6.283185307 * i / 23999.0), a = 6.283185307179586 * f * i / 48000.0;
                    re += w * rec.l[s + (size_t) i] * std::cos (a); im += w * rec.l[s + (size_t) i] * std::sin (a);
                }
                sum += re * re + im * im;
            }
            // Smooth over the noise with a wide look: weight by closeness later.
            if (sum > best) { best = sum; at = c; }
        }
        std::printf ("  Drone Tuner in F: note %s (%.1f Hz), noise rings %.0f cents away\n", GyreView::noteName (note).toRawUTF8(), hz, at);
        report ("Tuned Sweep lands on the key", ok && std::abs (at) <= 40.0);

        p.presets.randomize (11);
        ok = p.apvts.getRawParameterValue ("tune_key")->load() == 5.0f;
        p.presets.selectSlot (1);
        p.presets.selectSlot (0);
        ok = ok && p.apvts.getRawParameterValue ("tune_key")->load() == 5.0f;
        report ("presets, Spin and A/B keep the key", ok);
    }

    // A/B Morph: exactly A at 0%, exactly B at 100%, half way between; without a B it does nothing.
    {
        GyreProcessor p;
        p.prepareToPlay (48000.0, 256);
        auto settle = [&] { runPlugin (p, 0.3, [] (long, float& l, float& r, float&, float&) { l = r = 0.0f; }); return p.effectiveValue (P::tone); };
        setParam (p, P::tone, -0.5f);
        setParam (p, P::abMorph, 1.0f);
        const float noB = settle();
        setParam (p, P::abMorph, 0.0f);
        p.presets.selectSlot (1);
        setParam (p, P::tone, 0.5f);
        setParam (p, P::stages, 6.0f);
        const float b = settle(), morphB = p.apvts.getRawParameterValue ("ab_morph")->load();
        setParam (p, P::abMorph, 0.5f);
        const float mid = settle();
        setParam (p, P::abMorph, 0.0f);
        const float a = settle();
        juce::MemoryBlock mb;
        setParam (p, P::abMorph, 0.25f);
        p.getStateInformation (mb);
        p.presets.selectSlot (0);
        const float backA = settle();
        bool ok = noB == -0.5f && b == 0.5f && morphB == 1.0f && std::abs (mid) < 1.0e-4f && std::abs (a + 0.5f) < 1.0e-6f && backA == -0.5f;
        std::printf ("  morph: no B %.2f, B %.2f, half %.2f, A %.2f, back on A %.2f\n", noB, b, mid, a, backA);
        GyreProcessor q;
        q.prepareToPlay (48000.0, 256);
        q.setStateInformation (mb.getData(), (int) mb.getSize());
        runPlugin (q, 0.3, [] (long, float& l, float& r, float&, float&) { l = r = 0.0f; });
        ok = ok && q.morphHasOther() && q.presets.isBActive() && std::abs (q.effectiveValue (P::tone) + 0.25f) < 1.0e-3f;
        juce::MemoryBlock mb2;
        q.getStateInformation (mb2);
        ok = ok && mb == mb2;
        report ("A/B Morph, saved with the project", ok);
    }

    // MIDI: learn a controller, play the pads, save both with the project, pass nothing on.
    {
        GyreProcessor p;
        p.prepareToPlay (48000.0, 256);
        auto quiet = [] (long, float& l, float& r, float&, float&) { l = r = 0.0f; };
        auto send = [&] (juce::MidiMessage m)
        {
            bool swallowed = true;
            juce::AudioBuffer<float> buf (2, 256);
            buf.clear();
            juce::MidiBuffer mb;
            mb.addEvent (m, 100);
            p.processBlock (buf, mb);
            swallowed = mb.isEmpty();
            return swallowed;
        };
        p.midiLearn.startLearning (p.hostIndex (idx (P::freq)));
        bool ok = send (juce::MidiMessage::controllerEvent (1, 21, 127));
        p.midiLearn.applyPending();
        ok = ok && p.midiLearn.ccForParam (p.hostIndex (idx (P::freq))) == 21 && p.midiLearn.learningParam() < 0
                && std::abs (p.apvts.getRawParameterValue ("freq")->load() - 12000.0f) < 1.0f;
        report ("MIDI Learn", ok);

        const auto h0 = p.uiHits.load();
        ok = send (juce::MidiMessage::noteOn (3, 38, 0.8f)) && p.uiHits.load() - h0 == 1;   // Strike
        send (juce::MidiMessage::noteOff (3, 38));
        send (juce::MidiMessage::noteOn (3, 36, 0.8f));
        runPlugin (p, 0.1, quiet);
        const bool held = p.uiAnchor.load() > 0.5f;
        send (juce::MidiMessage::noteOff (3, 36));
        runPlugin (p, 0.1, quiet);
        ok = ok && held && p.uiAnchor.load() < 0.5f;
        send (juce::MidiMessage::noteOn (3, 37, 0.8f));
        runPlugin (p, 0.5, quiet);
        ok = ok && p.uiWhirl.load() > 0.1f;
        send (juce::MidiMessage::allNotesOff (3));
        runPlugin (p, 3.0, quiet);
        ok = ok && p.uiWhirl.load() < 0.01f;
        report ("MIDI pads (Strike, Anchor, Whirl, all notes off)", ok);

        p.midiPads.note[MidiPads::whirl].store (60);
        p.midiPads.channel.store (5);
        p.midiPads.toggle.store (true);
        juce::MemoryBlock mb;
        p.getStateInformation (mb);
        GyreProcessor q;
        q.setStateInformation (mb.getData(), (int) mb.getSize());
        ok = q.midiLearn.ccForParam (q.hostIndex (idx (P::freq))) == 21 && q.midiPads.note[MidiPads::whirl].load() == 60
             && q.midiPads.channel.load() == 5 && q.midiPads.toggle.load();
        q.presets.load (4);
        ok = ok && q.midiLearn.ccForParam (q.hostIndex (idx (P::freq))) == 21;
        report ("MIDI map and pads: saved with the project, kept by presets", ok);
    }

    // A 1.0.1 project has none of the new settings: it opens with all of them off, even into an
    // instance that was using them.
    {
        GyreProcessor old;
        old.presets.load (17);
        setParam (old, P::depth, 4.4f);
        auto t = old.getPatchState();
        for (int i = idx (P::tuneOn); i < kNumParams; ++i) t.removeChild (t.getChildWithProperty ("id", def (i).id), nullptr);
        juce::MemoryBlock mb;
        juce::AudioProcessor::copyXmlToBinary (*t.createXml(), mb);
        GyreProcessor q;
        presetNamed (q, "Tuned Pluck");
        q.presets.selectSlot (1);
        setParam (q, P::phaseField, 2.0f);
        setParam (q, P::abMorph, 0.5f);
        q.midiPads.note[0].store (99);
        q.setStateInformation (mb.getData(), (int) mb.getSize());
        bool ok = std::abs (q.apvts.getRawParameterValue ("depth")->load() - 4.4f) < 0.001f && ! q.morphHasOther() && ! q.presets.isBActive()
                  && q.midiPads.note[0].load() == 36;
        for (int i = idx (P::tuneOn); i < kNumParams; ++i)
            ok = ok && std::abs (q.apvts.getRawParameterValue (def (i).id)->load() - def (i).def) < 1.0e-6f;
        report ("1.0.1 project: every new feature off", ok);
    }

    // 1.2: a 1.1 project (none of the 1.2 parameters) opens with Twin, Crown, Duck and Wander
    // off, even into an instance that was using them, and keeps its 1.1 settings.
    {
        GyreProcessor old;
        old.presets.load (17);
        setParam (old, P::tuneOn, 1.0f);
        auto t = old.getPatchState();
        for (int i = idx (P::twinMode); i < kNumParams; ++i) t.removeChild (t.getChildWithProperty ("id", def (i).id), nullptr);
        juce::MemoryBlock mb;
        juce::AudioProcessor::copyXmlToBinary (*t.createXml(), mb);
        GyreProcessor q;
        presetNamed (q, "Breathing Drum Bus");   // Twin, Duck, Keel and Crown all in use
        q.setStateInformation (mb.getData(), (int) mb.getSize());
        bool ok = q.apvts.getRawParameterValue ("tune")->load() > 0.5f;
        for (int i = idx (P::twinMode); i < kNumParams; ++i)
            ok = ok && std::abs (q.apvts.getRawParameterValue (def (i).id)->load() - def (i).def) < 1.0e-6f;
        report ("1.1 project: Twin, Crown, Duck and Wander off", ok);
    }

    // 1.2: Duck follows what Gyre listens to. With Listens to = Key, kicks on the sidechain pull
    // a steady phased tone back towards the dry tone; with no kicks it stays phased.
    {
        auto phasedness = [&] (bool kicks)
        {
            GyreProcessor p;
            setKeyBus (p, juce::AudioChannelSet::stereo());
            p.presets.load (0);
            setParam (p, P::keySource, 1.0f);
            setParam (p, P::duck, 1.0f);
            setParam (p, P::duckThresh, -30.0f);
            setParam (p, P::duckRelease, 0.2f);
            setParam (p, P::depth, 0.0f);       // a standing phaser: steady notches
            setParam (p, P::freq, 1000.0f);
            setParam (p, P::feedback, 0.6f);
            p.prepareToPlay (48000.0, 256);
            float duckMax = 0.0f;
            const auto rec = runPlugin (p, 3.0, [kicks] (long n, float& l, float& r, float& kl, float& kr)
                                        {
                                            l = r = 0.2f * (float) std::sin (6.2831853 * 1000.0 * (double) n / 48000.0);
                                            kl = kr = kicks ? kickAt (n) : 0.0f;
                                        },
                                        [&] (int, juce::MidiBuffer&) { duckMax = std::max (duckMax, p.uiDuck.load()); });
            // How far the 1 kHz tone is from its dry level (the standing notch sits on it).
            double e = 0.0;
            for (size_t i = 48000; i < rec.l.size(); ++i) e += (double) rec.l[i] * rec.l[i];
            return std::make_pair (std::sqrt (e / (double) (rec.l.size() - 48000)), duckMax);
        };
        const auto [quiet, quietDuck] = phasedness (false);
        const auto [kicked, kickDuck] = phasedness (true);
        const double dryRms = 0.2 / std::sqrt (2.0);
        std::printf ("  Duck on Key: 1 kHz tone at %.1f dB of dry without kicks, %.1f dB with kicks (Duck up to %.2f)\n",
                     20.0 * std::log10 (quiet / dryRms), 20.0 * std::log10 (kicked / dryRms), kickDuck);
        report ("Duck follows the Key input", quietDuck == 0.0f && kickDuck > 0.8f && kicked > quiet * 1.5);
    }

    std::printf ("%d play check(s) failed\n", failures);
    return failures == 0 ? 0 : 1;
}

// Every control moved in one jump while a tone plays (automation does this), there and back,
// on a resonant Swing sweep, a Vortex, a tuned sweep and a Throw. Compared with the settled
// sound on both sides and with the plain tone.
constexpr float kKnobLimit = 1.25f;

std::vector<float> knobRender (const juce::ValueTree& patch, int param, float from, float to)
{
    GyreProcessor proc;
    TestPlayHead head;
    head.playing = true;
    proc.setPlayHead (&head);
    const int block = 512, seg = 96 * block;
    proc.applyPatchState (patch.createCopy(), true);
    setParam (proc, (P) param, from);
    proc.prepareToPlay (48000.0, block);
    SoftTone tone;
    Recorder rec;
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buf (2, block);
    for (int pos = 0; pos < 3 * seg; pos += block)
    {
        if (pos == seg)     setParam (proc, (P) param, to);
        if (pos == 2 * seg) setParam (proc, (P) param, from);
        tone.fill (buf);
        proc.processBlock (buf, midi);
        rec.add (buf);
        head.ppq += block * 2.0 / 48000.0;
    }
    return rec.bend();
}

float knobSpike (const juce::ValueTree& patch, int param, float from, float to, float toneSharpness)
{
    const int block = 512, seg = 96 * block;
    const auto d = knobRender (patch, param, from, to), low = knobRender (patch, param, from, from), high = knobRender (patch, param, to, to);
    float worst = 0.0f;
    for (int at : { seg, 2 * seg })
    {
        // The same moment with the knob left alone at either end: a pattern's own moves are not clicks.
        const float ref = std::max ({ toneSharpness, sharpest (d, at - seg + 24 * block, at - block), sharpest (d, at + 40 * block, at + seg - block),
                                      sharpest (low, at - 16, at + 32 * block), sharpest (high, at - 16, at + 32 * block) });
        worst = std::max (worst, sharpest (d, at - 16, at + 32 * block) / ref);
    }
    return worst;
}

// Diagnostic (not run by CI): where one knob jump bends most, on one preset.
int knobOne (int preset, const char* id, int argc = 0, char** argv = nullptr)
{
    GyreProcessor probe;
    probe.presets.load (preset);
    for (int a = 0; a < argc; ++a)   // extra "id=value" overrides
    {
        const juce::String kv (argv[a]);
        const int p = findParam (kv.upToFirstOccurrenceOf ("=", false, false));
        if (p >= 0) setParam (probe, (P) p, kv.fromFirstOccurrenceOf ("=", false, false).getFloatValue());
    }
    std::printf ("preset %d: %s\n", preset, probe.presets.getEntries()[preset].name.toRawUTF8());
    const int param = findParam (id);
    if (param < 0) return 1;
    const auto& d = def (param);
    const auto patch = probe.getPatchState();
    const auto r = knobRender (patch, param, d.min, d.max), low = knobRender (patch, param, d.min, d.min), high = knobRender (patch, param, d.max, d.max);
    const int block = 512, seg = 96 * block;
    for (int at : { seg, 2 * seg })
    {
        int where = at;
        float best = 0.0f;
        for (int i = at - 16; i < at + 32 * block; ++i) if (r[(size_t) i] > best) { best = r[(size_t) i]; where = i; }
        std::printf ("  jump at %d: sharpest %.5f at +%.2f ms; settled low %.5f high %.5f\n", at, best, (where - at) / 48.0,
                     sharpest (low, at - 16, at + 32 * block), sharpest (high, at - 16, at + 32 * block));
    }
    std::printf ("  whole renders: jumped %.5f, settled low %.5f, settled high %.5f\n", sharpest (r, 24 * block, 3 * seg),
                 sharpest (low, 24 * block, 3 * seg), sharpest (high, 24 * block, 3 * seg));
    return 0;
}

int checkKnobs()
{
    const float tone = plainToneSharpness();
    GyreProcessor probe;
    struct Bed { const char* name; juce::ValueTree patch; };
    std::vector<Bed> beds;
    auto bed = [&] (const char* label, int preset, std::initializer_list<std::pair<P, float>> tweaks)
    {
        probe.presets.load (preset);
        for (const auto& [p, v] : tweaks) setParam (probe, p, v);
        beds.push_back ({ label, probe.getPatchState() });
    };
    bed ("swing", 0, { { P::feedback, 0.6f }, { P::curRate, 0.5f } });
    bed ("vortex", 13, {});
    bed ("tuned", 0, { { P::tuneOn, 1.0f }, { P::feedback, 0.8f }, { P::curRate, 0.5f }, { P::strikeMode, 3.0f } });
    bed ("steps", 20, {});
    // 1.2: the swing bed with the Twin playing (Parallel and Series: its own 12 stages,
    // an octave up, mirrored), and a preset with Duck, Keel and Crown in use.
    bed ("twinpar", 0, { { P::feedback, 0.6f }, { P::curRate, 0.5f }, { P::twinMode, 1.0f }, { P::twinStages, 5.0f } });
    bed ("twinser", 0, { { P::feedback, 0.6f }, { P::curRate, 0.5f }, { P::twinMode, 2.0f }, { P::twinStages, 5.0f } });
    bed ("ducked", 77, {});
    int fails = 0, tried = 0;
    float worst = 0.0f;
    for (const auto& b : beds)
        for (int i = 0; i < kNumParams; ++i)
        {
            const auto& d = def (i);
            // Morph is checked below, with a B to go to; the STRIKE pad with Whirl and Anchor.
            if (i == idx (P::abMorph) || i == idx (P::strikePad)) continue;
            // Input and Output up to +5 dB: past that the test tone runs into the Safety Limiter,
            // whose job is to catch the first peak hard.
            const float hi = i == idx (P::inGain) || i == idx (P::outGain) ? 5.0f : d.max;
            const float r = knobSpike (b.patch, i, d.min, hi, tone);
            ++tried;
            worst = std::max (worst, r);
            const bool bad = ! (r < kKnobLimit);
            fails += bad ? 1 : 0;
            if (bad || verboseStatic()) std::printf ("  %-4s %-7s %-14s %6.2f\n", bad ? "FAIL" : "ok", b.name, d.id, r);
        }
    std::printf ("knob jumps: %d of %d clicked, worst %.2f (limit %.2f)\n", fails, tried, worst, kKnobLimit);
    return fails;
}

// Morph jumped from one end to the other between two very different presets.
int checkMorphJump()
{
    const float toneSharp = plainToneSharpness();
    float worst = 0.0f;
    int fails = 0;
    const int pairs[][2] = { { 0, 5 }, { 5, 13 }, { 9, 32 }, { 44, 53 }, { 20, 45 }, { 38, 34 } };
    for (const auto& pr : pairs)
    {
        GyreProcessor proc;
        TestPlayHead head;
        head.playing = true;
        proc.setPlayHead (&head);
        proc.presets.load (pr[0]);
        proc.presets.selectSlot (1);
        proc.presets.load (pr[1]);
        proc.prepareToPlay (48000.0, 512);
        SoftTone tone;
        Recorder rec;
        juce::MidiBuffer midi;
        juce::AudioBuffer<float> buf (2, 512);
        const int seg = 128 * 512;
        for (int pos = 0; pos < 3 * seg; pos += 512)
        {
            if (pos == seg)     setParam (proc, P::abMorph, 0.0f);
            if (pos == 2 * seg) setParam (proc, P::abMorph, 1.0f);
            tone.fill (buf);
            proc.processBlock (buf, midi);
            rec.add (buf);
            head.ppq += 512 * 2.0 / 48000.0;
        }
        const auto d = rec.bend();
        for (int at : { seg, 2 * seg })
        {
            const float ref = std::max ({ toneSharp, sharpest (d, at - seg + 24 * 512, at - 512), sharpest (d, at + 48 * 512, at + seg - 512) });
            const float r = sharpest (d, at - 16, at + 40 * 512) / ref;
            worst = std::max (worst, r);
            fails += r < kKnobLimit ? 0 : 1;
            if (! (r < kKnobLimit) || verboseStatic()) std::printf ("  morph %d <-> %d: %.2f\n", pr[0], pr[1], r);
        }
    }
    std::printf ("Morph jumps: %d clicked, worst %.2f (limit %.2f)\n", fails, worst, kKnobLimit);
    return fails;
}

int checkStatic()
{
    int fails = checkChangeTime();
    float worstChange = 0.0f;
    fails += checkSoundChanges (worstChange);

    GyreProcessor probe;
    const auto& entries = probe.presets.getEntries();
    float worstWrap = 0.0f, worstGap = 0.0f, worstAnchor = 0.0f, worstWhirl = 0.0f, worstStrike = 0.0f;
    int wrapFails = 0, toggleFails = 0, presets = 0;
    for (int i = 0; i < entries.size(); ++i)
    {
        if (entries[i].factoryIndex < 0) continue;
        ++presets;
        const float wrap = loopSpike (i, false), gap = loopSpike (i, true);
        const float anchor = toggleSpike (i, P::anchor), whirl = toggleSpike (i, P::whirl), strike = toggleSpike (i, P::strikePad);
        worstStrike = std::max (worstStrike, strike);
        worstWrap = std::max (worstWrap, wrap); worstGap = std::max (worstGap, gap);
        worstAnchor = std::max (worstAnchor, anchor); worstWhirl = std::max (worstWhirl, whirl);
        // Toggles: 1.5, not 1.25. A moving phaser's settled sound varies between two
        // stretches of itself, so 1.25 would leave no margin; 1.5 is that spread plus 25%
        // (the family standard).
        const bool badLoop = wrap >= 2.5f || gap >= 2.5f, badToggle = anchor >= kToggleLimit || whirl >= kToggleLimit || strike >= kToggleLimit;
        wrapFails += badLoop ? 1 : 0;
        toggleFails += badToggle ? 1 : 0;
        if (badLoop || badToggle || verboseStatic())
            std::printf ("  %-4s %-22s wrap %6.2f  restart %6.2f  anchor %6.2f  whirl %6.2f  strike %6.2f\n",
                         badLoop || badToggle ? "FAIL" : "ok", entries[i].name.toRawUTF8(), wrap, gap, anchor, whirl, strike);
    }
    std::printf ("loops: %d of %d presets clicked, worst wrap %.2f, worst restart %.2f (limit 2.5)\n",
                 wrapFails, presets, worstWrap, worstGap);
    std::printf ("Whirl/Anchor/Strike: %d of %d presets clicked, worst Anchor %.2f, worst Whirl %.2f, worst Strike %.2f (limit 1.5)\n",
                 toggleFails, presets, worstAnchor, worstWhirl, worstStrike);
    fails += wrapFails + toggleFails;
    fails += checkResets();
    fails += checkKnobs();
    fails += checkMorphJump();
    std::printf ("%s\n", fails == 0 ? "STATIC CHECK PASSED" : "STATIC CHECK FAILED");
    return fails == 0 ? 0 : 1;
}

// Diagnostic (not part of CI): switch preset `a` -> `b` over a held tone and report the
// switch's bend ratio. VX_DUMP=<file> writes the left channel (raw float32, from 0.3 s
// before the switch).
float pairRatio (int a, int b, double& peakMs)
{
    GyreProcessor proc;
    TestPlayHead head;
    head.playing = true;
    proc.setPlayHead (&head);
    const int block = 512, segment = 144 * block;
    proc.prepareToPlay (48000.0, block);
    SoftTone tone;
    Recorder rec;
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buf (2, block);
    auto play = [&] (int samples)
    {
        for (int done = 0; done < samples; done += block)
        {
            tone.fill (buf);
            proc.processBlock (buf, midi);
            rec.add (buf);
            head.ppq += block * 2.0 / 48000.0;
        }
    };
    proc.presets.load (a);
    const auto from = proc.getPatchState();
    play (segment);
    const int at = (int) rec.l.size();
    proc.presets.load (b);
    const auto to = proc.getPatchState();
    play (segment);
    const auto d = rec.bend();
    const float ref = std::max (soloSharpness (from), soloSharpness (to)) + 1.0e-6f;
    const auto it = std::max_element (d.begin() + at - 16, d.begin() + at + segment - block);
    peakMs = (double) (it - d.begin() - at) / 48.0;
    if (const char* dump = std::getenv ("VX_DUMP"))
        if (auto* f = std::fopen (dump, "wb"))
        {
            std::fwrite (rec.l.data() + at - 14400, sizeof (float), 14400 + (size_t) segment, f);
            std::fclose (f);
        }
    return *it / ref;
}

int staticPair (int a, int b)
{
    GyreProcessor probe;
    const auto& e = probe.presets.getEntries();
    if (! juce::isPositiveAndBelow (a, e.size()) || ! juce::isPositiveAndBelow (b, e.size())) return 2;
    double ms = 0.0;
    std::printf ("%s -> %s\n", e[a].name.toRawUTF8(), e[b].name.toRawUTF8());
    const float all = pairRatio (a, b, ms);
    std::printf ("  ratio %6.2f at %5.1f ms\n", all, ms);
    return 0;
}

// Diagnostic (not part of CI): which settings make switch a -> b click? Applies preset a,
// then a patch that has only some of b's changed values (through applyPatchState, like
// a real preset load), and narrows that set down. Usage: gyre_check static-bisect <a> <b>
float subsetRatio (const juce::ValueTree& ta, const juce::ValueTree& tb, const std::vector<juce::String>& ids, bool matrix)
{
    GyreProcessor proc;
    TestPlayHead head;
    head.playing = true;
    proc.setPlayHead (&head);
    const int block = 512, segment = 48 * block;
    proc.prepareToPlay (48000.0, block);
    SoftTone tone;
    Recorder rec;
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buf (2, block);
    auto play = [&] (int samples)
    {
        for (int done = 0; done < samples; done += block)
        {
            tone.fill (buf);
            proc.processBlock (buf, midi);
            rec.add (buf);
            head.ppq += block * 2.0 / 48000.0;
        }
    };
    proc.applyPatchState (ta.createCopy(), true);
    play (segment);
    auto mixed = ta.createCopy();
    for (const auto& id : ids)
        mixed.getChildWithProperty ("id", id).setProperty ("value", tb.getChildWithProperty ("id", id).getProperty ("value"), nullptr);
    if (matrix)
    {
        auto m = mixed.getChildWithName ("MATRIX");
        m.copyPropertiesAndChildrenFrom (tb.getChildWithName ("MATRIX"), nullptr);
    }
    const int at = (int) rec.l.size();
    proc.applyPatchState (mixed, true);
    play (segment);
    const auto d = rec.bend();
    const float ref = std::max (sharpest (d, at - segment + 8 * block, at - block),
                                sharpest (d, at + 12 * block, at + segment - block)) + 1.0e-6f;
    return sharpest (d, at - 16, at + 12 * block) / ref;
}

// A preset index, or a Spin patch when negative (-seed).
juce::ValueTree patchFor (GyreProcessor& probe, int which)
{
    if (which >= 0) probe.presets.load (which);
    else probe.presets.randomize ((std::uint32_t) -which);
    return probe.getPatchState();
}

int staticBisect (int a, int b)
{
    GyreProcessor probe;
    const auto ta = patchFor (probe, a);
    const auto tb = patchFor (probe, b);
    std::vector<juce::String> diff;
    for (int i = 0; i < kNumParams; ++i)
    {
        const juce::String id (def (i).id);
        if ((float) ta.getChildWithProperty ("id", id).getProperty ("value") != (float) tb.getChildWithProperty ("id", id).getProperty ("value"))
            diff.push_back (id);
    }
    std::printf ("%d settings differ; all + matrix: %.2f, settings only: %.2f, matrix only: %.2f\n", (int) diff.size(),
                 subsetRatio (ta, tb, diff, true), subsetRatio (ta, tb, diff, false), subsetRatio (ta, tb, {}, true));
    // Greedy: drop each setting in turn while the switch still clicks.
    auto set = diff;
    const bool withMatrix = subsetRatio (ta, tb, set, false) < 1.25f;
    for (size_t k = 0; k < set.size();)
    {
        auto trial = set;
        trial.erase (trial.begin() + (long) k);
        if (subsetRatio (ta, tb, trial, withMatrix) >= 1.25f) set = trial; else ++k;
    }
    std::printf ("smallest clicking set (%s matrix): ", withMatrix ? "with" : "without");
    for (const auto& id : set) std::printf ("%s ", id.toRawUTF8());
    std::printf ("-> %.2f\n", subsetRatio (ta, tb, set, withMatrix));
    for (const auto& id : set)
        std::printf ("  %-14s %s -> %s\n", id.toRawUTF8(), ta.getChildWithProperty ("id", id).getProperty ("value").toString().toRawUTF8(),
                     tb.getChildWithProperty ("id", id).getProperty ("value").toString().toRawUTF8());
    return 0;
}

// Diagnostic (not part of CI): Anchor and Whirl scores for one preset.
int toggleOne (int presetIndex)
{
    std::printf ("anchor %.2f  whirl %.2f\n", toggleSpike (presetIndex, P::anchor), toggleSpike (presetIndex, P::whirl));
    return 0;
}

// Diagnostic (not part of CI): render preset <i> over the soft tone for 3 s, with no
// changes, and write the left channel (raw float32) to <file>. Used to null-test that a
// settled preset sounds the same between two versions.
int renderOne (int presetIndex, const char* file)
{
    GyreProcessor proc;
    TestPlayHead head;
    head.playing = true;
    proc.setPlayHead (&head);
    proc.presets.load (presetIndex);       // before playback starts: not a sound change
    proc.prepareToPlay (48000.0, 512);
    SoftTone tone;
    Recorder rec;
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buf (2, 512);
    for (int b = 0; b < 282; ++b)
    {
        tone.fill (buf);
        proc.processBlock (buf, midi);
        rec.add (buf);
        head.ppq += 512 * 2.0 / 48000.0;
    }
    if (auto* f = std::fopen (file, "wb"))
    {
        std::fwrite (rec.l.data(), sizeof (float), rec.l.size(), f);
        std::fclose (f);
    }
    return 0;
}

// Null tests: every factory preset as saved, 4 s over the held tone, both channels
// (raw float32, left then right) to <dir>/<index>.raw.
int renderAll (const char* dir)
{
    GyreProcessor probe;
    const auto& entries = probe.presets.getEntries();
    for (int i = 0; i < entries.size(); ++i)
    {
        if (entries[i].factoryIndex < 0) continue;
        GyreProcessor proc;
        TestPlayHead head;
        head.playing = true;
        proc.setPlayHead (&head);
        proc.presets.load (i);
        proc.prepareToPlay (48000.0, 512);
        SoftTone tone;
        Recorder rec;
        juce::MidiBuffer midi;
        juce::AudioBuffer<float> buf (2, 512);
        for (int b = 0; b < 375; ++b)
        {
            tone.fill (buf);
            proc.processBlock (buf, midi);
            rec.add (buf);
            head.ppq += 512 * 2.0 / 48000.0;
        }
        if (auto* f = std::fopen ((juce::String (dir) + "/" + juce::String (i) + ".raw").toRawUTF8(), "wb"))
        {
            std::fwrite (rec.l.data(), sizeof (float), rec.l.size(), f);
            std::fwrite (rec.r.data(), sizeof (float), rec.r.size(), f);
            std::fclose (f);
        }
    }
    return 0;
}

// 1.1: host the built VST3 and ask it what a host asks. MIDI Learn only works
// if the plug-in declares a MIDI (event) input; without one, hosts never send it MIDI.
int checkHosted (const juce::File& bundle)
{
    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> found;
    format.findAllTypesForFile (found, bundle.getFullPathName());
    if (found.isEmpty())
    {
        std::printf ("FAILED: no VST3 plug-in found in %s\n", bundle.getFullPathName().toRawUTF8());
        return 1;
    }
    juce::String error;
    auto instance = format.createInstanceFromDescription (*found[0], 48000.0, 512, error);
    if (instance == nullptr)
    {
        std::printf ("FAILED: the host could not load %s (%s)\n", found[0]->name.toRawUTF8(), error.toRawUTF8());
        return 1;
    }
    const bool midiIn = instance->acceptsMidi();
    std::printf ("%s %s (VST3 %s): MIDI input %s, audio in %d / out %d\n", midiIn ? "ok" : "FAILED",
                 found[0]->name.toRawUTF8(), found[0]->version.toRawUTF8(), midiIn ? "yes" : "NO (MIDI Learn cannot receive MIDI)",
                 instance->getTotalNumInputChannels(), instance->getTotalNumOutputChannels());
    if (! midiIn) return 1;

    // End to end: a session with CC 74 learned onto a knob, loaded into the hosted VST3; a CC
    // sent through the host's MIDI buffer must move that knob.
    GyreProcessor local;
    const int param = local.hostIndex (0);
    local.midiLearn.startLearning (param);
    local.midiLearn.handleCc (74, 0);
    juce::MemoryBlock session, hostState;
    local.getStateInformation (session);
    // A VST3 host keeps the plug-in's own state inside its "IComponent" entry: put the session there.
    instance->getStateInformation (hostState);
    auto xml = juce::AudioProcessor::getXmlFromBinary (hostState.getData(), (int) hostState.getSize());
    auto* component = xml != nullptr ? xml->getChildByName ("IComponent") : nullptr;
    if (component == nullptr)
    {
        std::printf ("FAILED: unexpected host state format\n");
        return 1;
    }
    component->deleteAllTextElements();
    component->addTextElement (session.toBase64Encoding());
    juce::MemoryBlock withSession;
    juce::AudioProcessor::copyXmlToBinary (*xml, withSession);
    instance->setStateInformation (withSession.getData(), (int) withSession.getSize());
    instance->prepareToPlay (48000.0, 512);
    auto* hostParam = instance->getParameters()[param];
    juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
    const float before = hostParam->getValue();
    juce::AudioBuffer<float> audio (juce::jmax (instance->getTotalNumInputChannels(), instance->getTotalNumOutputChannels()), 512);
    for (int cc : { 127, 0 })
    {
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::controllerEvent (1, 74, cc), 0);
        audio.clear();
        instance->processBlock (audio, midi);
        float now = hostParam->getValue();
        for (int wait = 0; wait < 20 && std::abs (now - (cc == 127 ? 1.0f : 0.0f)) >= 0.02f; ++wait)
        {
            juce::MessageManager::getInstance()->runDispatchLoopUntil (100);   // the plug-in applies CCs on its timer
            now = hostParam->getValue();
        }
        const bool moved = std::abs (now - (cc == 127 ? 1.0f : 0.0f)) < 0.02f;
        std::printf ("%s CC 74 = %3d through the host: \"%s\" %.3f -> %.3f\n", moved ? "ok" : "FAILED", cc,
                     hostParam->getName (64).toRawUTF8(), before, now);
        if (! moved) return 1;
    }
    instance->releaseResources();

    // The Key input, through the host: with Kick Throw loaded, kicks on the sidechain must change
    // what a steady tone sounds like, and connecting a silent sidechain must not.
    for (int i = 0; i < local.presets.getEntries().size(); ++i)
        if (local.presets.getEntries()[i].name == "Kick Throw") local.presets.load (i);
    session.reset();
    local.getStateInformation (session);
    component->deleteAllTextElements();
    component->addTextElement (session.toBase64Encoding());
    juce::AudioProcessor::copyXmlToBinary (*xml, withSession);
    std::vector<float> out[2];
    for (int kicks = 0; kicks < 2; ++kicks)
    {
        auto plug = format.createInstanceFromDescription (*found[0], 48000.0, 512, error);
        auto layout = plug->getBusesLayout();
        if (layout.inputBuses.size() < 2) { std::printf ("FAILED: the VST3 has no Key (sidechain) input\n"); return 1; }
        layout.inputBuses.getReference (1) = juce::AudioChannelSet::stereo();
        if (! plug->setBusesLayout (layout)) { std::printf ("FAILED: the host could not enable the Key input\n"); return 1; }
        plug->setStateInformation (withSession.getData(), (int) withSession.getSize());
        plug->prepareToPlay (48000.0, 512);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
        juce::AudioBuffer<float> buf (4, 512);
        long n = 0;
        for (int blk = 0; blk < 200; ++blk)
        {
            for (int s = 0; s < 512; ++s, ++n)
            {
                const float x = toneAt (n, 220.0, 0.2f) + toneAt (n, 880.0, 0.1f), k = kicks != 0 ? kickAt (n) : 0.0f;
                buf.setSample (0, s, x); buf.setSample (1, s, x); buf.setSample (2, s, k); buf.setSample (3, s, k);
            }
            juce::MidiBuffer none;
            plug->processBlock (buf, none);
            out[kicks].insert (out[kicks].end(), buf.getReadPointer (0), buf.getReadPointer (0) + 512);
        }
        plug->releaseResources();
    }
    double diff = 0.0;
    for (size_t i = 24000; i < out[0].size(); ++i) diff = std::max (diff, (double) std::abs (out[1][i] - out[0][i]));
    const bool keyWorks = diff > 0.03;
    std::printf ("%s Key input through the host: kicks move the sound by %.3f\n", keyWorks ? "ok" : "FAILED", diff);
    return keyWorks ? 0 : 1;
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::String mode = argc > 1 ? argv[1] : "";

    if (mode == "snapshot" && argc > 2)
        return snapshot (argv[2], argc > 3 ? juce::String (argv[3]).getIntValue() : 1200,
                         argc > 4 ? juce::String (argv[4]) : juce::String ("easy"),
                         argc > 5 ? juce::String (argv[5]).getIntValue() : -1);
    if (mode == "presets") return checkPresets();
    if (mode == "state")   return checkState();
    if (mode == "play")    return checkPlay();
    if (mode == "host" && argc > 2) return checkHosted (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]));
    if (mode == "bench") return bench();
    if (mode == "knob-one" && argc > 3) return knobOne (std::atoi (argv[2]), argv[3], argc - 4, argv + 4);
    if (mode == "static-knobs") return checkKnobs() + checkMorphJump() == 0 ? 0 : 1;
    if (mode == "static")  return checkStatic();
    if (mode == "static-times") return checkChangeTime();
    if (mode == "static-resets") return checkResets() == 0 ? 0 : 1;
    if (mode == "render" && argc > 2) return renderAll (argv[2]);
    if (mode == "static-pair" && argc > 3)
        return staticPair (juce::String (argv[2]).getIntValue(), juce::String (argv[3]).getIntValue());
    if (mode == "static-render" && argc > 3)
        return renderOne (juce::String (argv[2]).getIntValue(), argv[3]);
    if (mode == "static-strike")
    {
        GyreProcessor probe;
        for (int i = 0; i < probe.presets.getEntries().size(); ++i)
            if (const float r = toggleSpike (i, P::strikePad); r >= 1.0f)
                std::printf ("%2d %-22s %.2f\n", i, probe.presets.getEntries()[i].name.toRawUTF8(), r);
        return 0;
    }
    if (mode == "static-toggle" && argc > 2)
        return toggleOne (juce::String (argv[2]).getIntValue());
    if (mode == "static-bisect" && argc > 3)
        return staticBisect (juce::String (argv[2]).getIntValue(), juce::String (argv[3]).getIntValue());

    std::printf ("usage: gyre_check snapshot <out.png> [width] [easy|easy-whirl|easy-anchor|easy-browser|core|motion|play|mod|global] [preset] | presets | state | play | static | static-pair <a> <b>\n");
    return 2;
}
