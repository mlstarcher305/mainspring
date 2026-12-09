// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <string>

#include "mainspring/Wav.h"

namespace mainspring {

// Writes a FLAC file (lossless) at 16 or 24 bits. Samples are clipped to
// -1..1; 16-bit files get triangular dither. A small encoder of our own:
// fixed predictors and Rice coding, so no library is needed. Returns false
// and sets `error` on failure.
bool writeFlac(const std::string& path, const AudioData& audio, int bits, std::string& error);

// Converts float samples to integers the way writeFlac does (exposed for tests).
int32_t floatToPcm(float sample, int bits, float dither = 0.0f);

}  // namespace mainspring
