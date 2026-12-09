// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginScanner.h"
#include "mainspring/Session.h"

namespace mainspring::app {

// Teaches a session to load "faust" slots (compiled on the session's
// background thread) and "plugin" slots (created on the message thread, as
// many plugins require). A plugin slot's pluginId is the plugin's JUCE
// identifier string, as PluginDescription::createIdentifierString() gives it.
void registerSlotLoaders(Session& session, juce::AudioPluginFormatManager& formats, PluginScanner& scanner);

}  // namespace mainspring::app
