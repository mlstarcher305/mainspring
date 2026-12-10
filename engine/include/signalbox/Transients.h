// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <cstdint>
#include <vector>

#include "signalbox/Wav.h"

namespace signalbox {

// Finds where new sounds start (drum hits, plucks, note attacks) in source
// frames [from, to) of `audio`. `sensitivity` runs from 0 (only strong hits)
// to 1 (soft attacks too). The result is sorted source frames, each placed on
// the attack's first loud sample, at least 50 ms apart. Pure function, so the
// same audio always gives the same answer.
std::vector<int64_t> detectTransients(const AudioData& audio, int64_t from, int64_t to, double sensitivity = 0.5);

// The highest absolute sample value in frames [from, to), over all channels.
float peakLevel(const AudioData& audio, int64_t from, int64_t to);

}  // namespace signalbox
