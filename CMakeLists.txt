# T000R! - the plugin (VST3; AU on the Mac, LV2 on Linux) and the standalone app, with JUCE 8.
#   cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release
# JUCE comes from GitHub (or -DTOOR_JUCE_DIR=/path/to/JUCE).
cmake_minimum_required(VERSION 3.22)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    endif()
endif()
# Windows: build the MSVC runtime into the plugin (no MSVCP140.dll needed). Must be set before project(),
# and MSVC is not known yet there, so check WIN32. Otherwise hosts with an older runtime DLL fail to scan it.
if(WIN32)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# the version: the one in VERSION (the release's, the downloads', the one the DAW shows)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" TOOR_VERSION)
string(STRIP "${TOOR_VERSION}" TOOR_VERSION)
project(TOOR VERSION ${TOOR_VERSION} LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(TOOR_JUCE_DIR "" CACHE PATH "a JUCE checkout (empty: from GitHub)")
if(TOOR_JUCE_DIR)
    add_subdirectory(${TOOR_JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()

# TOOR_LOCAL_TEST: the VST3 alone, without ALSA, JACK or the X extensions (a build machine without them)
set(TOOR_FORMATS VST3 Standalone)
if(TOOR_LOCAL_TEST)
    set(TOOR_FORMATS VST3)
endif()
if(APPLE)
    list(APPEND TOOR_FORMATS AU)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT TOOR_LOCAL_TEST)
    list(APPEND TOOR_FORMATS LV2)
endif()

juce_add_plugin(Toor
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/res/icon.png"    # the app icon (tools/icon/make_icon.py in swtd-common)
    PRODUCT_NAME "T000R"
    PLUGIN_NAME "T000R!"
    COMPANY_NAME "swtdr34mz"
    BUNDLE_ID "com.swtdr34mz.t000r"
    LV2URI "https://github.com/swtdr34mz-afk/T000R"
    PLUGIN_MANUFACTURER_CODE Swtd
    PLUGIN_CODE T00r
    FORMATS ${TOOR_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Drum
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    MICROPHONE_PERMISSION_ENABLED FALSE
    # the standalone's Audio/MIDI settings have a "Bluetooth MIDI" button; without this text macOS kills the app
    BLUETOOTH_PERMISSION_ENABLED TRUE
    BLUETOOTH_PERMISSION_TEXT "T000R uses Bluetooth to connect Bluetooth MIDI keyboards and controllers.")

file(GLOB TOOR_PARTS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/res/parts/*.png)   # (tools/parts/render_parts.py)
juce_add_binary_data(ToorData SOURCES ${TOOR_PARTS}
    fonts/FiraSans-SemiBold.ttf
    fonts/FiraSans-Bold.ttf)

set(TOOR_SOURCES
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/ui/Panel.cpp
    src/ui/Render.cpp
    src/ui/Parts.cpp
    src/ui/Studio.cpp
    dsp/Engine.cpp
    dsp/Params.cpp
    dsp/Presets.cpp
    swtd-remote/SwtdRemote.cpp)
target_sources(Toor PRIVATE ${TOOR_SOURCES})
target_include_directories(Toor PRIVATE dsp src swtd-remote)

target_compile_definitions(Toor PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)
if(TOOR_LOCAL_TEST)
    target_compile_definitions(Toor PUBLIC JUCE_ALSA=0 JUCE_JACK=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0
        JUCE_USE_XCURSOR=0 JUCE_USE_XSHM=0)
endif()

target_link_libraries(Toor PRIVATE
    ToorData
    juce::juce_audio_utils
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

# a picture of the editor, without a window (tools/snapshot.cpp): -DTOOR_SNAPSHOT=ON
option(TOOR_SNAPSHOT "build ToorShot, the editor's picture" OFF)
if(TOOR_SNAPSHOT)
    juce_add_console_app(ToorShot PRODUCT_NAME "ToorShot")
    target_sources(ToorShot PRIVATE tools/snapshot.cpp ${TOOR_SOURCES})
    target_include_directories(ToorShot PRIVATE dsp src swtd-remote)
    target_compile_definitions(ToorShot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1
        JucePlugin_Build_Standalone=0 JUCE_ALSA=0 JUCE_JACK=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0)
    target_link_libraries(ToorShot PRIVATE ToorData juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()

# the demo, filmed by the plugin itself (tools/film.cpp): -DTOOR_FILM=ON
option(TOOR_FILM "build ToorFilm, the demo's frames and sound" OFF)
if(TOOR_FILM)
    juce_add_console_app(ToorFilm PRODUCT_NAME "ToorFilm")
    target_sources(ToorFilm PRIVATE tools/film.cpp ${TOOR_SOURCES})
    target_include_directories(ToorFilm PRIVATE dsp src swtd-remote)
    target_compile_definitions(ToorFilm PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1
        JucePlugin_Build_Standalone=0 JUCE_ALSA=0 JUCE_JACK=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0)
    target_link_libraries(ToorFilm PRIVATE ToorData juce::juce_audio_utils juce::juce_audio_formats juce::juce_recommended_config_flags)
endif()

# the plugin standard's own test: cmake -DSWTD_STANDARD=ON, target StandardTest (run by the build's job "standard")
include(common/tools/standard.cmake)
