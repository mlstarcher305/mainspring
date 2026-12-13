#pragma once

#include <array>
#include <bitset>

#include "signalbox/Processor.h"

namespace signalbox {

// The sustain pedal (controller 64) as an instrument hears it: while it is
// down, the notes of its channel ring on after their keys are let go, and
// end when it comes up. The pedal of channel 1 holds the notes of every
// channel (an MPE controller sends it there). Real-time: no allocation.
//
// In an instrument's MIDI loop:
//   note on:   if (pedal.struck(ch, key)) end the old note first
//   note off:  if (!pedal.holds(ch, key)) end the note
//   otherwise: pedal.handle(e, [&](int ch, int key) { end the note });
struct SustainPedal {
    // A key goes down. True when the pedal was still holding its last note,
    // which the instrument should end before starting the new one.
    bool struck(int channel, int key) {
        auto& held = held_[static_cast<size_t>(channel & 15)];
        const auto k = static_cast<size_t>(key & 127);
        const bool was = held.test(k);
        held.reset(k);
        return was;
    }

    // A key comes up. True when the pedal takes the note over, so the
    // instrument should let it ring.
    bool holds(int channel, int key) {
        const auto ch = static_cast<size_t>(channel & 15);
        if (!down_[ch] && !down_[0]) return false;
        held_[ch].set(static_cast<size_t>(key & 127));
        return true;
    }

    // Takes the pedal and "all notes off" messages. When the pedal comes up,
    // `end(channel, key)` is called for every note it was holding. Returns
    // true when the message was the pedal's.
    template <class End>
    bool handle(const MidiEvent& e, End&& end) {
        if ((e.status & 0xF0) != 0xB0) return false;
        const auto ch = static_cast<size_t>(e.status & 0x0F);
        if (e.data1 == 120 || e.data1 == 123) {
            // The instrument ends everything itself; nothing is owed an end after it.
            for (auto& held : held_) held.reset();
            return false;
        }
        if (e.data1 != 64) return false;
        down_[ch] = e.data2 >= 64;
        if (down_[ch]) return true;
        for (size_t c = 0; c < 16; ++c) {
            if ((c != ch && ch != 0) || down_[c] || down_[0] || held_[c].none()) continue;
            for (size_t key = 0; key < 128; ++key)
                if (held_[c].test(key)) end(static_cast<int>(c), static_cast<int>(key));
            held_[c].reset();
        }
        return true;
    }

    void reset() {
        down_.fill(false);
        for (auto& held : held_) held.reset();
    }

private:
    std::array<bool, 16> down_{};
    std::array<std::bitset<128>, 16> held_{};
};

}  // namespace signalbox
