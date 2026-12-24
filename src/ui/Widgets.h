#pragma once
// Gyre-specific controls built on Controls.h:
//   SyncedRate     - a Rate knob that becomes a Division menu when Sync is on
//   PerformButton  - WHIRL / ANCHOR: HOLD (momentary) or LATCH (toggle), with
//                    the live ramp shown as a rising fill
//   PerformModeSwitch - the HOLD | LATCH selector under a PerformButton
//   CharacterPicker - four one-click character tiles with small glyphs
//   MacroBank      - the four macros, with how many targets each one moves
//   StepEditor     - the 16-step pattern: drag the bars, live playhead

#include "Controls.h"

namespace gyre
{

// ---------------------------------------------------------------------------
class SyncedRate : public juce::Component
{
public:
    SyncedRate (GyreProcessor& p, P rate, P sync, P division, juce::Colour accent, juce::String legend = {})
        : knob (p, rate, accent, Knob::Size::medium, legend), div (p.apvts, division, accent, legend.isNotEmpty() ? legend : juce::String ("Rate"))
    {
        addAndMakeVisible (knob);
        addChildComponent (div);
        auto* sp = p.apvts.getParameter (def (sync).id);
        attachment = std::make_unique<juce::ParameterAttachment> (*sp, [this] (float v)
        {
            synced = v > 0.5f;
            knob.setVisible (! synced);
            div.setVisible (synced);
        });
        attachment->sendInitialUpdate();
    }
    void tick() { knob.tick(); }
    void resized() override
    {
        knob.setBounds (getLocalBounds());
        div.setBounds (getLocalBounds().withSizeKeepingCentre (getWidth(), juce::jmin (getHeight(), 50)));
    }

private:
    Knob knob;
    ChoiceBox div;
    bool synced = false;
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

// ---------------------------------------------------------------------------
class PerformButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    PerformButton (GyreProcessor& p, P param, juce::String title_, juce::String latchProperty, juce::Colour accentColour,
                   std::function<float()> rampSource, juce::String holdHint, juce::String tip)
        : proc (p), index (idx (param)), title (std::move (title_)), latchProp (std::move (latchProperty)), accent (accentColour),
          ramp (std::move (rampSource)), hint (std::move (holdHint))
    {
        auto* prm = p.apvts.getParameter (def (param).id);
        attachment = std::make_unique<juce::ParameterAttachment> (*prm, [this] (float v) { engaged = v > 0.5f; repaint(); });
        attachment->sendInitialUpdate();
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip (tip);
    }

    bool isLatch() const { return ! momentary && (bool) proc.apvts.state.getProperty (latchProp, false); }
    void setLatch (bool l) { proc.apvts.state.setProperty (latchProp, l, nullptr); repaint(); }
    void setCompact (bool c) { compact = c; repaint(); }
    void setMomentaryOnly (bool m) { momentary = m; }   // no Latch (the STRIKE pad)

    void tick()
    {
        const float r = ramp ? ramp() : (engaged ? 1.0f : 0.0f);
        if (std::abs (r - level) > 0.002f || engaged) { level = r; pulse += 0.12f; repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (3.0f);
        const float glowAmt = level * (0.6f + 0.4f * std::sin (pulse) * (engaged ? 1.0f : 0.0f));
        theme::glow (g, r.getCentre(), r.getWidth() * 0.6f, accent, 0.08f + 0.4f * glowAmt);

        g.setColour (theme::screen);
        g.fillRoundedRectangle (r, 10.0f);
        {
            juce::Graphics::ScopedSaveState s (g);
            juce::Path clip;
            clip.addRoundedRectangle (r, 10.0f);
            g.reduceClipRegion (clip);
            auto fill = r.withTop (r.getBottom() - r.getHeight() * level);
            juce::ColourGradient grad (accent, fill.getX(), fill.getY(), accent.darker (1.2f), fill.getX(), r.getBottom(), false);
            g.setGradientFill (grad);
            g.fillRect (fill);
        }
        g.setColour (engaged ? accent : theme::edge);
        g.drawRoundedRectangle (r, 10.0f, engaged ? 2.0f : 1.2f);

        const bool lit = level > 0.55f;
        auto t = r.reduced (r.getWidth() < 110.0f ? 2.0f : 8.0f, 8.0f);   // narrow pads need the room
        if (compact)
        {
            theme::legend (g, title, t, lit ? juce::Colour (0xff031214) : theme::text, juce::jmin (17.0f, r.getHeight() * 0.38f),
                           juce::Justification::centred, true, 0.22f);
            return;
        }
        theme::legend (g, title, t.removeFromTop (t.getHeight() * 0.6f), lit ? juce::Colour (0xff031214) : theme::text,
                       juce::jmin (22.0f, r.getHeight() * 0.24f, r.getWidth() * 0.15f), juce::Justification::centredBottom, true, 0.24f);
        theme::legend (g, isLatch() ? "Latch  -  click" : hint, t, lit ? juce::Colour (0xff031214) : theme::textDim, juce::jmin (10.5f, r.getWidth() * 0.12f),
                       juce::Justification::centredTop);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { showMenu(); return; }
        if (isLatch()) attachment->setValueAsCompleteGesture (engaged ? 0.0f : 1.0f);
        else           attachment->setValueAsCompleteGesture (1.0f);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu() && ! isLatch()) attachment->setValueAsCompleteGesture (0.0f);
    }

