#include "PresetManager.h"
#include "../PluginProcessor.h"

namespace gyre
{
using namespace juce;

PresetManager::PresetManager (GyreProcessor& p) : proc (p)
{
    refreshUserPresets();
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

    applyTree (buildFactoryPatch (fp), "Spun #" + String ((int) (seed % 10000)));
    currentIndex = -1;
    sendChangeMessage();
}

// ---------------------------------------------------------------------------
void PresetManager::selectSlot (int slot)
{
    slot = slot == 0 ? 0 : 1;
    if (slot == activeSlot) return;
    slots[activeSlot] = proc.getPatchState();
    if (! slots[slot].isValid()) slots[slot] = slots[activeSlot].createCopy();
    proc.undo.beginNewTransaction ("A/B");
    proc.applyPatchState (slots[slot].createCopy(), true);
    activeSlot = slot;
    sendChangeMessage();
}

void PresetManager::copyActiveToOther()
{
    slots[1 - activeSlot] = proc.getPatchState();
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
