# SPDX-License-Identifier: AGPL-3.0-or-later
# Small plugins built only to test Signalbox's plugin hosting.

# A tempo-synced delay. Its delay time comes from the host's tempo, so it
# shows directly whether a plugin hears its own track's clock.
set(sync_formats VST3)
if(APPLE)
  list(APPEND sync_formats AU)
endif()
juce_add_plugin(SignalboxSyncDelay
  COMPANY_NAME "Signalbox"
  BUNDLE_ID org.signalbox.syncdelay
  PLUGIN_MANUFACTURER_CODE Mnsp
  PLUGIN_CODE MsSd
  FORMATS ${sync_formats}
  PRODUCT_NAME "Signalbox Sync Delay"
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(SignalboxSyncDelay PRIVATE SyncDelay.cpp)
target_compile_definitions(SignalboxSyncDelay PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(SignalboxSyncDelay PRIVATE juce::juce_audio_utils
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# A plugin that crashes while being scanned, when SIGNALBOX_CRASH_TEST_PLUGIN=1
# is set in the environment. Scanning must survive it.
juce_add_plugin(SignalboxCrashOnScan
  COMPANY_NAME "Signalbox"
  BUNDLE_ID org.signalbox.crashonscan
  PLUGIN_MANUFACTURER_CODE Mnsp
  PLUGIN_CODE MsCr
  FORMATS VST3
  PRODUCT_NAME "Signalbox Crash On Scan"
  # No moduleinfo.json, so a scanner has to load the binary to learn what is
  # inside, which is the moment a badly behaved plugin can crash it.
  VST3_AUTO_MANIFEST FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(SignalboxCrashOnScan PRIVATE CrashOnScan.cpp)
target_compile_definitions(SignalboxCrashOnScan PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(SignalboxCrashOnScan PRIVATE juce::juce_audio_utils
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
