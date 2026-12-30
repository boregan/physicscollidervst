cmake_minimum_required(VERSION 3.22)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Oldest macOS supported")
endif()

# JUCE contains C sources, so C must be enabled as well as C++
project(TheCollider VERSION 2.0.0 LANGUAGES C CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(COLLIDER_BUILD_TESTS "Build the test/render tool" OFF)
option(COLLIDER_INSTALL_AFTER_BUILD "Copy the plugins into the user plug-in folders" ON)
set(COLLIDER_JUCE_DIR "" CACHE PATH "Use an existing JUCE checkout instead of downloading one")

if(COLLIDER_JUCE_DIR)
    add_subdirectory("${COLLIDER_JUCE_DIR}" JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.18-security
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(COLLIDER_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND COLLIDER_FORMATS AU)
endif()

juce_add_plugin(TheCollider
    PRODUCT_NAME "The Collider"
    COMPANY_NAME "PhysicsSynthesizers"
    BUNDLE_ID "com.physicssynthesizers.thecollider"
    PLUGIN_MANUFACTURER_CODE Coll
    PLUGIN_CODE Cldr
    FORMATS ${COLLIDER_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    VST3_CATEGORIES Instrument Drum Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD ${COLLIDER_INSTALL_AFTER_BUILD})

juce_add_binary_data(ColliderAssets NAMESPACE Assets SOURCES
    assets/BarlowCondensed-Medium.ttf
    assets/BarlowCondensed-SemiBold.ttf
    assets/BarlowCondensed-Bold.ttf)

target_sources(TheCollider PRIVATE
    src/PluginProcessor.cpp
    src/Samples.cpp
    src/engine/Engine.cpp
    src/engine/Groove.cpp
    src/engine/Scene.cpp
    src/ui/Controls.cpp
    src/ui/Editor.cpp
    src/ui/Panels.cpp
    src/ui/Stage.cpp)

target_include_directories(TheCollider PUBLIC src)

target_compile_definitions(TheCollider PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    # There is no VST2 version to stay compatible with; this is what silences JUCE's VST2/VST3 #error
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(TheCollider
    PRIVATE
        ColliderAssets
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags)

if(COLLIDER_BUILD_TESTS)
    juce_add_console_app(ColliderTests PRODUCT_NAME ColliderTests)
    target_sources(ColliderTests PRIVATE tests/Tests.cpp)
    target_link_libraries(ColliderTests PRIVATE TheCollider)
    target_include_directories(ColliderTests PRIVATE $<TARGET_PROPERTY:TheCollider,INCLUDE_DIRECTORIES>)
    target_compile_definitions(ColliderTests PRIVATE $<TARGET_PROPERTY:TheCollider,COMPILE_DEFINITIONS>)
    enable_testing()
    foreach(group groove engine state samples speed)
        add_test(NAME ${group} COMMAND ColliderTests ${group})
    endforeach()
endif()
