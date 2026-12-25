#pragma once
// The two faces of Gyre:
//   EasyView - the living gyre, character tiles, motion, the four main knobs,
//              Whirl and Anchor, and the four macros. Every preset plays from here.
//   ProView  - CORE / MOTION / PLAY / TWIN / MOD / GLOBAL pages for deep sound design, with
//              the gyre, Whirl, Anchor and the macros always in reach.

#include "Pages.h"
#include "GyreView.h"

namespace gyre
{

inline PerformButton* makeWhirl (GyreProcessor& p)
{
    return new PerformButton (p, P::whirl, "Whirl", "whirlLatch", theme::whirl, [&p] { return p.uiWhirl.load(); }, "Hold to spin up",
                              "Whirl: spins the current up like a speaker horn going fast, then coasts down (Whirl Time on GLOBAL). "
                              "HOLD = while pressed, LATCH = click on / off");
}
inline PerformButton* makeAnchor (GyreProcessor& p)
{
    return new PerformButton (p, P::anchor, "Anchor", "anchorLatch", theme::ice, [&p] { return p.uiAnchor.load(); }, "Hold to stop",
                              "Anchor: the sweep stops where it is, a fixed phaser, until released. HOLD = while pressed, LATCH = click on / off");
}

// ---------------------------------------------------------------------------
class EasyView : public juce::Component
{
public:
    explicit EasyView (GyreProcessor& p)
        : proc (p), store (p), characters (p, 4), gyreView (p), whirl (makeWhirl (p)), anchor (makeAnchor (p)),
          whirlMode (*whirl), anchorMode (*anchor), macros (p, Knob::Size::large)
    {
        const auto a = theme::section (0), m = theme::section (1);
        motion = store.segment (P::motion, Choices::motions, m);
        stages = store.choice (P::stages, a);
        blend = store.segment (P::blend, Choices::blends, a);
        speed = store.rate (P::curRate, P::curSync, P::curDiv, m, "Speed");
        depth = store.knob (P::depth, a);
        freq = store.knob (P::freq, a);
        feedback = store.knob (P::feedback, a);
        sync = store.labelledLed (P::curSync, m);
        shape = store.choice (P::curShape, m);
        phase = store.knob (P::stereoPhase, m);
        keel = store.knob (P::keel, a);
        tuneOn = store.labelledLed (P::tuneOn, theme::foam, "Tuned Sweep");
        tuneKey = store.choice (P::tuneKey, theme::foam);
        tuneScale = store.choice (P::tuneScale, theme::foam);
        strike = store.segment (P::strikeMode, Choices::strikeModes, theme::whirl, "Strike: on each hit");
        listen = store.segment (P::keySource, Choices::keySources, theme::whirl);
        mix = store.knob (P::mix, theme::global);
        output = store.knob (P::outGain, theme::global);
        // 1.2: Twin, Duck and Crown (Wander and the rest of each live on the TWIN page).
        twin = store.segment (P::twinMode, Choices::twinModes, theme::twin);
        duck = store.knob (P::duck, theme::twin, {}, Knob::Size::small);
        crown = store.knob (P::crown, theme::section (0), {}, Knob::Size::small);

        for (auto* c : std::initializer_list<juce::Component*> { &characters, motion, stages, blend, speed, depth, freq, feedback,
                                                                 sync, shape, phase, keel, tuneOn, tuneKey, tuneScale, strike, listen, &gyreView, whirl.get(), anchor.get(),
                                                                 &whirlMode, &anchorMode, &macros, mix, output, twin, duck, crown })
            addAndMakeVisible (c);
    }

    void tick()
    {
        store.tick();
        gyreView.tick();
        whirl->tick();
        anchor->tick();
        whirlMode.refresh();
        anchorMode.refresh();
        macros.tick();
        // The shape only matters in Swing.
        const int m = juce::roundToInt (proc.apvts.getRawParameterValue (def (P::motion).id)->load());
        shape->setEnabled (m == 0);
    }

