# 3.24.1 is bundled in Visual Studio 2022 v17.4
# 3.24.1 is also bundled in CLion as of 2023
cmake_minimum_required(VERSION 3.24.1)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Load the project-specific CMake helpers.
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake-includes")
include(GitVersion)

# Keep local builds and CI on macOS 12 or newer, including reused build directories.
if (CMAKE_HOST_APPLE)
    if (NOT CMAKE_OSX_DEPLOYMENT_TARGET OR CMAKE_OSX_DEPLOYMENT_TARGET VERSION_LESS "12.0")
        set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS version" FORCE)
    endif ()
    # XcodePrettify enables schemes only for the plugin targets.
    set(CMAKE_XCODE_GENERATE_SCHEME OFF)
endif ()

# Change me!
# This is the internal name of the project and the name of JUCE's shared code "target"
# Note: This cannot have spaces (it may be 2023, but you can't have it all!)
# Worry not, JUCE's PRODUCT_NAME can have spaces (and is DAWs display)
set(PROJECT_NAME "ZLEqualizer")
set(PLUGIN_CODE "Equ2")

# Worry not, JUCE's PRODUCT_NAME can have spaces (and is what DAWs will display)
# You can also just have it be the same thing as PROJECT_NAME
# You may want to append the major version on the end of this (and PROJECT_NAME) ala:
# #  set(PROJECT_NAME "MyPlugin_v${MAJOR_VERSION}")
# Doing so enables major versions to show up in IDEs and DAWs as separate plugins
# allowing you to change parameters and behavior without breaking existing user projects
set(PRODUCT_NAME "ZL Equalizer 2")

# Change me! Used for the MacOS bundle name and Installers
set(COMPANY_NAME "ZL")
set(PLUGIN_MANUFACTURER_CODE "Zliu")

# Change me! Used for the MacOS bundle identifier (and signing)
set(BUNDLE_ID "com.zlaudio.plugins")

set(LV2URI "https://github.com/ZL-Audio/ZLEqualizer2")

# For simplicity, the name of the CMake project is also the name of the target
project(${PROJECT_NAME} VERSION ${CURRENT_VERSION})

if (NOT DEFINED ZL_JUCE_COPY_PLUGIN)
    set(ZL_JUCE_COPY_PLUGIN TRUE)
endif ()

if (CMAKE_SYSTEM_NAME STREQUAL "Linux")
    if (ZL_ACCESSIBILITY)
        message(STATUS "Accessibility support is OFF on Linux")
    endif ()
    set(ZL_ACCESSIBILITY OFF)
elseif (NOT DEFINED ZL_ACCESSIBILITY)
    set(ZL_ACCESSIBILITY ON)
endif ()
if (ZL_ACCESSIBILITY)
    set(ZL_EDITOR_WANTS_KEYBOARD_FOCUS TRUE)
else ()
    set(ZL_EDITOR_WANTS_KEYBOARD_FOCUS FALSE)
endif ()
message(STATUS "Accessibility support is ${ZL_ACCESSIBILITY}")

if (NOT DEFINED ZL_EQ_BAND_NUM)
    message(STATUS "Compiling with default band number: 24")
    add_definitions(-DZL_EQ_BAND_NUM=24)
else ()
    message(STATUS "Compiling with custom band number: ${ZL_EQ_BAND_NUM}")
    add_definitions(-DZL_EQ_BAND_NUM=${ZL_EQ_BAND_NUM})
endif ()

if (DEFINED ZL_JUCE_FORMATS)
    set(FORMATS "${ZL_JUCE_FORMATS}")
else ()
    if (CMAKE_SYSTEM_NAME STREQUAL "Darwin")
        set(FORMATS VST3 AU Standalone)
    else ()
        set(FORMATS VST3 LV2 Standalone)
    endif ()
endif ()

message(STATUS "Formats are ${FORMATS}")

if ("AAX" IN_LIST FORMATS)
    if (CMAKE_SYSTEM_NAME STREQUAL "Darwin")
        if (DEFINED ENV{GITHUB_TOKEN})
            set(JUCE_AAX_COPY_DIR "/Users/runner/Library/Audio/Plug-Ins/AAX")
        else ()
            set(JUCE_AAX_COPY_DIR "/Library/Application Support/Avid/Audio/Plug-Ins")
        endif ()
    elseif (CMAKE_SYSTEM_NAME STREQUAL "Windows")
        set(JUCE_AAX_COPY_DIR "C:/Program Files/Common Files/Avid/Audio/Plug-Ins")
    endif ()
endif ()

# Sanitizer support, comment out to disable
include(Sanitizer)

# Couple tweaks that IMO should be JUCE defaults
include(JUCEDefaults)

# JUCE is setup as a submodule in the /JUCE folder
# Locally, you must run `git submodule update --init --recursive` once
# and later `git submodule update --remote --merge` to keep it up to date
# On Github Actions, this is done as a part of actions/checkout
add_subdirectory(JUCE)

