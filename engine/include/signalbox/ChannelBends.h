#pragma once

#include <array>
#include <cstdint>

#include "signalbox/Processor.h"

namespace signalbox {

// Pitch bend per MIDI channel, as an instrument hears it: channel 1 bends
// every note by up to two semitones, the other channels (MPE members, which
// a tuning also uses) bend their own notes by the range that RPN 0 set, 48
// until it is set. Real-time: no allocation.
struct ChannelBends {
    // Takes a pitch bend or one of the controllers that set the range.
    // Returns the channel whose notes changed pitch (0 means all of them),
    // or -1 when nothing changed.
    int handle(const MidiEvent& e) {
        const auto ch = static_cast<size_t>(e.status & 0x0F);
        const int type = e.status & 0xF0;
        if (type == 0xE0) {
            const int v = e.data1 | (e.data2 << 7);
            raw_[ch] = static_cast<float>(v - 8192) / 8192.0f;
            return static_cast<int>(ch);
        }
        if (type != 0xB0) return -1;
        if (e.data1 == 101) rpnMsb_[ch] = e.data2;
        else if (e.data1 == 100) rpnLsb_[ch] = e.data2;
        else if (e.data1 == 6 && ch != 0 && rpnMsb_[ch] == 0 && rpnLsb_[ch] == 0 && e.data2 >= 1 && e.data2 <= 96 &&
                 memberRange_ != static_cast<float>(e.data2)) {
            memberRange_ = static_cast<float>(e.data2);
            return 0;
        }
        return -1;
    }

    // Semitones to add to a note on this channel.
    float semitones(int channel) const {
        const float all = raw_[0] * 2.0f;
        return channel == 0 ? all : all + raw_[static_cast<size_t>(channel & 0x0F)] * memberRange_;
    }

    void reset() {
        raw_.fill(0.0f);
        rpnMsb_.fill(127);
        rpnLsb_.fill(127);
    }

private:
    std::array<float, 16> raw_{};
    std::array<uint8_t, 16> rpnMsb_ = filled(), rpnLsb_ = filled();
    float memberRange_ = 48.0f;

    static std::array<uint8_t, 16> filled() {
        std::array<uint8_t, 16> a;
        a.fill(127);
        return a;
    }
};

}  // namespace signalbox