    void paint (juce::Graphics& g) override
    {
        drawPanel (g, leftPanel.toFloat(), theme::section (0));
        drawPanel (g, rightPanel.toFloat(), theme::aqua);
        auto title = [&] (const char* s, juce::Rectangle<int> r)
        {
            theme::legend (g, s, r.toFloat(), theme::text, 13.0f, juce::Justification::centredLeft, true, 0.24f);
        };
        g.setColour (theme::edge.withAlpha (0.7f));   // the 1.1 block: play the sweep
        g.fillRect ((float) leftPanel.getX() + 20.0f, playLine, (float) leftPanel.getWidth() - 40.0f, 1.0f);
        title ("Phaser", leftPanel.reduced (18, 10).removeFromTop (22));
        title ("Macros", rightPanel.reduced (18, 10).removeFromTop (22));
        g.setColour (theme::edge.withAlpha (0.7f));   // the 1.2 row: Twin, Duck, Crown
        g.fillRect ((float) rightPanel.getX() + 20.0f, extraLine, (float) rightPanel.getWidth() - 40.0f, 1.0f);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        leftPanel = r.removeFromLeft (350);
        rightPanel = r.removeFromRight (330);
        auto centre = r.reduced (14, 0);

        auto l = leftPanel.reduced (14, 10);
        l.removeFromTop (28);
        characters.setBounds (l.removeFromTop (78));
        l.removeFromTop (6);
        motion->setBounds (l.removeFromTop (50).reduced (2, 0));
        auto row = l.removeFromTop (54);
        stages->setBounds (row.removeFromLeft (row.getWidth() / 3).reduced (2, 2));
        blend->setBounds (row.reduced (2, 2));
        l.removeFromTop (6);
        auto knobs = l.removeFromTop (112);
        const int kw = knobs.getWidth() / 4;
        for (auto* k : std::initializer_list<juce::Component*> { speed, depth, freq, feedback })
            k->setBounds (knobs.removeFromLeft (kw).reduced (1, 0));
        l.removeFromTop (8);
        auto bottom = l.removeFromTop (juce::jmin (100, l.getHeight()));
        const int bw = bottom.getWidth() / 4;
        sync->setBounds (bottom.removeFromLeft (bw).withSizeKeepingCentre (bw, 54).reduced (2, 0));
        shape->setBounds (bottom.removeFromLeft (bw).withSizeKeepingCentre (bw, 54).reduced (2, 2));
        phase->setBounds (bottom.removeFromLeft (bw).reduced (1, 0));
        keel->setBounds (bottom.reduced (1, 0));
        l.removeFromTop (10);
        playLine = (float) l.getY();
        l.removeFromTop (10);
        auto tune = l.removeFromTop (52);
        tuneOn->setBounds (tune.removeFromLeft (tune.getWidth() * 34 / 100).reduced (2, 0));
        tuneKey->setBounds (tune.removeFromLeft (tune.getWidth() * 36 / 100).reduced (2, 0));
        tuneScale->setBounds (tune.reduced (2, 0));
        l.removeFromTop (6);
        auto hit = l.removeFromTop (juce::jmin (50, l.getHeight()));
        strike->setBounds (hit.removeFromLeft (hit.getWidth() * 66 / 100).reduced (2, 0));
        listen->setBounds (hit.reduced (2, 0));

        auto perf = centre.removeFromBottom (120);
        centre.removeFromBottom (10);
        gyreView.setBounds (centre);
        auto half = perf.removeFromLeft (perf.getWidth() / 2);
        anchor->setBounds (half.removeFromTop (84).reduced (6, 0));
        anchorMode.setBounds (half.removeFromTop (30).reduced (40, 2));
        whirl->setBounds (perf.removeFromTop (84).reduced (6, 0));
        whirlMode.setBounds (perf.removeFromTop (30).reduced (40, 2));

        auto rr = rightPanel.reduced (12, 10);
        rr.removeFromTop (28);
        // 1.2: the bottom row (Twin, Duck, Crown) takes its height from the macros and levels.
        auto extra = rr.removeFromBottom (juce::jmin (84, rr.getHeight() / 5));
        macros.setBounds (rr.removeFromTop (juce::jmin (300, rr.getHeight() * 70 / 100)));
        rr.removeFromTop (6);
        auto lv = rr.removeFromTop (juce::jmin (120, rr.getHeight()));
        mix->setBounds (lv.removeFromLeft (lv.getWidth() / 2).reduced (12, 0));
        output->setBounds (lv.reduced (12, 0));
        extraLine = (float) extra.getY() - 4.0f;
        const int tw = extra.getWidth() * 60 / 100;
        twin->setBounds (extra.removeFromLeft (tw).withSizeKeepingCentre (tw, 56).reduced (2, 0));
        duck->setBounds (extra.removeFromLeft (extra.getWidth() / 2).reduced (1, 0));
        crown->setBounds (extra.reduced (1, 0));
    }

private:
    GyreProcessor& proc;
    ControlStore store;
    CharacterPicker characters;
    GyreView gyreView;
    std::unique_ptr<PerformButton> whirl, anchor;
    PerformModeSwitch whirlMode, anchorMode;
    MacroBank macros;
    juce::Component *motion = nullptr, *stages = nullptr, *blend = nullptr, *speed = nullptr, *sync = nullptr, *shape = nullptr;
    juce::Component *tuneOn = nullptr, *tuneKey = nullptr, *tuneScale = nullptr, *strike = nullptr, *listen = nullptr, *twin = nullptr;
    Knob *duck = nullptr, *crown = nullptr;
    float playLine = 0.0f, extraLine = 0.0f;
    Knob *depth = nullptr, *freq = nullptr, *feedback = nullptr, *phase = nullptr, *keel = nullptr, *mix = nullptr, *output = nullptr;
    juce::Rectangle<int> leftPanel, rightPanel;
};

// ---------------------------------------------------------------------------
class ProView : public juce::Component
{
public:
    explicit ProView (GyreProcessor& p)
        : corePage (p), motionPage (p), playPage (p), twinPage (p), modPage (p), globalPage (p), gyreView (p), whirl (makeWhirl (p)), anchor (makeAnchor (p)),
          macros (p, Knob::Size::medium)
    {
        const char* names[kPages] = { "CORE", "MOTION", "PLAY", "TWIN", "MOD", "GLOBAL" };
        for (int i = 0; i < kPages; ++i)
        {
            tabs[i].setButtonText (names[i]);
            tabs[i].setClickingTogglesState (false);
            tabs[i].setMouseCursor (juce::MouseCursor::PointingHandCursor);
            tabs[i].onClick = [this, i] { showPage (i); };
            addAndMakeVisible (tabs[i]);
        }
        tabs[0].setTooltip ("Character, stages, blend, the sweep range, feedback, drive, tone, Keel and Crown");
        tabs[1].setTooltip ("The Current (Swing, Rise, Fall), stereo, envelope and the step pattern");
        tabs[2].setTooltip ("Tuned Sweep, Strike, the Key (sidechain) input, Mid/Side and MIDI");
        tabs[3].setTooltip ("A second phaser (Twin), analogue Wander and Duck");
        tabs[4].setTooltip ("LFOs, envelope, drift and the modulation matrix");
        tabs[5].setTooltip ("Levels, output, Whirl settings, tempo and seed");
        gyreView.setCompact (true);
        whirl->setCompact (true);
        anchor->setCompact (true);
        for (auto* c : std::initializer_list<juce::Component*> { &corePage, &motionPage, &playPage, &twinPage, &modPage, &globalPage, &gyreView,
                                                                 whirl.get(), anchor.get(), &macros })
            addAndMakeVisible (c);
        showPage (0);
    }

