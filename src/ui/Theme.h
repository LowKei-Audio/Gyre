#pragma once
// Gyre colour + type tokens. Always dark: open-ocean navy chassis with a cyan
// glow, the LowKei Audio family's hardware look. Each section has its own
// accent so a control's home reads at a glance. Text is cool off-white on
// near-black, well above 7:1 contrast.

#include <juce_gui_basics/juce_gui_basics.h>
#include <BinaryData.h>

namespace gyre::theme
{
    inline const juce::Colour background  { 0xff05080e };
    inline const juce::Colour chassisTop  { 0xff0f1824 };
    inline const juce::Colour chassisBot  { 0xff060a10 };
    inline const juce::Colour panel       { 0xff0f1823 };
    inline const juce::Colour panelHi     { 0xff16222f };
    inline const juce::Colour edge        { 0xff283a4b };
    inline const juce::Colour well        { 0xff04070b };
    inline const juce::Colour screen      { 0xff03060a };

    inline const juce::Colour text        { 0xffeaf2f8 };   // primary
    inline const juce::Colour textDim     { 0xffb2c4d2 };   // secondary labels (~9:1 on panel)
    inline const juce::Colour textFaint   { 0xff7d90a0 };   // hints only

    inline const juce::Colour aqua        { 0xff42c8f5 };   // brand accent (open-ocean cyan) / macros
    inline const juce::Colour aquaDeep    { 0xff0b4a66 };
    inline const juce::Colour foam        { 0xff5ef0c4 };   // the response ring
    inline const juce::Colour twin        { 0xffff7eb6 };   // 1.2: Twin, Wander, Duck
    inline const juce::Colour ice         { 0xffc6dcff };   // Anchor
    inline const juce::Colour whirl       { 0xffffa45c };   // Whirl (warm, so it reads as energy)

    // Section accents: Core, Motion, Steps, Modulation.
    inline juce::Colour section (int s)
    {
        static const juce::Colour c[4] = {
            juce::Colour (0xff42c8f5),   // Core   - cyan
            juce::Colour (0xff5ef0c4),   // Motion - seafoam
            juce::Colour (0xffb08cff),   // Steps  - violet
            juce::Colour (0xff8fa2ff),   // Mod    - periwinkle
        };
        return c[juce::jlimit (0, 3, s)];
    }
    inline const juce::Colour global { 0xffdfe9f0 };

    // Embedded Barlow Semi Condensed (SIL OFL): identical metrics everywhere.
    inline juce::Typeface::Ptr typeface (bool bold)
    {
        static const juce::Typeface::Ptr medium = juce::Typeface::createSystemTypefaceFor (
            GyreAssets::BarlowSemiCondensedMedium_ttf, GyreAssets::BarlowSemiCondensedMedium_ttfSize);
        static const juce::Typeface::Ptr semiBold = juce::Typeface::createSystemTypefaceFor (
            GyreAssets::BarlowSemiCondensedSemiBold_ttf, GyreAssets::BarlowSemiCondensedSemiBold_ttfSize);
        return bold ? semiBold : medium;
    }

    inline juce::Font font (float size, bool bold = false)
    {
        return juce::Font (juce::FontOptions (typeface (bold)).withHeight (size * 1.12f));
    }

    // Letter-spaced caps for hardware-style legends.
    inline void legend (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, juce::Colour c, float size,
                        juce::Justification j = juce::Justification::centred, bool bold = true, float tracking = 0.12f)
    {
        g.setColour (c);
        g.setFont (font (size, bold).withExtraKerningFactor (tracking));
        g.drawText (s.toUpperCase(), r, j, false);
    }

    // Soft radial glow (used behind lit elements).
    inline void glow (juce::Graphics& g, juce::Point<float> c, float radius, juce::Colour col, float alpha)
    {
        juce::ColourGradient grad (col.withAlpha (alpha), c.x, c.y, col.withAlpha (0.0f), c.x + radius, c.y, true);
        g.setGradientFill (grad);
        g.fillEllipse (c.x - radius, c.y - radius, radius * 2.0f, radius * 2.0f);
    }
}
