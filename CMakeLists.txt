cmake_minimum_required(VERSION 3.22)

project(KlangbildMaster VERSION 1.3.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE: liegt der Ordner "JUCE" neben dieser Datei, wird er benutzt,
# sonst wird JUCE automatisch von GitHub geladen.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()
set(KB_FORMATS VST3 Standalone)
if(APPLE)
    set(KB_FORMATS AU VST3 Standalone)
endif()

juce_add_plugin(KlangbildMaster
    COMPANY_NAME "Klangbild"
    BUNDLE_ID "de.klangbild.master"
    PLUGIN_MANUFACTURER_CODE Klbd
    PLUGIN_CODE Kbms
    FORMATS ${KB_FORMATS}
    PRODUCT_NAME "Klangbild Master"
    PLUGIN_NAME "KB Master"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Mastering
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(MasterAssets SOURCES
    Resources/Yellowtail-Regular.ttf
    Resources/Oswald-Medium.ttf
    Resources/Oswald-Regular.ttf)

# Die Mastering-Plugins als Module (gleicher Code wie die Einzel-Plugins)
set(MODULE_SOURCES
    Modules/Pult/PluginProcessor.cpp     Modules/Pult/PluginEditor.cpp
    Modules/Opto/PluginProcessor.cpp     Modules/Opto/PluginEditor.cpp
    Modules/Bus/PluginProcessor.cpp      Modules/Bus/PluginEditor.cpp
    Modules/Trio/PluginProcessor.cpp     Modules/Trio/PluginEditor.cpp
    Modules/Weite/PluginProcessor.cpp    Modules/Weite/PluginEditor.cpp
    Modules/Limit/PluginProcessor.cpp    Modules/Limit/PluginEditor.cpp
    Modules/Samt/PluginProcessor.cpp     Modules/Samt/PluginEditor.cpp
    Modules/Lautheit/PluginProcessor.cpp Modules/Lautheit/PluginEditor.cpp
    Modules/Referenz/PluginProcessor.cpp Modules/Referenz/PluginEditor.cpp)

target_sources(KlangbildMaster PRIVATE
    Source/MasterProcessor.cpp
    Source/MasterEditor.cpp
    Source/MasterRack.cpp
    Shared/RackView.cpp
    Shared/PanelEditor.cpp
    Shared/VintageUI.cpp
    ${MODULE_SOURCES})

target_include_directories(KlangbildMaster PRIVATE Source Shared)

target_compile_definitions(KlangbildMaster PUBLIC
    KB_EMBEDDED=1
    KB_PANEL_COLOUR=0xff3f4247
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(KlangbildMaster
    PRIVATE
        MasterAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