    void showPage (int page)
    {
        current = juce::jlimit (0, kPages - 1, page);
        juce::Component* pages[kPages] = { &corePage, &motionPage, &playPage, &twinPage, &modPage, &globalPage };
        for (int i = 0; i < kPages; ++i)
        {
            pages[i]->setVisible (i == current);
            tabs[i].setToggleState (i == current, juce::dontSendNotification);
        }
    }

    void tick()
    {
        switch (current)
        {
            case 0: corePage.tick(); break;
            case 1: motionPage.tick(); break;
            case 2: playPage.tick(); break;
            case 3: twinPage.tick(); break;
            case 4: modPage.tick(); break;
            default: globalPage.tick(); break;
        }
        gyreView.tick();
        whirl->tick();
        anchor->tick();
        macros.tick();
    }

    void paint (juce::Graphics& g) override
    {
        drawPanel (g, sidePanel.toFloat(), theme::aqua);
        theme::legend (g, "Macros", macroTitle.toFloat(), theme::text, 12.0f, juce::Justification::centredLeft, true, 0.24f);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        sidePanel = r.removeFromRight (300);
        r.removeFromRight (10);
        auto tabRow = r.removeFromTop (34);
        for (auto& t : tabs) { t.setBounds (tabRow.removeFromLeft (110).reduced (2, 2)); }
        r.removeFromTop (8);
        for (auto* pg : std::initializer_list<juce::Component*> { &corePage, &motionPage, &playPage, &twinPage, &modPage, &globalPage }) pg->setBounds (r);

        auto s = sidePanel.reduced (12, 12);
        gyreView.setBounds (s.removeFromTop (250));
        s.removeFromTop (8);
        auto perf = s.removeFromTop (52);
        anchor->setBounds (perf.removeFromLeft (perf.getWidth() / 2).reduced (2, 0));
        whirl->setBounds (perf.reduced (2, 0));
        s.removeFromTop (8);
        macroTitle = s.removeFromTop (20).withTrimmedLeft (6);
        macros.setBounds (s);
    }

private:
    static constexpr int kPages = 6;
    juce::TextButton tabs[kPages];
    CorePage corePage;
    MotionPage motionPage;
    PlayPage playPage;
    TwinPage twinPage;
    ModPage modPage;
    GlobalPage globalPage;
    GyreView gyreView;
    std::unique_ptr<PerformButton> whirl, anchor;
    MacroBank macros;
    juce::Rectangle<int> sidePanel, macroTitle;
    int current = 0;
};

} // namespace gyre
