# SPDX-License-Identifier: AGPL-3.0-or-later
juce_add_gui_app(MainspringApp
  PRODUCT_NAME "Mainspring"
  COMPANY_NAME "Mainspring"
  BUNDLE_ID org.mainspring.app
  VERSION ${PROJECT_VERSION}
  MICROPHONE_PERMISSION_ENABLED TRUE
  MICROPHONE_PERMISSION_TEXT "Mainspring records and monitors audio inputs.")

juce_add_binary_data(MainspringAppData
  NAMESPACE BinaryData
  SOURCES ${PROJECT_SOURCE_DIR}/tests/scenes/two-clocks.json)

target_sources(MainspringApp PRIVATE
  Source/Main.cpp
  Source/MainComponent.cpp
  Source/ArrangeView.cpp
  Source/MixerView.cpp
  Source/ClockMapEditor.cpp
  Source/PianoRoll.cpp
  Source/SlotLoaders.cpp
  Source/HostedPlugin.cpp
  Source/PluginScanner.cpp
  Source/SelfTest.cpp)

target_compile_definitions(MainspringApp PRIVATE
  MAINSPRING_VERSION="${PROJECT_VERSION}"
  JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:MainspringApp,JUCE_PRODUCT_NAME>"
  JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:MainspringApp,JUCE_VERSION>"
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_PLUGINHOST_VST3=1
  JUCE_PLUGINHOST_AU=1
  JUCE_PLUGINHOST_LADSPA=0
  JUCE_PLUGINHOST_LV2=0)

target_link_libraries(MainspringApp
  PRIVATE
    mainspring::engine
    MainspringAppData
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_gui_extra
    mainspring::api
  PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

if(MAINSPRING_WITH_FAUST)
  target_link_libraries(MainspringApp PRIVATE mainspring::faust)
  target_compile_definitions(MainspringApp PRIVATE MAINSPRING_WITH_FAUST=1)
  # Ship Faust's standard libraries with the app so import("stdfaust.lib") works anywhere.
  if(APPLE)
    set(faustlib_dest "$<TARGET_BUNDLE_CONTENT_DIR:MainspringApp>/Resources/faustlibraries")
  else()
    set(faustlib_dest "$<TARGET_FILE_DIR:MainspringApp>/faustlibraries")
  endif()
  add_custom_command(TARGET MainspringApp POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${MAINSPRING_FAUST_LIBRARIES_DIR}" "${faustlib_dest}"
    COMMAND ${CMAKE_COMMAND} -E rm -rf "${faustlib_dest}/.git"
    VERBATIM)
else()
  target_compile_definitions(MainspringApp PRIVATE MAINSPRING_WITH_FAUST=0)
endif()

# The public API's phone page, SDK and reference docs, served by the app.
if(APPLE)
  set(www_dest "$<TARGET_BUNDLE_CONTENT_DIR:MainspringApp>/Resources/www")
else()
  set(www_dest "$<TARGET_FILE_DIR:MainspringApp>/www")
endif()
add_custom_command(TARGET MainspringApp POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/web/remote" "${www_dest}/web/remote"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/sdk/dist" "${www_dest}/sdk/dist"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/docs/api" "${www_dest}/docs/api"
  VERBATIM)

if(APPLE)
  # Re-sign ad hoc after resources are added, so the bundle's seal is valid.
  add_custom_command(TARGET MainspringApp POST_BUILD
    COMMAND codesign --force --deep --sign - "$<TARGET_BUNDLE_DIR:MainspringApp>"
    VERBATIM)
endif()

if(MAINSPRING_BUILD_TESTS)
  # M2 done test: crash-safe scanning and per-track tempo for plugins.
  add_test(NAME host.plugins
    COMMAND MainspringApp --self-test
      "$<GENEX_EVAL:$<TARGET_PROPERTY:MainspringSyncDelay_VST3,JUCE_PLUGIN_ARTEFACT_FILE>>"
      "$<GENEX_EVAL:$<TARGET_PROPERTY:MainspringCrashOnScan_VST3,JUCE_PLUGIN_ARTEFACT_FILE>>")
  set_tests_properties(host.plugins PROPERTIES TIMEOUT 300)
endif()