# Add any other modules you want modules here, before the juce_add_plugin call
# juce_add_module("${CMAKE_CURRENT_LIST_DIR}/modules/friz/Source/friz")

# See `docs/CMake API.md` in the JUCE repo for all config options
juce_add_plugin("${PROJECT_NAME}"
        # Icons for the standalone app
        ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/packaging/icon.png"

        # Change me!
        COMPANY_NAME "${COMPANY_NAME}"
        BUNDLE_ID "${BUNDLE_ID}"

        COPY_PLUGIN_AFTER_BUILD ${ZL_JUCE_COPY_PLUGIN}
        AAX_COPY_DIR "${JUCE_AAX_COPY_DIR}"

        # Change me!
        # A four-character plugin id
        # First character MUST be uppercase for AU formats
        PLUGIN_MANUFACTURER_CODE "${PLUGIN_MANUFACTURER_CODE}"

        # Change me!
        # A unique four-character plugin id
        # Note: this must have at least one upper-case character
        PLUGIN_CODE "${PLUGIN_CODE}"
        FORMATS "${FORMATS}"
        LV2URI "${LV2URI}"
        LV2_PLUGIN_CLASS ParaEQPlugin

        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS ${ZL_EDITOR_WANTS_KEYBOARD_FOCUS}

        AU_MAIN_TYPE kAudioUnitType_Effect
        VST3_CATEGORIES EQ
        AAX_CATEGORY AAX_ePlugInCategory_EQ

        MICROPHONE_PERMISSION_ENABLED TRUE
        MICROPHONE_PERMISSION_TEXT "${PRODUCT_NAME} Standalone needs access to your audio interface"
        HARDENED_RUNTIME_ENABLED TRUE
        HARDENED_RUNTIME_OPTIONS com.apple.security.device.audio-input

        PRODUCT_NAME "${PRODUCT_NAME}"
        ZL_EQ_BAND_NUM "${ZL_EQ_BAND_NUM}"
)

# On Linux, JUCE adds -Wl,--no-undefined by default.
# This prevents shared libraries (like VST3) from having unresolved sanitizer symbols.
# We must remove it if sanitizers are enabled, because the host provides the sanitizer runtime.
if (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND (WITH_ADDRESS_SANITIZER OR WITH_THREAD_SANITIZER))
    foreach (target "${PROJECT_NAME}_VST3" "${PROJECT_NAME}_LV2" "${PROJECT_NAME}_Standalone" "${PROJECT_NAME}_SharedCode")
        if (TARGET ${target})
            get_target_property(CURRENT_OPTS ${target} LINK_OPTIONS)
            if (CURRENT_OPTS)
                list(REMOVE_ITEM CURRENT_OPTS "-Wl,--no-undefined")
                set_target_properties(${target} PROPERTIES LINK_OPTIONS "${CURRENT_OPTS}")
            endif ()
        endif ()
    endforeach ()
endif ()

# This lets us use our code in both the JUCE targets and our Test target
# Without running into ODR violations
add_library(SharedCode INTERFACE)

# C++20, please
# Use cxx_std_23 for C++23 (as of CMake v 3.20)
include(SharedCodeDefaults)

