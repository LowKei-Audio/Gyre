#pragma once
// The Pro view's four pages:
//   CORE   - character, stages, blend, the sweep range, feedback and colour
//   MOTION - the Current (Swing / Rise / Fall), stereo, envelope and the steps
//   MOD    - LFO 1, LFO 2, Envelope, Drift and the 16-slot matrix
//   GLOBAL - levels, output, performance settings, tempo, seed, about

#include "Widgets.h"

namespace gyre
{

// ---------------------------------------------------------------------------
// A titled panel with an optional power LED; children laid out in rows of
// equal-width cells.
class Panel : public juce::Component
{
public:
    Panel (juce::String titleText, juce::Colour accentColour, juce::Component* powerSwitch = nullptr)
        : title (std::move (titleText)), accent (accentColour), power (powerSwitch)
    {
        if (power != nullptr) addAndMakeVisible (*power);
    }

    void addRow (std::vector<juce::Component*> row, float weight = 1.0f)
    {
        for (auto* c : row) if (c != nullptr) addAndMakeVisible (c);
        rows.push_back ({ std::move (row), weight });
    }

    void paint (juce::Graphics& g) override
    {
        drawPanel (g, getLocalBounds().toFloat(), accent);
        if (power == nullptr)
            theme::legend (g, title, getLocalBounds().toFloat().reduced (16.0f, 10.0f).removeFromTop (20.0f), theme::text, 13.0f,
                           juce::Justification::centredLeft, true, 0.24f);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (12, 8);
        auto head = r.removeFromTop (26);
        if (power != nullptr) power->setBounds (head.removeFromLeft (180).withTrimmedLeft (4));
        r.removeFromTop (4);
        float total = 0.0f;
        for (auto& row : rows) total += row.weight;
        float y = (float) r.getY();
        for (auto& row : rows)
        {
            const float h = (float) r.getHeight() * row.weight / juce::jmax (0.001f, total);
            auto rr = juce::Rectangle<float> ((float) r.getX(), y, (float) r.getWidth(), h).toNearestInt();
            y += h;
            const int n = (int) row.cells.size();
            for (int i = 0; i < n; ++i)
                if (auto* c = row.cells[(size_t) i])
                    c->setBounds (rr.withX (rr.getX() + rr.getWidth() * i / n).withWidth (rr.getWidth() / n).reduced (3, 2));
        }
    }

private:
    struct Row { std::vector<juce::Component*> cells; float weight; };
    juce::String title;
    juce::Colour accent;
    juce::Component* power;
    std::vector<Row> rows;
};

// Owns knobs and other controls so pages can declare them in one line each.
class ControlStore
{
public:
    explicit ControlStore (GyreProcessor& p) : proc (p) {}