    std::function<void()> onModeChange;

private:
    void showMenu()
    {
        juce::PopupMenu m;
        if (! momentary)
        {
            m.addItem (1, "Hold (momentary)", true, ! isLatch());
            m.addItem (2, "Latch (toggle)", true, isLatch());
        }
        midimenu::add (m, proc, index);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [this] (int r)
        {
            if (r <= 0 || midimenu::handle (r, proc, index)) return;
            if (r == 1) setLatch (false);
            if (r == 2) setLatch (true);
            if (r > 0 && onModeChange) onModeChange();
        });
    }

    GyreProcessor& proc;
    int index;
    juce::String title, latchProp;
    juce::Colour accent;
    std::function<float()> ramp;
    juce::String hint;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    bool engaged = false, compact = false, momentary = false;
    float level = 0.0f, pulse = 0.0f;
};

class PerformModeSwitch : public juce::Component
{
public:
    explicit PerformModeSwitch (PerformButton& b) : button (b)
    {
        for (auto* t : { &hold, &latch }) { addAndMakeVisible (t); t->setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        hold.onClick = [this] { button.setLatch (false); refresh(); };
        latch.onClick = [this] { button.setLatch (true); refresh(); };
        hold.setTooltip ("Engaged only while the button is held");
        latch.setTooltip ("Toggles on and off with each click");
        button.onModeChange = [this] { refresh(); };
        refresh();
    }
    void resized() override
    {
        auto r = getLocalBounds();
        hold.setBounds (r.removeFromLeft (r.getWidth() / 2).reduced (2, 0));
        latch.setBounds (r.reduced (2, 0));
    }
    void refresh()
    {
        hold.setToggleState (! button.isLatch(), juce::dontSendNotification);
        latch.setToggleState (button.isLatch(), juce::dontSendNotification);
    }

private:
    PerformButton& button;
    juce::TextButton hold { "HOLD" }, latch { "LATCH" };
};

// ---------------------------------------------------------------------------
class CharacterPicker : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit CharacterPicker (GyreProcessor& p, int columns = 4) : cols (columns)
    {
        auto* prm = p.apvts.getParameter (def (P::character).id);
        attachment = std::make_unique<juce::ParameterAttachment> (*prm, [this] (float v) { selected = juce::roundToInt (v); repaint(); });
        attachment->sendInitialUpdate();
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip (def (P::character).help);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& names = Choices::characters;
        for (int i = 0; i < names.size(); ++i)
        {
            auto r = tile (i).reduced (3.0f);
            const bool on = i == selected, hov = i == hovered;
            const auto accent = theme::section (0);
            g.setColour (on ? accent.withAlpha (0.16f) : theme::well);
            g.fillRoundedRectangle (r, 6.0f);
            g.setColour (on ? accent : (hov ? theme::edge.brighter (0.4f) : theme::edge));
            g.drawRoundedRectangle (r, 6.0f, on ? 1.6f : 1.0f);

            auto icon = r.reduced (8.0f, 6.0f).withTrimmedBottom (16.0f);
            g.setColour (on ? accent : theme::textDim);
            g.strokePath (glyph (i, icon), juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            theme::legend (g, names[i], r.removeFromBottom (17.0f), on ? theme::text : theme::textDim, 10.0f,
                           juce::Justification::centred, true, 0.06f);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { const int h = indexAt (e.position); if (h != hovered) { hovered = h; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override  { hovered = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = indexAt (e.position);
        if (i >= 0 && i != selected) attachment->setValueAsCompleteGesture ((float) i);
    }

private:
    // Small drawings: Clean = a pure wave, Classic = a warm (rounded-off) wave,
    // Vibe = a lamp with its glow, Deep = two waves an octave apart.
    static juce::Path glyph (int i, juce::Rectangle<float> r)
    {
        juce::Path p;
        const float cx = r.getCentreX(), cy = r.getCentreY(), w = r.getWidth(), h = r.getHeight() * 0.42f;
        auto wave = [&] (float cycles, float amp, float yOff, float soft)
        {
            for (int k = 0; k <= 48; ++k)
            {
                const float t = (float) k / 48.0f;
                float s = std::sin (t * cycles * juce::MathConstants<float>::twoPi);
                if (soft > 0.0f) s = std::tanh (soft * s) / std::tanh (soft);
                const float x = r.getX() + t * w, y = cy + yOff - amp * s;
                if (k == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
        };
        switch (i)
        {
            case 0: wave (1.5f, h, 0.0f, 0.0f); break;
            case 1: wave (1.5f, h, 0.0f, 2.2f); break;
            case 2:
            {
                const float rad = juce::jmin (w, r.getHeight()) * 0.22f;
                p.addEllipse (cx - rad, cy - rad * 1.2f, rad * 2.0f, rad * 2.0f);
                p.startNewSubPath (cx - rad * 0.5f, cy + rad * 0.85f);
                p.lineTo (cx + rad * 0.5f, cy + rad * 0.85f);
                for (int k = 0; k < 6; ++k)
                {
                    const float a = juce::MathConstants<float>::pi * (-0.1f - 0.16f * (float) k);
                    p.startNewSubPath (cx + std::cos (a) * rad * 1.45f, cy - rad * 0.2f + std::sin (a) * rad * 1.45f);
                    p.lineTo (cx + std::cos (a) * rad * 1.9f, cy - rad * 0.2f + std::sin (a) * rad * 1.9f);
                }
                break;
            }
            default:
                wave (1.0f, h * 0.55f, -h * 0.55f, 0.0f);
                wave (2.0f, h * 0.55f, h * 0.55f, 0.0f);
                break;
        }
        return p;
    }

    juce::Rectangle<float> tile (int i) const
    {
        const int rows = (Choices::characters.size() + cols - 1) / cols;
        const float w = (float) getWidth() / (float) cols, h = (float) getHeight() / (float) rows;
        return { (float) (i % cols) * w, (float) (i / cols) * h, w, h };
    }
    int indexAt (juce::Point<float> p) const
    {
        for (int i = 0; i < Choices::characters.size(); ++i) if (tile (i).contains (p)) return i;
        return -1;
    }

    int cols;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    int selected = 0, hovered = -1;
};

// ---------------------------------------------------------------------------
class MacroBank : public juce::Component
{
public:
    MacroBank (GyreProcessor& p, Knob::Size size) : proc (p)
    {
        for (int k = 0; k < kNumMacros; ++k)
        {
            knobs.push_back (std::make_unique<Knob> (p, (P) (idx (P::macro1) + k), theme::aqua, size, kMacroNames[k]));
            addAndMakeVisible (*knobs.back());
        }
    }
    void tick()
    {
        for (auto& k : knobs) k->tick();
        for (int k = 0; k < kNumMacros; ++k)
        {
            int n = 0;
            for (int s = 0; s < kMatrixSlots; ++s)
            {
                const auto sl = proc.getSlot (s);
                if (sl.isActive() && (int) sl.src == (int) Src::macro1 + k) ++n;
            }
            if (n != counts[(size_t) k]) { counts[(size_t) k] = n; repaint(); }
        }
    }
    void paint (juce::Graphics& g) override
    {
        for (int k = 0; k < kNumMacros; ++k)
        {
            auto r = knobs[(size_t) k]->getBounds().toFloat();
            g.setColour (theme::textFaint);
            g.setFont (theme::font (10.5f));
            const int n = counts[(size_t) k];
            g.drawText (n == 0 ? juce::String ("not assigned") : juce::String (n) + (n == 1 ? " target" : " targets"),
                        r.withY (r.getBottom()).withHeight (14.0f), juce::Justification::centred, false);
        }
    }
    void resized() override
    {
        auto r = getLocalBounds();
        const int cw = r.getWidth() / 2, rh = r.getHeight() / 2;
        for (int k = 0; k < kNumMacros; ++k)
            knobs[(size_t) k]->setBounds (juce::Rectangle<int> (r.getX() + (k % 2) * cw, r.getY() + (k / 2) * rh, cw, rh - 14).reduced (6, 2));
    }

private:
    GyreProcessor& proc;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::array<int, kNumMacros> counts { -1, -1, -1, -1 };
};

// ---------------------------------------------------------------------------
// The step pattern. Drag across the bars to draw; double-click a bar to reset it.
// Bars past Step Count are dimmed; the playing step glows while Steps runs.
class StepEditor : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit StepEditor (GyreProcessor& p) : proc (p)
    {
        setMouseCursor (juce::MouseCursor::CrosshairCursor);
        setTooltip ("Step pattern: drag across the bars to draw where the notches sit on each step. "
                    "Plays when the Current's shape is Steps (each step lasts one division)");
    }

    void tick()
    {
        bool dirty = false;
        for (int i = 0; i < kNumSteps; ++i)
        {
            const float v = proc.apvts.getRawParameterValue (def (stepParam (i)).id)->load();
            if (v != values[(size_t) i]) { values[(size_t) i] = v; dirty = true; }
        }
        const int c = juce::roundToInt (proc.apvts.getRawParameterValue (def (P::stepCount).id)->load());
        const int pl = proc.uiStep.load();
        if (c != count || pl != playing) { count = c; playing = pl; dirty = true; }
        if (dirty) repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (theme::screen);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (theme::edge);
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
        const auto accent = theme::section (2);
        auto area = r.reduced (8.0f, 8.0f);
        g.setColour (theme::edge.withAlpha (0.5f));
        for (int k = 1; k < 4; ++k)
            g.drawHorizontalLine ((int) (area.getY() + area.getHeight() * (float) k / 4.0f), area.getX(), area.getRight());
        const float bw = area.getWidth() / (float) kNumSteps;
        for (int i = 0; i < kNumSteps; ++i)
        {
            const bool used = i < count;
            auto bar = juce::Rectangle<float> (area.getX() + bw * (float) i, area.getY(), bw, area.getHeight()).reduced (2.0f, 0.0f);
            const float h = juce::jmax (2.0f, bar.getHeight() * values[(size_t) i]);
            auto fill = bar.withTop (bar.getBottom() - h);
            if (i == playing) theme::glow (g, fill.getCentre(), bw * 1.4f, accent, 0.35f);
            g.setColour (used ? (i == playing ? accent.brighter (0.4f) : accent.withAlpha (0.75f)) : theme::edge);
            g.fillRoundedRectangle (fill, 2.5f);
            g.setColour (used ? theme::textDim : theme::textFaint);
            g.setFont (theme::font (9.5f));
            g.drawText (juce::String (i + 1), bar.removeFromBottom (12.0f).translated (0.0f, 12.0f), juce::Justification::centred, false);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        proc.undo.beginNewTransaction ("Draw steps");
        lastStep = -1;
        draw (e.position);
    }
    void mouseDrag (const juce::MouseEvent& e) override { draw (e.position); }
    void mouseUp (const juce::MouseEvent&) override { lastStep = -1; }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int i = stepAt (e.position.x);
        if (auto* prm = proc.apvts.getParameter (def (stepParam (i)).id))
            setStep (*prm, prm->getDefaultValue());
    }

private:
    int stepAt (float x) const
    {
        const auto area = getLocalBounds().toFloat().reduced (8.0f, 8.0f);
        return juce::jlimit (0, kNumSteps - 1, (int) ((x - area.getX()) / (area.getWidth() / (float) kNumSteps)));
    }

    // Fills every step between the last one drawn and this one, so a fast drag leaves no gaps.
    void draw (juce::Point<float> pos)
    {
        const auto area = getLocalBounds().toFloat().reduced (8.0f, 8.0f);
        const int i = stepAt (pos.x);
        const float v = juce::jlimit (0.0f, 1.0f, (area.getBottom() - pos.y) / area.getHeight());
        const int from = lastStep < 0 ? i : lastStep;
        for (int k = juce::jmin (from, i); k <= juce::jmax (from, i); ++k)
            if (auto* prm = proc.apvts.getParameter (def (stepParam (k)).id))
                setStep (*prm, v);
        lastStep = i;
    }

    static void setStep (juce::RangedAudioParameter& prm, float v)
    {
        if (std::abs (prm.getValue() - v) < 1.0e-4f) return;
        prm.beginChangeGesture();
        prm.setValueNotifyingHost (v);
        prm.endChangeGesture();
    }

    GyreProcessor& proc;
    std::array<float, kNumSteps> values {};
    int count = 8, playing = -1, lastStep = -1;
};

} // namespace gyre
