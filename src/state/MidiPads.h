#pragma once
// MIDI pads (1.1): a note for each performance pad (Anchor, Whirl, Strike), on one
// channel or any.
//
//   Hold    the pad is on while the note is held (Strike always fires on note-on)
//   Toggle  each note-on flips Anchor / Whirl
//
// MIDI acts on the audio thread at once (no message-thread round trip, so a pad
// lands on the beat), alongside the on-screen pad: the engine sees the pad on
// when either the parameter or MIDI holds it. The UI lights pads held by MIDI.
//
// Like the CC map, these settings are the project's, never a preset's.

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>

namespace gyre
{

class MidiPads
{
public:
    static constexpr int kPads = 3;
    enum Pad { anchor = 0, whirl, strike };
    static constexpr int kDefaultNotes[kPads] = { 36, 37, 38 };   // C1, C#1, D1 (middle C = C3)

    MidiPads()
    {
        for (int k = 0; k < kPads; ++k) note[(size_t) k].store (kDefaultNotes[k]);
    }

    // --- settings (message thread writes, audio thread reads) -----------------
    std::array<std::atomic<int>, kPads> note;
    std::atomic<int> channel { 0 };        // 0 = any, 1..16
    std::atomic<bool> toggle { false };    // false = hold
    std::atomic<bool> enabled { true };

    // --- audio thread ---------------------------------------------------------
    void handle (const juce::MidiMessage& m) noexcept
    {
        activity.fetch_add (1, std::memory_order_relaxed);
        const int ch = channel.load (std::memory_order_relaxed);
        if (ch > 0 && m.getChannel() != ch)
            return;
        if (m.isAllNotesOff() || m.isAllSoundOff())
        {
            held.fill (false);
            publish();
            return;
        }
        if (! enabled.load (std::memory_order_relaxed) || ! (m.isNoteOn() || m.isNoteOff()))
            return;
        const int n = m.getNoteNumber();
        const bool down = m.isNoteOn();   // velocity 0 counts as note-off (JUCE)
        for (int k = 0; k < kPads; ++k)
        {
            if (note[(size_t) k].load (std::memory_order_relaxed) != n)
                continue;
            if (toggle.load (std::memory_order_relaxed) && k != strike)
            {
                if (down) latched[(size_t) k] = ! latched[(size_t) k];
            }
            else
            {
                held[(size_t) k] = down;
                if (k == strike && down) ++strikes;
            }
        }
        publish();
    }

    /** Strikes received since the last call. */
    int takeStrikes() noexcept { const int s = strikes; strikes = 0; return s; }

    /** Switching modes or turning MIDI pads off releases everything they hold. */
    void syncMode() noexcept
    {
        const bool t = toggle.load (std::memory_order_relaxed), on = enabled.load (std::memory_order_relaxed);
        if (t != lastToggle || ! on)
        {
            held.fill (false);
            latched.fill (false);
            lastToggle = t;
            publish();
        }
    }

    bool active (int pad) const noexcept { return held[(size_t) pad] || latched[(size_t) pad]; }

    // --- UI -------------------------------------------------------------------
    bool uiActive (int pad) const noexcept { return uiOn[(size_t) pad].load (std::memory_order_relaxed); }
    std::uint32_t uiActivity() const noexcept { return activity.load (std::memory_order_relaxed); }

    // --- state ----------------------------------------------------------------
    static inline const juce::Identifier kNode { "MIDIPADS" };

    void writeState (juce::ValueTree& root) const
    {
        auto t = root.getOrCreateChildWithName (kNode, nullptr);
        t.setProperty ("enabled", enabled.load(), nullptr);
        t.setProperty ("channel", channel.load(), nullptr);
        t.setProperty ("toggle", toggle.load(), nullptr);
        for (int k = 0; k < kPads; ++k)
            t.setProperty ("note" + juce::String (k), note[(size_t) k].load(), nullptr);
    }

    /** A state without the node (a project from before 1.1) gets the defaults. */
    void readState (const juce::ValueTree& root)
    {
        const auto t = root.getChildWithName (kNode);
        enabled.store ((bool) t.getProperty ("enabled", true));
        channel.store (juce::jlimit (0, 16, (int) t.getProperty ("channel", 0)));
        toggle.store ((bool) t.getProperty ("toggle", false));
        for (int k = 0; k < kPads; ++k)
            note[(size_t) k].store (juce::jlimit (0, 127, (int) t.getProperty ("note" + juce::String (k), kDefaultNotes[k])));
    }

private:
    void publish() noexcept
    {
        for (int k = 0; k < kPads; ++k)
            uiOn[(size_t) k].store (active (k), std::memory_order_relaxed);
    }

    std::array<bool, kPads> held {}, latched {};
    bool lastToggle = false;
    int strikes = 0;
    std::array<std::atomic<bool>, kPads> uiOn {};
    std::atomic<std::uint32_t> activity { 0 };
};

} // namespace gyre
