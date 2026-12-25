#include "PresetManager.h"
#include "../PluginProcessor.h"

namespace gyre
{
using namespace juce;

PresetManager::PresetManager (GyreProcessor& p) : proc (p)
{
    loadFavorites();
    refreshUserPresets();
}

// ---------------------------------------------------------------------------
// Favorites
static File favoritesFile() { return PresetManager::getUserPresetFolder().getParentDirectory().getChildFile ("Favorites.txt"); }

void PresetManager::loadFavorites()
{
    favorites.clear();
    const auto f = favoritesFile();
    if (! f.existsAsFile()) return;
    favorites.addLines (f.loadFileAsString());
    favorites.removeEmptyStrings();
    favorites.removeDuplicates (false);
}

void PresetManager::toggleFavorite (const Entry& e)
{
    loadFavorites();   // another Gyre may have changed the list since
    const auto key = favoriteKey (e);
    if (favorites.contains (key)) favorites.removeString (key); else favorites.add (key);
    const auto f = favoritesFile();
    if (f.getParentDirectory().createDirectory()) f.replaceWithText (favorites.joinIntoString ("\n"));
    sendChangeMessage();
}

File PresetManager::getUserPresetFolder()
{
    // Windows: Documents\Gyre\Presets (visible, easy to back up or share)
    return File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("Gyre").getChildFile ("Presets");
}

void PresetManager::refreshUserPresets()
{
    const auto previous = getCurrentName();
    entries.clear();

    const auto& fps = factoryPresets();
    for (int i = 0; i < (int) fps.size(); ++i)
        entries.add ({ fps[(size_t) i].name, fps[(size_t) i].category, fps[(size_t) i].description, i, {} });

    auto folder = getUserPresetFolder();
    if (folder.isDirectory())
    {
        auto files = folder.findChildFiles (File::findFiles, false, String ("*") + kExtension);
        files.sort();
        for (const auto& f : files)
            entries.add ({ f.getFileNameWithoutExtension(), "User", "Your preset", -1, f });
    }

    for (int k = 0; k < entries.size(); ++k)
        if (entries[k].name == previous) { currentIndex = k; break; }
    sendChangeMessage();
}

String PresetManager::getCurrentName() const
{
    const auto stateName = proc.apvts.state.getProperty (GyreProcessor::kPresetNameProp).toString();
    if (stateName.isNotEmpty()) return stateName;
    return isPositiveAndBelow (currentIndex, entries.size()) ? entries[currentIndex].name : String ("Init");
}

String PresetManager::getCurrentDescription() const
{
    if (isPositiveAndBelow (currentIndex, entries.size()) && entries[currentIndex].name == getCurrentName())
        return entries[currentIndex].description;
    return "Your own current. Turn the macros, switch to Rise for the Vortex, or try Whirl and Anchor.";
}

void PresetManager::step (int delta)
{
    if (entries.isEmpty()) return;
    load ((currentIndex + delta + entries.size()) % entries.size());
}

void PresetManager::applyTree (const ValueTree& tree, const String& name)
{
    proc.undo.beginNewTransaction ("Load " + name);
    auto t = tree.createCopy();
    t.setProperty (GyreProcessor::kPresetNameProp, name, nullptr);
    proc.applyPatchState (t, true);
}

void PresetManager::load (int index)
{
    if (! isPositiveAndBelow (index, entries.size())) return;
    const auto& e = entries.getReference (index);

    if (e.factoryIndex >= 0)
        applyTree (buildFactoryPatch (factoryPresets()[(size_t) e.factoryIndex]), e.name);
    else if (auto xml = parseXML (e.file))
    {
        auto tree = ValueTree::fromXml (*xml);
        if (tree.hasType (proc.apvts.state.getType()))
            applyTree (tree, e.name);
    }

    currentIndex = index;
    sendChangeMessage();
}

ValueTree PresetManager::buildFactoryPatch (const FactoryPreset& fp) const
{
    ValueTree t (proc.apvts.state.getType());

    std::array<float, kNumParams> v {};
    for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = def (i).def;
    for (const auto& [p, val] : fp.values) v[(size_t) idx (p)] = val;

    for (int i = 0; i < kNumParams; ++i)
    {
        ValueTree c ("PARAM");
        c.setProperty ("id", def (i).id, nullptr);
        c.setProperty ("value", v[(size_t) i], nullptr);
        t.appendChild (c, nullptr);
    }

    // Matrix: the standard macro kit for this patch, then the preset's own routes.
    std::vector<Route> routes;
    if (fp.macroKit) routes = macroKit (v);
    routes.insert (routes.end(), fp.routes.begin(), fp.routes.end());
    jassert (routes.size() <= (size_t) kMatrixSlots);

    ValueTree matrix (GyreProcessor::kMatrixType);
    for (int s = 0; s < kMatrixSlots; ++s)
    {
        ValueTree slot ("SLOT");
        const bool has = s < (int) routes.size();
        slot.setProperty ("src", has ? (int) routes[(size_t) s].src : 0, nullptr);
        slot.setProperty ("dst", has ? String (def (routes[(size_t) s].dst).id) : String(), nullptr);
        slot.setProperty ("amt", has ? routes[(size_t) s].amount : 0.0f, nullptr);
        matrix.appendChild (slot, nullptr);
    }
    t.appendChild (matrix, nullptr);
    return t;
}

bool PresetManager::saveUserPreset (const String& rawName)
{
    const auto name = File::createLegalFileName (rawName.trim());
    if (name.isEmpty()) return false;
    auto folder = getUserPresetFolder();
    if (! folder.createDirectory()) return false;

    auto state = proc.getPatchState();
    state.setProperty (GyreProcessor::kPresetNameProp, name, nullptr);
    auto xml = state.createXml();
    const auto file = folder.getChildFile (name + kExtension);
    if (xml == nullptr || ! xml->writeTo (file)) return false;

    proc.apvts.state.setProperty (GyreProcessor::kPresetNameProp, name, nullptr);
    refreshUserPresets();
    for (int k = 0; k < entries.size(); ++k)
        if (entries[k].file == file) { currentIndex = k; break; }
    sendChangeMessage();
    return true;
}

// ---------------------------------------------------------------------------
// "Spin": a random current that is always musical and never runs away.
void PresetManager::randomize (std::uint32_t seed)
{
    Random rng ((int64) seed * 7919 + 17);
    auto rf = [&] (float a, float b) { return a + rng.nextFloat() * (b - a); };
    auto ri = [&] (int n) { return rng.nextInt (n); };
    auto chance = [&] (float p) { return rng.nextFloat() < p; };

    FactoryPreset fp { "Spun", "Random", "A random current. Turn the macros, or try Whirl and Anchor.", {}, {} };
    auto& v = fp.values;

    // Core.
    const int character = ri (4);
    v.push_back ({ P::character, (float) character });
    v.push_back ({ P::stages, (float) (1 + ri (7)) });                          // 4 .. 20 stages
    v.push_back ({ P::blend, (float) (chance (0.8f) ? 0 : 1 + ri (2)) });
    v.push_back ({ P::freq, std::exp (rf (std::log (300.0f), std::log (2500.0f))) });
    v.push_back ({ P::spread, character == 2 ? rf (0.3f, 0.7f) : rf (0.0f, 0.4f) });
    const float fb = rf (0.1f, 0.75f) * (chance (0.25f) ? -1.0f : 1.0f);
    v.push_back ({ P::feedback, fb });
    v.push_back ({ P::drive, chance (0.6f) ? 0.0f : rf (0.1f, 0.5f) });
    v.push_back ({ P::tone, chance (0.5f) ? 0.0f : rf (-0.5f, 0.5f) });
    v.push_back ({ P::keel, chance (0.5f) ? 20.0f : rf (80.0f, 220.0f) });

    // Motion: mostly Swing, sometimes the Vortex.
    const float m = rng.nextFloat();
    const int motion = m < 0.7f ? 0 : (m < 0.85f ? 1 : 2);
    v.push_back ({ P::motion, (float) motion });
    v.push_back ({ P::depth, motion == 0 ? rf (1.5f, 4.5f) : rf (3.5f, 6.0f) });
    const bool sync = chance (0.5f);
    v.push_back ({ P::curSync, sync ? 1.0f : 0.0f });
    if (motion == 0)
    {
        static constexpr int shapes[] = { 0, 0, 1, 1, 2, 4, 5, 6, 7, 7 };
        v.push_back ({ P::curShape, (float) shapes[ri (10)] });
    }
    v.push_back ({ P::curRate, motion == 0 ? std::exp (rf (std::log (0.08f), std::log (2.5f))) : rf (0.04f, 0.3f) });
    static constexpr int divs[] = { dsp::Div::bars2, dsp::Div::bar1, dsp::Div::d2, dsp::Div::d4, dsp::Div::d8, dsp::Div::d16 };
    v.push_back ({ P::curDiv, (float) (motion == 0 ? divs[ri (6)] : divs[ri (2)]) });
    v.push_back ({ P::stereoMode, chance (0.2f) ? 1.0f : 0.0f });
    v.push_back ({ P::stereoPhase, rf (0.0f, 180.0f) });
    v.push_back ({ P::envAmount, chance (0.7f) ? 0.0f : rf (-0.6f, 0.6f) });

    // A fresh step pattern, in case Steps was picked.
    const int count = 4 + 4 * ri (4);
    v.push_back ({ P::stepCount, (float) count });
    v.push_back ({ P::stepGlide, rf (0.05f, 0.7f) });
    for (int s = 0; s < kNumSteps; ++s) v.push_back ({ stepParam (s), rng.nextFloat() });

    // One signature LFO route.
    v.push_back ({ P::lfo1Shape, (float) ri (7) });
    v.push_back ({ P::lfo1Rate, rf (0.05f, 0.5f) });
    static constexpr P targets[] = { P::freq, P::feedback, P::spread, P::stereoPhase, P::tone };
    fp.routes.push_back ({ Src::lfo1, targets[ri (5)], rf (0.05f, 0.15f) * (rng.nextBool() ? 1.0f : -1.0f) });

    // 1.1 (drawn last, so everything above rolls as it did in 1.0): now and then the
    // sweep plays your key, or hits play the sweep.
    if (chance (0.22f))
    {
        static constexpr int scales[] = { 0, 1, 2, 3, 3, 10 };
        v.push_back ({ P::tuneOn, 1.0f });
        v.push_back ({ P::tuneScale, (float) scales[ri (6)] });
        v.push_back ({ P::tuneGlide, rf (0.3f, 0.9f) });
        v.push_back ({ P::feedback, (fb < 0.0f ? -1.0f : 1.0f) * jmax (0.6f, std::abs (fb)) });   // it needs resonance to sing
    }
    if (chance (0.18f))
    {
        v.push_back ({ P::strikeMode, (float) (1 + ri (3)) });
        v.push_back ({ P::strikeAmount, rf (0.8f, 2.5f) * (rng.nextBool() ? 1.0f : -1.0f) });
        v.push_back ({ P::strikeFall, rf (0.15f, 0.8f) });
    }

    // 1.2 (drawn after everything else, so 1.1 seeds roll as they did): now and then a
    // twin phaser, analogue wander, or a dry top end.
    if (chance (0.16f))
    {
        v.push_back ({ P::twinMode, (float) (1 + ri (2)) });
        v.push_back ({ P::twinStages, (float) ri (5) });                          // 2 .. 10 stages
        static constexpr float offsets[] = { -1.0f, 0.0f, 1.0f, 1.0f, 2.0f };
        v.push_back ({ P::twinOffset, offsets[ri (5)] });
        v.push_back ({ P::twinDir, chance (0.6f) ? 1.0f : 0.0f });
        v.push_back ({ P::twinMix, rf (0.6f, 1.0f) });
    }
    if (chance (0.25f))
    {
        v.push_back ({ P::wander, rf (0.2f, 0.6f) });
        v.push_back ({ P::wanderRate, rf (0.1f, 0.6f) });
    }
    if (chance (0.15f)) v.push_back ({ P::crown, rf (6000.0f, 12000.0f) });

    applyTree (buildFactoryPatch (fp), "Spun #" + String ((int) (seed % 10000)));
    currentIndex = -1;
    sendChangeMessage();
}

// ---------------------------------------------------------------------------
void PresetManager::setSlotState (int slot, const ValueTree& t)
{
    const ScopedLock sl (slotLock);
    slots[slot] = t;
}

void PresetManager::selectSlot (int slot)
{
    slot = slot == 0 ? 0 : 1;
    if (slot != activeSlot)
    {
        setSlotState (activeSlot, proc.getPatchState());
        if (! slots[slot].isValid()) setSlotState (slot, slots[activeSlot].createCopy());
        proc.undo.beginNewTransaction ("A/B");
        // One sound change: the slot's sound, the other slot for Morph, and Morph itself
        // moved to the slot you picked (0% = A, 100% = B), all swapped together.
        lowkei::SoundChangeGate::Scope change (proc.soundGate);
        proc.applyPatchState (slots[slot].createCopy(), true);
        activeSlot = slot;
        publish();
        proc.setParamReal (idx (P::abMorph), (float) slot);
    }
    else if (proc.morphHasOther())
        proc.setParamReal (idx (P::abMorph), (float) slot);   // back to this slot's own sound
    sendChangeMessage();
}

void PresetManager::copyActiveToOther()
{
    setSlotState (1 - activeSlot, proc.getPatchState());
    publish();
    sendChangeMessage();
}

void PresetManager::publish() { proc.publishCompare (slots[1 - activeSlot], activeSlot == 1); }

void PresetManager::writeCompare (ValueTree& root) const
{
    const ScopedLock sl (slotLock);
    const auto& other = slots[1 - activeSlot];
    if (! other.isValid()) return;
    ValueTree compare ("COMPARE");
    compare.setProperty ("active", activeSlot, nullptr);
    compare.appendChild (other.createCopy(), nullptr);
    root.appendChild (compare, nullptr);
}

void PresetManager::readCompare (const ValueTree& compare)
{
    const auto other = compare.getChild (0);
    {
        const ScopedLock sl (slotLock);
        const bool valid = other.isValid();   // not valid: a 1.0 project, or A/B never used
        activeSlot = valid ? jlimit (0, 1, (int) compare.getProperty ("active", 0)) : 0;
        slots[activeSlot] = {};
        slots[1 - activeSlot] = valid ? other.createCopy() : ValueTree();
    }
    // The other slot reaches the audio thread with a sound change, like any loaded state.
    if (other.isValid() || proc.morphHasOther())
    {
        lowkei::SoundChangeGate::Scope change (proc.soundGate);
        publish();
    }
    sendChangeMessage();
}

void PresetManager::restoreSelectionFromState()
{
    const auto name = proc.apvts.state.getProperty (GyreProcessor::kPresetNameProp).toString();
    for (int k = 0; k < entries.size(); ++k)
        if (entries[k].name == name) { currentIndex = k; break; }
    sendChangeMessage();
}

} // namespace gyre
