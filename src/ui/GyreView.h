#pragma once
// The Gyre: a live picture of what the phaser is doing.
//
//   - The ring is the real frequency response of the phased sound, drawn around
//     a circle (20 Hz at the top, rising clockwise to 20 kHz). Notches are the
//     dents; feedback peaks bulge outward. It is computed from the same stage
//     cutoffs, weights and feedback the audio uses, so it is exact, not a cartoon.
//   - The spiral arms inside turn with the Current: their speed is the sweep's
//     speed, Whirl brightens them, Anchor freezes and frosts them.

#include <complex>
#include "Controls.h"
#include "../dsp/Phaser.h"

namespace gyre
{

class GyreView : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit GyreView (GyreProcessor& p) : proc (p)
    {
        setTooltip ("The gyre: the ring is the live frequency response (20 Hz at the top, clockwise to 20 kHz); "
                    "dents are the notches. The arms turn with the current.");
        setOpaque (false);
    }

    void setCompact (bool c) { compact = c; repaint(); }

    void tick()
    {
        const float speed = proc.uiSpeed.load();
        const int motion = proc.uiMotion.load();
        const float dir = motion == 2 ? -1.0f : 1.0f;
        rotation += dir * juce::MathConstants<float>::twoPi * juce::jmin (speed, 6.0f) / 30.0f * (motion == 0 ? 0.35f : 1.0f);
        rotation = std::fmod (rotation, juce::MathConstants<float>::twoPi);
        whirl = proc.uiWhirl.load();
        anchor = proc.uiAnchor.load() > 0.5f;
        level = juce::jmax (proc.uiOutPeak.load(), level * 0.9f);
        computeResponse();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat();
        const float size = juce::jmin (bounds.getWidth(), bounds.getHeight());
        const auto c = bounds.getCentre();
        const float R = size * (compact ? 0.40f : 0.37f);

        // Deep water.
        theme::glow (g, c, size * 0.55f, theme::aquaDeep, 0.35f + 0.25f * whirl);
        g.setColour (theme::screen.withAlpha (0.92f));
        g.fillEllipse (c.x - R * 1.12f, c.y - R * 1.12f, R * 2.24f, R * 2.24f);
        g.setColour (theme::edge);
        g.drawEllipse (c.x - R * 1.12f, c.y - R * 1.12f, R * 2.24f, R * 2.24f, 1.0f);

        // Spiral arms.
        const auto armColour = anchor ? theme::ice : theme::aqua.interpolatedWith (theme::whirl, whirl * 0.6f);
        for (int arm = 0; arm < 3; ++arm)
        {
            juce::Path p;
            const float base = rotation + (float) arm * juce::MathConstants<float>::twoPi / 3.0f;
            for (int k = 0; k <= 60; ++k)
            {
                const float t = (float) k / 60.0f;
                const float rr = R * (0.08f + 0.78f * t);
                const float a = base + 2.6f * t;
                const juce::Point<float> pt (c.x + rr * std::cos (a), c.y + rr * std::sin (a));
                if (k == 0) p.startNewSubPath (pt); else p.lineTo (pt);
            }
            g.setColour (armColour.withAlpha (0.10f + 0.12f * whirl + 0.15f * juce::jmin (1.0f, level * 2.0f)));
            g.strokePath (p, juce::PathStrokeType (size * 0.05f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (armColour.withAlpha (0.35f + 0.3f * whirl));
            g.strokePath (p, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Frequency ticks: 100 Hz, 1 kHz, 10 kHz.
        g.setFont (theme::font (compact ? 9.0f : 10.5f));
        for (float hz : { 100.0f, 1000.0f, 10000.0f })
        {
            const float a = angleFor (hz);
            const juce::Point<float> in (c.x + R * 1.04f * std::cos (a), c.y + R * 1.04f * std::sin (a));
            const juce::Point<float> out (c.x + R * 1.12f * std::cos (a), c.y + R * 1.12f * std::sin (a));
            g.setColour (theme::textFaint);
            g.drawLine ({ in, out }, 1.0f);
            if (! compact)
            {
                const juce::Point<float> lbl (c.x + R * 1.22f * std::cos (a), c.y + R * 1.22f * std::sin (a));
                g.drawText (hz >= 1000.0f ? juce::String ((int) (hz / 1000.0f)) + "k" : juce::String ((int) hz),
                            juce::Rectangle<float> (36.0f, 14.0f).withCentre (lbl), juce::Justification::centred, false);
            }
        }

        // The response ring.
        juce::Path ring, base;
        for (int i = 0; i < kPoints; ++i)
        {
            const float a = -juce::MathConstants<float>::halfPi + juce::MathConstants<float>::twoPi * (float) i / (float) kPoints;
            const float db = juce::jlimit (-36.0f, 14.0f, response[(size_t) i]);
            const float rr = R * (0.88f + db / 36.0f * 0.42f);
            const juce::Point<float> pt (c.x + rr * std::cos (a), c.y + rr * std::sin (a));
            if (i == 0) ring.startNewSubPath (pt); else ring.lineTo (pt);
        }
        ring.closeSubPath();
        base.addEllipse (c.x - R * 0.88f, c.y - R * 0.88f, R * 1.76f, R * 1.76f);
        const auto ringColour = anchor ? theme::ice : theme::foam;
        g.setColour (ringColour.withAlpha (0.10f));
        g.fillPath (ring);
        g.setColour (theme::edge.withAlpha (0.6f));
        g.strokePath (base, juce::PathStrokeType (0.8f));
        g.setColour (ringColour.withAlpha (0.25f));
        g.strokePath (ring, juce::PathStrokeType (size * 0.018f, juce::PathStrokeType::curved));
        g.setColour (ringColour);
        g.strokePath (ring, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved));

        // Centre readout.
        const int motion = proc.uiMotion.load();
        const int note = proc.uiTuneNote.load();   // Tuned Sweep: the note it leans on
        const juce::String title = note >= 0 ? noteName (note) : anchor ? juce::String ("Anchored") : Choices::motions[juce::jlimit (0, 2, motion)];
        auto txt = juce::Rectangle<float> (R * 1.1f, R * 0.6f).withCentre (c);
        theme::legend (g, title, txt.removeFromTop (txt.getHeight() * 0.5f), anchor ? theme::ice : theme::text,
                       compact ? 11.0f : 15.0f, juce::Justification::centredBottom, true, 0.22f);
        const float speed = proc.uiSpeed.load();
        // Strike: a warm flash round the rim on every hit.
        if (const float hit = proc.uiStrike.load(); hit > 0.01f)
        {
            g.setColour (theme::whirl.withAlpha (0.75f * hit));
            g.drawEllipse (c.x - R * 1.12f, c.y - R * 1.12f, R * 2.24f, R * 2.24f, 1.0f + 3.0f * hit);
        }
        const juce::String sub = whirl > 0.02f ? juce::String ("Whirl ") + juce::String (juce::roundToInt (whirl * 100.0f)) + "%"
                                               : speed <= 0.0f ? juce::String (anchor ? "Anchored" : "Waiting for a hit")
                                               : (speed >= 1.0f ? juce::String (speed, 2) + " Hz"
                                                                : juce::String (1.0f / speed, 1) + " s / turn");
        theme::legend (g, sub, txt, whirl > 0.02f ? theme::whirl : theme::textDim, compact ? 9.0f : 11.0f,
                       juce::Justification::centredTop, false, 0.08f);
    }

    static juce::String noteName (int midi) { return Choices::keys[midi % 12]; }   // no octave: hosts number them differently

private:
    static constexpr int kPoints = 160;
    static float angleFor (float hz)
    {
        const float t = std::log (hz / 20.0f) / std::log (1000.0f);
        return -juce::MathConstants<float>::halfPi + juce::MathConstants<float>::twoPi * t;
    }

    void computeResponse()
    {
        const int stages = juce::jlimit (1, dsp::kMaxStages, proc.uiStages.load());
        const int blend = proc.uiBlend.load();
        const float fb = proc.uiFeedback.load();
        const float comp = dsp::feedbackCompensation (fb);
        float off[dsp::kMaxStages];
        for (int s = 0; s < stages; ++s) off[s] = proc.uiOffsets[(size_t) s].load();

        // 1.2: the Twin's cores (3..5), with their own stage count and offsets.
        const int twinStages = juce::jlimit (1, dsp::kMaxStages, proc.uiTwinStages.load());
        const int twinMode = proc.uiTwinMode.load();
        const float tm = proc.uiTwinMix.load();
        float twinOff[dsp::kMaxStages];
        for (int s = 0; s < twinStages; ++s) twinOff[s] = proc.uiTwinOffsets[(size_t) s].load();

        float cut[dsp::kAllCores][dsp::kMaxStages];
        float w[dsp::kAllCores];
        bool twinHeard = false;
        for (int k = 0; k < dsp::kAllCores; ++k)
        {
            w[k] = proc.uiCoreW[k].load();
            const float cl = proc.uiCoreLog[k].load();
            const bool twin = k >= dsp::kCores;
            twinHeard = twinHeard || (twin && w[k] > 1.0e-4f);
            for (int s = 0; s < (twin ? twinStages : stages); ++s)
                cut[k][s] = std::exp2 (juce::jlimit (3.3f, 14.6f, cl + (twin ? twinOff[s] : off[s])));
        }
        twinHeard = twinHeard && tm > 1.0e-3f && twinMode != 0;

        using C = std::complex<double>;
        const double bg = dsp::kBlendGain;
        auto blendOf = [&] (C dryRef, C y)
        {
            if (blend == 1) return bg * (dryRef - y);
            if (blend == 2) return y;
            return bg * (dryRef + y);
        };
        for (int i = 0; i < kPoints; ++i)
        {
            const double hz = 20.0 * std::pow (1000.0, (double) i / kPoints);
            C y { 0.0, 0.0 }, yt { 0.0, 0.0 };
            for (int k = 0; k < dsp::kAllCores; ++k)
            {
                if (w[k] < 1.0e-4f) continue;
                const bool twin = k >= dsp::kCores;
                if (twin && ! twinHeard) continue;
                const auto h = dsp::coreResponse (cut[k], twin ? twinStages : stages, fb, hz, 48000.0);
                (twin ? yt : y) += (double) w[k] * C (h.re, h.im);
            }
            C p;
            if (twinHeard && twinMode == 1)          // Parallel: the two phasers averaged
                p = blendOf (1.0, y + (double) tm * 0.5 * (yt - y)) * (double) comp;
            else
            {
                p = blendOf (1.0, y) * (double) comp;
                if (twinHeard && twinMode == 2)      // Series: the twin phases the phased sound
                    p += (double) tm * (p * blendOf (1.0, yt) * (double) comp - p);
            }
            const double mag = std::abs (p);
            const float db = (float) (20.0 * std::log10 (std::max (mag, 1.0e-4)));
            response[(size_t) i] = 0.5f * response[(size_t) i] + 0.5f * db;   // a little smoothing between frames
        }
    }

    GyreProcessor& proc;
    std::array<float, kPoints> response {};
    float rotation = 0.0f, whirl = 0.0f, level = 0.0f;
    bool anchor = false, compact = false;
};

} // namespace gyre
