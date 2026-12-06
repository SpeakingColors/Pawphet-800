cmake_minimum_required(VERSION 3.22)
project(Pawphet800 VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Offline engine renderer (no JUCE needed), used by tools/parity.js
add_executable(pawphet_render tools/render.cpp)
target_include_directories(pawphet_render PRIVATE include)

# Plugin. Pass -DPAWPHET_JUCE_DIR=/path/to/JUCE to use a local JUCE, otherwise JUCE is fetched.
option(PAWPHET_BUILD_PLUGIN "Build the VST3 plugin and standalone" ON)
if(PAWPHET_BUILD_PLUGIN)
  if(PAWPHET_JUCE_DIR)
    add_subdirectory(${PAWPHET_JUCE_DIR} juce)
  else()
    include(FetchContent)
    FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.16-security GIT_SHALLOW ON)
    FetchContent_MakeAvailable(juce)
  endif()

  juce_add_binary_data(PawphetAssets SOURCES assets/skin.png assets/skin_fx.png assets/skin_mod.png)
  set_target_properties(PawphetAssets PROPERTIES POSITION_INDEPENDENT_CODE ON)

  juce_add_plugin(Pawphet800
    COMPANY_NAME "Studio 87"
    BUNDLE_ID "com.studio87.pawphet800"
    PLUGIN_MANUFACTURER_CODE Spkc
    PLUGIN_CODE Paw8
    FORMATS VST3 Standalone
    PRODUCT_NAME "Pawphet-800"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Instrument Synth
    COPY_PLUGIN_AFTER_BUILD FALSE)

  target_sources(Pawphet800 PRIVATE src/PluginProcessor.cpp src/PluginEditor.cpp)
  target_include_directories(Pawphet800 PRIVATE include src src/ui)
  target_compile_definitions(Pawphet800 PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1)
  target_link_libraries(Pawphet800 PRIVATE PawphetAssets
    juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()

# Offline processor check (console app, runs the real processor without a window). Off by default: -DPAWPHET_BUILD_CHECK=ON
option(PAWPHET_BUILD_CHECK "Build the offline processor check" OFF)
if(PAWPHET_BUILD_PLUGIN AND PAWPHET_BUILD_CHECK)
  juce_add_console_app(Pawphet800Check PRODUCT_NAME "Pawphet800Check")
  target_sources(Pawphet800Check PRIVATE tools/proccheck.cpp src/PluginProcessor.cpp src/PluginEditor.cpp)
  target_include_directories(Pawphet800Check PRIVATE include src src/ui)
  target_compile_definitions(Pawphet800Check PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1 JucePlugin_Name="Pawphet-800" JucePlugin_VersionString="0.1.0" JucePlugin_VersionCode=0x100 JucePlugin_Manufacturer="Studio 87" JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1 JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0 JucePlugin_ManufacturerCode=0x53706b63 JucePlugin_PluginCode=0x50617738)
  target_link_libraries(Pawphet800Check PRIVATE PawphetAssets juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags)
endif()
