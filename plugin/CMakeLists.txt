# SPDX-License-Identifier: MPL-2.0
# Pleroma as a plugin: VST3 (macOS, Windows, Linux) and Audio Unit (macOS), and an app of its own. The sound is the
# firmware's own engine, the same two files (app/dsp), run at the FM-1's own rate.
#   cmake -S plugin -B build/plugin -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build/plugin
# -DJUCE_DIR=... uses a copy of JUCE there is already. On macOS the plugins are put in ~/Library/Audio/Plug-Ins, unless -DPLEROMA_INSTALL=OFF.
cmake_minimum_required(VERSION 3.22)
file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/../app/app.h V REGEX "^#define APP_VERSION \"")
string(REGEX REPLACE ".*\"([0-9.]+)[^\"]*\".*" "\\1" PLEROMA_VERSION "${V}")          # (the firmware's: one version for both)
string(REGEX REPLACE ".*\"([^\"]+)\".*" "\\1" PLEROMA_VERSION_TEXT "${V}")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
project(Pleroma VERSION ${PLEROMA_VERSION} LANGUAGES C CXX)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")      # (nothing to install beside it on Windows)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)
option(PLEROMA_INSTALL "Put the plugins in the system's own folders after building" ON)
option(PLEROMA_TESTS "Build the plugin's tests" ON)

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)
if(JUCE_DIR)
  add_subdirectory(${JUCE_DIR} juce)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG e929d107f59a7d14d826236bbe66fcc4ee46fdc8)     # 8.0.18
  FetchContent_MakeAvailable(JUCE)
endif()

# the engine: as the simulator and the emulator build it. (GCC's or Clang's C: on Windows use -T ClangCL)
add_library(pleroma_engine STATIC ${ROOT}/app/dsp/pl_engine.c ${ROOT}/app/dsp/pl_scene.c)
target_include_directories(pleroma_engine PUBLIC ${ROOT}/app/dsp PRIVATE ${ROOT}/base/include)
target_compile_definitions(pleroma_engine PUBLIC PL_HOST)
set_target_properties(pleroma_engine PROPERTIES POSITION_INDEPENDENT_CODE ON C_VISIBILITY_PRESET hidden)
if(MSVC)
  target_compile_options(pleroma_engine PRIVATE -w)
else()
  target_compile_options(pleroma_engine PRIVATE -O2 -ffp-contract=off)     # (the same sound on Intel and Apple's chips)
endif()

if(APPLE)
  set(FORMATS AU VST3 Standalone)
else()
  set(FORMATS VST3 Standalone)
endif()
if(NOT APPLE)
  set(PLEROMA_INSTALL OFF)
endif()
juce_add_plugin(Pleroma
  COMPANY_NAME "BestChickCorea"
  COMPANY_WEBSITE "https://bestchickcorea.github.io/pleroma/"
  BUNDLE_ID "io.github.bestchickcorea.pleroma"
  PRODUCT_NAME "Pleroma"
  DESCRIPTION "Grain synth"
  PLUGIN_MANUFACTURER_CODE Bchc
  PLUGIN_CODE Plrm
  IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT FALSE IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  AU_MAIN_TYPE kAudioUnitType_MusicDevice
  VST3_CATEGORIES Instrument Synth
  COPY_PLUGIN_AFTER_BUILD ${PLEROMA_INSTALL}
  FORMATS ${FORMATS})
target_sources(Pleroma PRIVATE Processor.cpp Editor.cpp)
target_include_directories(Pleroma PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${ROOT}/app)
target_compile_definitions(Pleroma PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0 PLEROMA_VERSION_TEXT="${PLEROMA_VERSION_TEXT}")
target_link_libraries(Pleroma PRIVATE pleroma_engine juce::juce_audio_utils juce::juce_audio_processors
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

if(PLEROMA_TESTS)
  juce_add_console_app(pleroma_plugin_test PRODUCT_NAME "pleroma_plugin_test")
  # (the two sources again, not the plugin's library: that has JUCE inside, and Windows won't have it twice)
  target_sources(pleroma_plugin_test PRIVATE ${ROOT}/tests/plugin/plugin_test.cpp Processor.cpp Editor.cpp)
  target_include_directories(pleroma_plugin_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${ROOT}/app)
  target_compile_definitions(pleroma_plugin_test PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 PLEROMA_VERSION_TEXT="${PLEROMA_VERSION_TEXT}")
  target_link_libraries(pleroma_plugin_test PRIVATE pleroma_engine juce::juce_audio_utils juce::juce_audio_processors
    juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