    Knob* knob (P p, juce::Colour c, juce::String legend = {}, Knob::Size s = Knob::Size::medium)
    {
        knobs.push_back (std::make_unique<Knob> (proc, p, c, s, legend));
        return knobs.back().get();
    }
    LedButton* led (P p, juce::Colour c, bool large = false, juce::String legend = {})
    {
        leds.push_back (std::make_unique<LedButton> (proc.apvts, p, c, large, legend));
        return leds.back().get();
    }
    ChoiceBox* choice (P p, juce::Colour c, juce::String legend = {})
    {
        choices.push_back (std::make_unique<ChoiceBox> (proc.apvts, p, c, legend));
        return choices.back().get();
    }
    juce::Component* segment (P p, juce::StringArray labels, juce::Colour c, juce::String legend = {}, int firstValue = 0)
    {
        segments.push_back (std::make_unique<SegmentSwitch> (proc.apvts, p, std::move (labels), c, firstValue));
        labelled.push_back (std::make_unique<Labelled> (legend.isNotEmpty() ? legend : juce::String (def (p).label), *segments.back()));
        return labelled.back().get();
    }
    juce::Component* withLegend (juce::Component& c, juce::String legend)
    {
        labelled.push_back (std::make_unique<Labelled> (legend, c));
        return labelled.back().get();
    }
    juce::Component* labelledLed (P p, juce::Colour c, juce::String legend = {})
    {
        auto* l = led (p, c, false, "On");
        labelled.push_back (std::make_unique<Labelled> (legend.isNotEmpty() ? legend : juce::String (def (p).label), *l));
        return labelled.back().get();
    }
    SyncedRate* rate (P r, P sync, P div, juce::Colour c, juce::String legend = {})
    {
        rates.push_back (std::make_unique<SyncedRate> (proc, r, sync, div, c, legend));
        return rates.back().get();
    }
    void tick()
    {
        for (auto& k : knobs) k->tick();
        for (auto& r : rates) r->tick();
    }
    Knob* findKnob (P p)
    {
        for (auto& k : knobs) if (k->paramIndex() == idx (p)) return k.get();
        return nullptr;
    }

private:
    GyreProcessor& proc;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<LedButton>> leds;
    std::vector<std::unique_ptr<ChoiceBox>> choices;
    std::vector<std::unique_ptr<SegmentSwitch>> segments;
    std::vector<std::unique_ptr<Labelled>> labelled;
    std::vector<std::unique_ptr<SyncedRate>> rates;
};

// ---------------------------------------------------------------------------
class CorePage : public juce::Component
{
public:
    explicit CorePage (GyreProcessor& p)
        : store (p), phaser ("Phaser", theme::section (0)), colour ("Colour", theme::section (0)), characters (p, 4)
    {
        const auto a = theme::section (0);
        phaser.addRow ({ &characters }, 0.75f);
        phaser.addRow ({ store.segment (P::stages, Choices::stages, a), store.segment (P::blend, Choices::blends, a) }, 0.55f);
        phaser.addRow ({ store.knob (P::freq, a), store.knob (P::depth, a), store.knob (P::spread, a), store.knob (P::feedback, a) });
        colour.addRow ({ store.knob (P::drive, a), store.knob (P::tone, a), store.knob (P::keel, a) });
        colour.addRow ({ nullptr }, 0.18f);
        colour.addRow ({ store.knob (P::mix, theme::global), store.knob (P::width, theme::global), store.knob (P::outGain, theme::global) });
        addAndMakeVisible (phaser);
        addAndMakeVisible (colour);
    }

    void tick() { store.tick(); }

    void resized() override
    {
        auto r = getLocalBounds();
        phaser.setBounds (r.removeFromLeft (r.getWidth() * 62 / 100));
        r.removeFromLeft (10);
        colour.setBounds (r);
    }

private:
    ControlStore store;
    Panel phaser, colour;
    CharacterPicker characters;
};

// ---------------------------------------------------------------------------
class MotionPage : public juce::Component
{
public:
    explicit MotionPage (GyreProcessor& p)
        : proc (p), store (p), currentP ("Current", theme::section (1)), envP ("Envelope", theme::section (1)),
          stepsP ("Steps", theme::section (2)), steps (p)
    {
        const auto m = theme::section (1), s = theme::section (2);
        currentP.addRow ({ store.segment (P::motion, Choices::motions, m), store.choice (P::curShape, m),
                           store.segment (P::stereoMode, Choices::stereoModes, m) }, 0.6f);
        currentP.addRow ({ store.labelledLed (P::curSync, m), store.rate (P::curRate, P::curSync, P::curDiv, m),
                           store.knob (P::stereoPhase, m), store.knob (P::depth, m), store.knob (P::freq, m) });
        envP.addRow ({ store.knob (P::envAmount, m), store.knob (P::envAttack, m), store.knob (P::envRelease, m), store.knob (P::envGain, m, "Gain") });
        stepsP.addRow ({ &steps }, 1.4f);
        stepsP.addRow ({ store.knob (P::stepCount, s), store.knob (P::stepGlide, s), nullptr, nullptr, nullptr, nullptr }, 0.9f);
        for (auto* x : { &currentP, &envP, &stepsP }) addAndMakeVisible (x);
    }

