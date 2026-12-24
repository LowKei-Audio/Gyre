# Gyre plugin targets (VST3 + CLAP + Standalone; AU added automatically on macOS).

# Embedded font (SIL OFL 1.1, see resources/fonts/OFL-Barlow.txt), so the UI
# renders identically on every OS instead of using each system's default.
juce_add_binary_data(GyreAssets
    NAMESPACE GyreAssets
    SOURCES
        ${PROJECT_SOURCE_DIR}/resources/fonts/BarlowSemiCondensed-Medium.ttf
        ${PROJECT_SOURCE_DIR}/resources/fonts/BarlowSemiCondensed-SemiBold.ttf)
set_target_properties(GyreAssets PROPERTIES POSITION_INDEPENDENT_CODE ON)

set(GYRE_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND GYRE_FORMATS AU)
endif()

juce_add_plugin(Gyre
    PRODUCT_NAME             "Gyre"
    COMPANY_NAME             "LowKei Audio"
    BUNDLE_ID                "com.lowkeiaudio.gyre"
    PLUGIN_MANUFACTURER_CODE Lwka          # 4 chars, at least one uppercase
    PLUGIN_CODE              Gyre          # unique per plugin; never change once shipped
    FORMATS                  ${GYRE_FORMATS}
    IS_SYNTH                 FALSE
    NEEDS_MIDI_INPUT         TRUE          # 1.1: MIDI Learn and the MIDI pads
    NEEDS_MIDI_OUTPUT        FALSE
    IS_MIDI_EFFECT           FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES          Fx Modulation
    AU_MAIN_TYPE             kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD  FALSE)        # CI and local builds never touch system folders

# CLAP wrapper (FL Studio, Bitwig, Reaper). The ID is stored in every host
# project that uses the plugin, so never change it once shipped.
if(GYRE_BUILD_CLAP)
    clap_juce_extensions_plugin(TARGET Gyre
        CLAP_ID       "com.lowkeiaudio.gyre"
        CLAP_FEATURES audio-effect phaser filter stereo)
endif()

# Shared with the headless checker (tools/Check.cpp).
set(GYRE_PLUGIN_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/Parameters.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/PluginProcessor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/PluginEditor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/presets/FactoryPresets.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/presets/PresetManager.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/GyreLookAndFeel.cpp
    PARENT_SCOPE)

target_sources(Gyre PRIVATE
    Parameters.cpp
    PluginProcessor.cpp
    PluginEditor.cpp
    presets/FactoryPresets.cpp
    presets/PresetManager.cpp
    ui/GyreLookAndFeel.cpp)

target_compile_definitions(Gyre PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Gyre
    PRIVATE
        gyre_dsp
        GyreAssets
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