# Manually list all .h and .cpp files for the plugin
# If you are like me, you'll use globs for your sanity.
# Just ensure you employ CONFIGURE_DEPENDS so the build system picks up changes
# If you want to appease the CMake gods and avoid globs, manually add files like so:
# set(SourceFiles Source/PluginEditor.h Source/PluginProcessor.h Source/PluginEditor.cpp Source/PluginProcessor.cpp)
file(GLOB_RECURSE SourceFiles CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/source/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/source/*.hpp")
if (NOT ZL_ACCESSIBILITY)
    list(FILTER SourceFiles EXCLUDE REGEX "/source/accessibility/")
endif ()
target_sources(SharedCode INTERFACE ${SourceFiles})

# Adds a BinaryData target for embedding assets into the binary
include(Assets)

# MacOS only: Cleans up folder and target organization on Xcode.
include(XcodePrettify)

# This is where you can set preprocessor definitions for JUCE and your plugin
target_compile_definitions(SharedCode
        INTERFACE

        # JUCE_WEB_BROWSER and JUCE_USE_CURL off by default
        JUCE_WEB_BROWSER=0  # If you set this to 1, add `NEEDS_WEB_BROWSER TRUE` to the `juce_add_plugin` call
        JUCE_USE_CURL=0     # If you set this to 1, add `NEEDS_CURL TRUE` to the `juce_add_plugin` call
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_USE_FLAC=0
        JUCE_USE_OGGVORBIS=0
        JUCE_USE_OPUS=0
        JUCE_USE_WEBP=0
        JUCE_USE_MP3AUDIOFORMAT=0
        JUCE_USE_LAME_AUDIO_FORMAT=0
        JUCE_USE_WINDOWS_MEDIA_FORMAT=0

        # lets the app known if we're Debug or Release
        CMAKE_BUILD_TYPE="${CMAKE_BUILD_TYPE}"
        VERSION="${CURRENT_VERSION}"

        # JucePlugin_Name is for some reason doesn't use the nicer PRODUCT_NAME
        PRODUCT_NAME_WITHOUT_VERSION="${PRODUCT_NAME}"
        #        JUCE_COREGRAPHICS_RENDER_WITH_MULTIPLE_PAINT_CALLS=1
        JUCE_SILENCE_XCODE_15_LINKER_WARNING=1
        ZL_ACCESSIBILITY=$<BOOL:${ZL_ACCESSIBILITY}>
)

# Link to any other modules you added (with juce_add_module) here!
# Usually JUCE modules must have PRIVATE visibility
# See https://github.com/juce-framework/JUCE/blob/master/docs/CMake%20API.md#juce_add_module
# However, with Pamplejuce, you'll link modules to SharedCode with INTERFACE visibility
# This allows the JUCE plugin targets and the Tests target to link against it
target_link_libraries(SharedCode
        INTERFACE
        Assets
        juce_audio_utils
        juce_audio_processors
        juce_gui_basics
        juce_gui_extra
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# add highway
set(ZL_HWY_STATIC_TARGET "NONE" CACHE STRING "Target architecture for static dispatch")
if (ZL_HWY_STATIC_TARGET STREQUAL "NONE")
    message(FATAL_ERROR "ZL_HWY_STATIC_TARGET must be set: SSE2/SSE4/AVX2/NEON/LSX/LASX.")
endif ()
# Plugin bundles must not depend on a separately installed Highway library.
set(HWY_FORCE_STATIC_LIBS ON CACHE BOOL "Link Highway statically" FORCE)
set(HWY_ENABLE_CONTRIB OFF CACHE BOOL "Disable highway contrib library" FORCE)
set(HWY_ENABLE_EXAMPLES OFF CACHE BOOL "Disable highway examples" FORCE)
set(HWY_ENABLE_TESTS OFF CACHE BOOL "Disable highway tests" FORCE)
set(HWY_COMPILE_ONLY_STATIC ON CACHE BOOL "Force highway static dispatch" FORCE)
if (ZL_HWY_STATIC_TARGET STREQUAL "NEON")
    set(ZL_HWY_ARCH_FLAGS "-march=armv8-a+simd")
elseif (ZL_HWY_STATIC_TARGET STREQUAL "SSE2")
    set(ZL_HWY_ARCH_FLAGS "-march=x86-64")
elseif (ZL_HWY_STATIC_TARGET STREQUAL "SSE4")
    set(ZL_HWY_ARCH_FLAGS "-march=x86-64-v2" "-maes" "-mpclmul")
elseif (ZL_HWY_STATIC_TARGET STREQUAL "AVX2")
    set(ZL_HWY_ARCH_FLAGS "-march=x86-64-v3" "-maes" "-mpclmul")
elseif (ZL_HWY_STATIC_TARGET STREQUAL "LSX")
    set(ZL_HWY_ARCH_FLAGS "-mlsx")
elseif (ZL_HWY_STATIC_TARGET STREQUAL "LASX")
    set(ZL_HWY_ARCH_FLAGS "-mlasx")
else ()
    message(FATAL_ERROR "Unsupported ZL_HWY_STATIC_TARGET chosen: ${ZL_HWY_STATIC_TARGET}")
endif ()
message(STATUS "SIMD target is ${ZL_HWY_STATIC_TARGET}")
target_compile_definitions(SharedCode INTERFACE HWY_COMPILE_ONLY_STATIC)
target_compile_options(SharedCode INTERFACE ${ZL_HWY_ARCH_FLAGS})
add_compile_definitions(HWY_COMPILE_ONLY_STATIC)
add_compile_options(${ZL_HWY_ARCH_FLAGS})
add_subdirectory(highway)
target_link_libraries(SharedCode INTERFACE hwy)
target_link_options(SharedCode INTERFACE ${ZL_HWY_ARCH_FLAGS})

# Link our SharedCode target
target_link_libraries("${PROJECT_NAME}" PRIVATE SharedCode)

option(BUILD_TESTING "Build the plugin's tests" OFF)
if (BUILD_TESTING)
    enable_testing()
    add_executable(parallel_routing_test tests/parallel_routing.cpp)
    target_include_directories(parallel_routing_test PRIVATE source)
    target_link_libraries(parallel_routing_test PRIVATE hwy)
    add_test(NAME parallel_routing COMMAND parallel_routing_test)
endif ()

# Pass some config to GA (like our PRODUCT_NAME)
include(GitHubENV)