    void tick()
    {
        store.tick();
        steps.tick();
        // The shape only matters in Swing.
        const int motion = juce::roundToInt (proc.apvts.getRawParameterValue (def (P::motion).id)->load());
        if (motion != lastMotion)
        {
            lastMotion = motion;
            for (auto* c : currentP.getChildren())
                if (auto* cb = dynamic_cast<ChoiceBox*> (c)) cb->setEnabled (motion == 0);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto top = r.removeFromTop (r.getHeight() * 45 / 100);
        currentP.setBounds (top.removeFromLeft (top.getWidth() * 62 / 100));
        top.removeFromLeft (10);
        envP.setBounds (top);
        r.removeFromTop (10);
        stepsP.setBounds (r);
    }

private:
    GyreProcessor& proc;
    ControlStore store;
    Panel currentP, envP, stepsP;
    StepEditor steps;
    int lastMotion = -1;
};

// ---------------------------------------------------------------------------
// Live meter for a modulation source (bipolar or 0..1).
class SourceMeter : public juce::Component
{
public:
    SourceMeter (std::function<float()> fn, bool bipolarSource, juce::Colour c) : get (std::move (fn)), bipolar (bipolarSource), colour (c) {}
    void tick() { const float v = get(); if (std::abs (v - value) > 0.003f) { value = v; repaint(); } }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().withSizeKeepingCentre ((float) getWidth(), 8.0f);
        g.setColour (theme::well);
        g.fillRoundedRectangle (r, 4.0f);
        const float zero = bipolar ? r.getCentreX() : r.getX();
        const float x = bipolar ? r.getCentreX() + 0.5f * r.getWidth() * juce::jlimit (-1.0f, 1.0f, value)
                                : r.getX() + r.getWidth() * juce::jlimit (0.0f, 1.0f, value);
        g.setColour (colour);
        g.fillRoundedRectangle (juce::Rectangle<float> (juce::jmin (zero, x), r.getY(), juce::jmax (2.0f, std::abs (x - zero)), r.getHeight()), 4.0f);
    }

private:
    std::function<float()> get;
    bool bipolar;
    juce::Colour colour;
    float value = 0.0f;
};

// One matrix slot: [n] [source] [destination] [amount] [x]
class MatrixRow : public juce::Component
{
public:
    MatrixRow (GyreProcessor& p, int slotIndex) : proc (p), slot (slotIndex)
    {
        for (auto* b : { &srcBtn, &dstBtn, &clearBtn }) { addAndMakeVisible (b); b->setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        amount.setSliderStyle (juce::Slider::LinearHorizontal);
        amount.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        amount.setRange (-1.0, 1.0, 0.001);
        amount.setDoubleClickReturnValue (true, 0.0);
        amount.setColour (juce::Slider::trackColourId, theme::aqua);
        amount.setPopupDisplayEnabled (true, true, nullptr);
        amount.textFromValueFunction = [] (double v) { return (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v * 100.0)) + "%"; };
        addAndMakeVisible (amount);
        amount.onDragStart = [this] { proc.undo.beginNewTransaction ("Mod amount"); };
        amount.onValueChange = [this]
        {
            auto s = proc.getSlot (slot);
            if (std::abs (s.amount - (float) amount.getValue()) < 1.0e-4f) return;
            s.amount = (float) amount.getValue();
            proc.setSlot (slot, s);
        };
        srcBtn.onClick = [this] { showSourceMenu(); };
        dstBtn.onClick = [this] { showDestMenu(); };
        clearBtn.onClick = [this] { proc.undo.beginNewTransaction ("Clear slot"); proc.setSlot (slot, {}); };
        srcBtn.setTooltip ("Modulation source");
        dstBtn.setTooltip ("What it moves");
        amount.setTooltip ("How far, in either direction (double-click: 0)");
        clearBtn.setTooltip ("Clear this slot");
        refresh();
    }

