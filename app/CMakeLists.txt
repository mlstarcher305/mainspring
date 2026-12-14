# SPDX-License-Identifier: AGPL-3.0-or-later
juce_add_gui_app(SignalboxApp
  PRODUCT_NAME "Signalbox"
  COMPANY_NAME "Signalbox"
  BUNDLE_ID org.signalbox.app
  NEEDS_WEB_BROWSER TRUE
  VERSION ${PROJECT_VERSION}
  MICROPHONE_PERMISSION_ENABLED TRUE
  MICROPHONE_PERMISSION_TEXT "Signalbox records and monitors audio inputs."
  # JUCE builds the Mac .icns and Windows .ico from these PNGs: the bold
  # 64 px one for sizes up to 64 px, the full artwork above that.
  # Regenerate with tools/make_app_icon.py and tools/make_app_icon_small.py.
  ICON_BIG ${CMAKE_CURRENT_SOURCE_DIR}/Resources/AppIcon.png
  ICON_SMALL ${CMAKE_CURRENT_SOURCE_DIR}/Resources/AppIcon-small.png)

juce_add_binary_data(SignalboxAppData
  NAMESPACE BinaryData
  SOURCES ${PROJECT_SOURCE_DIR}/tests/scenes/two-clocks.json
          ${CMAKE_CURRENT_SOURCE_DIR}/Resources/AppIcon-256.png)

target_sources(SignalboxApp PRIVATE
  Source/Main.cpp
  Source/MainComponent.cpp
  Source/ArrangeView.cpp
  Source/ArrangeAutomation.cpp
  Source/DeviceView.cpp
  Source/DrumMachineView.cpp
  Source/ModulationPanel.cpp
  Source/RackPanel.cpp
  Source/AudioEditor.cpp
  Source/ExportPanel.cpp
  Source/MixerView.cpp
  Source/LoudnessView.cpp
  Source/ExtensionManager.cpp
  Source/ExtensionPage.cpp
  Source/PluginSandbox.cpp
  Source/Widgets.cpp
  Source/Theme.cpp
  Source/ClockMapEditor.cpp
  Source/PianoRoll.cpp
  Source/SlotLoaders.cpp
  Source/HostedPlugin.cpp
  Source/PluginScanner.cpp
  Source/ClapFormat.cpp
  Source/PluginCatalog.cpp
  Source/PluginBrowserView.cpp
  Source/PluginSettingsPage.cpp
  Source/SelfTest.cpp
  Source/SyncDevices.cpp
    Source/TrackMidiOut.cpp
    Source/ControlFeedback.cpp
  Source/Icons.cpp
  Source/FloatingPanel.cpp
  Source/SettingsPanel.cpp
  Source/Workbench.cpp
  Source/BrowserView.cpp
  Source/CueListView.cpp
  Source/Importer.cpp
  Source/Snap.cpp
  Source/CommandPalette.cpp
  Source/LibraryStore.cpp
  Source/LibraryItemList.cpp
  Source/LibraryView.cpp
  Source/SamplesSection.cpp
  Source/MissingAudio.cpp)

target_compile_definitions(SignalboxApp PRIVATE
  SIGNALBOX_VERSION="${PROJECT_VERSION}"
  JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:SignalboxApp,JUCE_PRODUCT_NAME>"
  JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:SignalboxApp,JUCE_VERSION>"
  JUCE_WEB_BROWSER=1
  JUCE_USE_CURL=0
  JUCE_PLUGINHOST_VST3=1
  JUCE_PLUGINHOST_AU=1
  JUCE_PLUGINHOST_LADSPA=0
  JUCE_PLUGINHOST_LV2=0)

target_link_libraries(SignalboxApp
  PRIVATE
    signalbox::engine
    SignalboxAppData
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_gui_extra
    signalbox::api
  PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

if(SIGNALBOX_WITH_LINK)
  target_link_libraries(SignalboxApp PRIVATE signalbox::link)
endif()

if(SIGNALBOX_WITH_WASM)
  target_link_libraries(SignalboxApp PRIVATE signalbox::wasm)
endif()

if(SIGNALBOX_WITH_CLAP)
  target_link_libraries(SignalboxApp PRIVATE signalbox::clap)
else()
  target_compile_definitions(SignalboxApp PRIVATE SIGNALBOX_WITH_CLAP=0)
endif()

if(SIGNALBOX_WITH_FAUST)
  target_link_libraries(SignalboxApp PRIVATE signalbox::faust)
  target_compile_definitions(SignalboxApp PRIVATE SIGNALBOX_WITH_FAUST=1)
  # Ship Faust's standard libraries with the app so import("stdfaust.lib") works anywhere.
  if(APPLE)
    set(faustlib_dest "$<TARGET_BUNDLE_CONTENT_DIR:SignalboxApp>/Resources/faustlibraries")
  else()
    set(faustlib_dest "$<TARGET_FILE_DIR:SignalboxApp>/faustlibraries")
  endif()
  add_custom_command(TARGET SignalboxApp POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${SIGNALBOX_FAUST_LIBRARIES_DIR}" "${faustlib_dest}"
    COMMAND ${CMAKE_COMMAND} -E rm -rf "${faustlib_dest}/.git"
    VERBATIM)
else()
  target_compile_definitions(SignalboxApp PRIVATE SIGNALBOX_WITH_FAUST=0)
endif()

# The public API's phone page, SDK and reference docs, served by the app.
if(APPLE)
  set(www_dest "$<TARGET_BUNDLE_CONTENT_DIR:SignalboxApp>/Resources/www")
else()
  set(www_dest "$<TARGET_FILE_DIR:SignalboxApp>/www")
endif()
add_custom_command(TARGET SignalboxApp POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/web/remote" "${www_dest}/web/remote"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/sdk/dist" "${www_dest}/sdk/dist"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/docs/api" "${www_dest}/docs/api"
  # The example extensions, offered in the Extensions window (www/../extensions).
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/extensions" "${www_dest}/../extensions"
  # The starter Faust and Wasm sounds, listed in Settings > Extensions and the slot menus.
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/modules" "${www_dest}/../modules"
  VERBATIM)

if(APPLE)
  # Re-sign ad hoc after resources are added, so the bundle's seal is valid.
  add_custom_command(TARGET SignalboxApp POST_BUILD
    COMMAND codesign --force --deep --sign - "$<TARGET_BUNDLE_DIR:SignalboxApp>"
    VERBATIM)
endif()

if(SIGNALBOX_BUILD_TESTS)
  # M2 done test: crash-safe scanning and per-track tempo for plugins.
  set(selftest_clap "")
  if(TARGET signalbox-test-clap)
    set(selftest_clap "$<TARGET_FILE:signalbox-test-clap>")
    add_dependencies(SignalboxApp signalbox-test-clap)
  endif()
  add_test(NAME host.plugins
    COMMAND SignalboxApp --self-test
      "$<GENEX_EVAL:$<TARGET_PROPERTY:SignalboxSyncDelay_VST3,JUCE_PLUGIN_ARTEFACT_FILE>>"
      "$<GENEX_EVAL:$<TARGET_PROPERTY:SignalboxCrashOnScan_VST3,JUCE_PLUGIN_ARTEFACT_FILE>>"
      ${selftest_clap})
  set_tests_properties(host.plugins PROPERTIES TIMEOUT 300)
endif()