    void refresh()
    {
        const auto s = proc.getSlot (slot);
        srcBtn.setButtonText (sourceNames()[(int) s.src]);
        dstBtn.setButtonText (s.dst >= 0 ? juce::String (def (s.dst).name) : juce::String ("-"));
        if (! amount.isMouseButtonDown()) amount.setValue (s.amount, juce::dontSendNotification);
        active = s.isActive();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (active ? theme::aqua : theme::textFaint);
        g.setFont (theme::font (12.0f, true));
        g.drawText (juce::String (slot + 1), getLocalBounds().removeFromLeft (24), juce::Justification::centred, false);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (0, 2);
        r.removeFromLeft (26);
        clearBtn.setBounds (r.removeFromRight (26));
        r.removeFromRight (6);
        srcBtn.setBounds (r.removeFromLeft (104));
        r.removeFromLeft (6);
        dstBtn.setBounds (r.removeFromLeft (r.getWidth() * 55 / 100));
        r.removeFromLeft (6);
        amount.setBounds (r);
    }

private:
    void showSourceMenu()
    {
        juce::PopupMenu m;
        for (int s = 0; s < kNumSources; ++s) m.addItem (s + 1, sourceNames()[s], true, (int) proc.getSlot (slot).src == s);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (srcBtn), [this] (int r)
        {
            if (r <= 0) return;
            auto s = proc.getSlot (slot);
            s.src = (Src) (r - 1);
            if (s.src != Src::none && s.amount == 0.0f) s.amount = 0.25f;
            proc.undo.beginNewTransaction ("Mod source");
            proc.setSlot (slot, s);
        });
    }

    void showDestMenu()
    {
        juce::PopupMenu m;
        auto addGroup = [&] (const juce::String& name, int first, int last)
        {
            juce::PopupMenu sub;
            for (int i = first; i <= last; ++i)
                if (def (i).modulatable) sub.addItem (i + 1, def (i).name, true, proc.getSlot (slot).dst == i);
            m.addSubMenu (name, sub);
        };
        for (const auto& sec : kSections) addGroup (sec.name, idx (sec.first), idx (sec.last));
        m.addSeparator();
        m.addItem (100000, "None");
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (dstBtn), [this] (int r)
        {
            if (r <= 0) return;
            auto s = proc.getSlot (slot);
            s.dst = r == 100000 ? -1 : r - 1;
            if (s.dst >= 0 && s.src == Src::none) s.src = Src::lfo1;
            if (s.dst >= 0 && s.amount == 0.0f) s.amount = 0.25f;
            proc.undo.beginNewTransaction ("Mod destination");
            proc.setSlot (slot, s);
        });
    }

    GyreProcessor& proc;
    int slot;
    juce::TextButton srcBtn, dstBtn, clearBtn { "x" };
    juce::Slider amount;
    bool active = false;
};

class ModPage : public juce::Component
{
public:
    explicit ModPage (GyreProcessor& p)
        : proc (p), store (p),
          lfo1 ("LFO 1", theme::section (3)), lfo2 ("LFO 2", theme::section (3)), envP ("Envelope", theme::section (3)),
          driftP ("Drift", theme::section (3)), matrix ("Modulation Matrix", theme::section (3)),
          m1 ([&p] { return p.uiLfo[0].load(); }, true, theme::section (3)), m2 ([&p] { return p.uiLfo[1].load(); }, true, theme::section (3)),
          m3 ([&p] { return p.uiEnv.load(); }, false, theme::section (3)), m4 ([&p] { return p.uiDrift.load(); }, true, theme::section (3))
    {
        const auto c = theme::section (3);
        lfo1.addRow ({ store.choice (P::lfo1Shape, c), store.labelledLed (P::lfo1Sync, c), store.rate (P::lfo1Rate, P::lfo1Sync, P::lfo1Div, c) });
        lfo1.addRow ({ &m1 }, 0.25f);
        lfo2.addRow ({ store.choice (P::lfo2Shape, c), store.labelledLed (P::lfo2Sync, c), store.rate (P::lfo2Rate, P::lfo2Sync, P::lfo2Div, c) });
        lfo2.addRow ({ &m2 }, 0.25f);
        envP.addRow ({ store.knob (P::envAttack, c), store.knob (P::envRelease, c), store.knob (P::envGain, c, "Gain") });
        envP.addRow ({ &m3 }, 0.25f);
        driftP.addRow ({ store.knob (P::driftRate, c), store.knob (P::driftSmooth, c), nullptr });
        driftP.addRow ({ &m4 }, 0.25f);

        for (int i = 0; i < kMatrixSlots; ++i)
        {
            rows.push_back (std::make_unique<MatrixRow> (p, i));
            matrix.addAndMakeVisible (*rows.back());
        }
        clearAll.onClick = [this]
        {
            proc.undo.beginNewTransaction ("Clear matrix");
            proc.clearMatrix();
        };
        clearAll.setTooltip ("Clear every modulation slot (macros included)");
        matrix.addAndMakeVisible (clearAll);

        for (auto* x : { &lfo1, &lfo2, &envP, &driftP, &matrix }) addAndMakeVisible (x);
    }

    void tick()
    {
        store.tick();
        for (auto* m : { &m1, &m2, &m3, &m4 }) m->tick();
        if (++refreshCounter % 6 == 0) for (auto& r : rows) r->refresh();
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto left = r.removeFromLeft (360);
        const int h = (left.getHeight() - 30) / 4;
        for (auto* x : { &lfo1, &lfo2, &envP, &driftP })
        {
            x->setBounds (left.removeFromTop (h));
            left.removeFromTop (10);
        }
        r.removeFromLeft (10);
        matrix.setBounds (r);
        auto mr = r.withZeroOrigin().reduced (14, 10);
        clearAll.setBounds (mr.removeFromTop (24).removeFromRight (90));
        mr.removeFromTop (8);
        const int rh = mr.getHeight() / kMatrixSlots;
        for (auto& row : rows) row->setBounds (mr.removeFromTop (rh));
    }

private:
    GyreProcessor& proc;
    ControlStore store;
    Panel lfo1, lfo2, envP, driftP, matrix;
    SourceMeter m1, m2, m3, m4;
    std::vector<std::unique_ptr<MatrixRow>> rows;
    juce::TextButton clearAll { "CLEAR ALL" };
    int refreshCounter = 0;
};

// ---------------------------------------------------------------------------
class GlobalPage : public juce::Component
{
public:
    explicit GlobalPage (GyreProcessor& p)
        : store (p), levels ("Levels & Output", theme::global), perform ("Performance", theme::whirl),
          timing ("Tempo & Random", theme::global), about ("About Gyre", theme::aqua)
    {
        const auto g = theme::global;
        levels.addRow ({ store.knob (P::inGain, g), store.knob (P::outGain, g), store.knob (P::mix, g), store.knob (P::width, g),
                         store.knob (P::bassMono, g), store.labelledLed (P::delta, g), store.labelledLed (P::limiter, g) });
        perform.addRow ({ store.knob (P::whirlTime, theme::whirl), store.knob (P::whirlDepth, theme::whirl) });
        timing.addRow ({ store.knob (P::tempo, g), store.knob (P::seed, g), store.labelledLed (P::clearStop, g) });
        for (auto* x : { &levels, &perform, &timing, &about }) addAndMakeVisible (x);
        about.addRow ({ &aboutText });
        aboutText.setText ("Gyre " JucePlugin_VersionString "  -  LowKei Audio\n\n"
                           "A phaser with a current. Swing sweeps the notches up and down; Rise and Fall are the Vortex, "
                           "a sweep that climbs or falls forever. Keel keeps the bass dry. Whirl spins the current up, "
                           "Anchor stops it where it is.\n\n"
                           "Right-click any knob to modulate it or assign it to a macro. Free Tempo drives synced motion "
                           "in the standalone app or when the host sends no tempo.",
                           juce::dontSendNotification);
        aboutText.setJustificationType (juce::Justification::topLeft);
        aboutText.setFont (theme::font (14.0f));
        aboutText.setColour (juce::Label::textColourId, theme::textDim);
    }

    void tick() { store.tick(); }

    void resized() override
    {
        auto r = getLocalBounds();
        auto top = r.removeFromTop (r.getHeight() / 2 - 5);
        levels.setBounds (top);
        r.removeFromTop (10);
        auto bl = r.removeFromLeft (r.getWidth() * 55 / 100);
        perform.setBounds (bl.removeFromTop (bl.getHeight() / 2 - 5));
        bl.removeFromTop (10);
        timing.setBounds (bl);
        r.removeFromLeft (10);
        about.setBounds (r);
    }

private:
    ControlStore store;
    Panel levels, perform, timing, about;
    juce::Label aboutText;
};

} // namespace gyre
