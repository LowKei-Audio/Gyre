cmake_minimum_required(VERSION 3.22)

project(Gyre VERSION 1.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Windows: link the C++ runtime statically so the plugin never depends on a
# Visual C++ Redistributable being installed on the user's machine.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(GYRE_BUILD_PLUGIN "Build the VST3 / CLAP / Standalone plugin (needs JUCE)" ON)
option(GYRE_BUILD_CLAP   "Add the CLAP format (clap-juce-extensions)"           ON)
option(GYRE_BUILD_TESTS  "Build the offline DSP tests"                     ON)

include(FetchContent)

# ---------------------------------------------------------------------------
# DSP core: header-only, plain C++, no JUCE. Shared by the plugin and tests.
add_library(gyre_dsp INTERFACE)
target_include_directories(gyre_dsp INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/src)

# ---------------------------------------------------------------------------
if(GYRE_BUILD_PLUGIN)
    # Pinned for reproducible builds. Local override:
    #   -DFETCHCONTENT_SOURCE_DIR_JUCE=/path/to/JUCE
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        9.0.3
        GIT_SHALLOW    ON)
    FetchContent_MakeAvailable(JUCE)

    # JUCE has no built-in CLAP, so CLAP comes from clap-juce-extensions.
    # Pinned to the same commit as the rest of the LowKei Audio family.
    # Local override: -DFETCHCONTENT_SOURCE_DIR_CLAP-JUCE-EXTENSIONS=/path
    if(GYRE_BUILD_CLAP)
        FetchContent_Declare(clap-juce-extensions
            GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
            GIT_TAG        7adee3a1bd4684d4caa5601100e364abccff4b4d
            GIT_SUBMODULES_RECURSE ON)
        FetchContent_MakeAvailable(clap-juce-extensions)
    endif()

    add_subdirectory(src)

    # Headless checker: UI snapshots, state checks and audio through every factory preset.
    # Compiles the plugin's own sources (not the VST3 wrapper) as a plain app.
    juce_add_console_app(gyre_check PRODUCT_NAME "gyre_check")
    target_sources(gyre_check PRIVATE tools/Check.cpp ${GYRE_PLUGIN_SOURCES})
    target_include_directories(gyre_check PRIVATE src)
    target_compile_definitions(gyre_check PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1   # "host" mode loads the built VST3
        JucePlugin_Name="Gyre"
        JucePlugin_VersionString="${PROJECT_VERSION}")
    target_link_libraries(gyre_check PRIVATE gyre_dsp GyreAssets juce::juce_audio_utils
                                                   juce::juce_recommended_config_flags)
endif()

# ---------------------------------------------------------------------------
if(GYRE_BUILD_TESTS)
    FetchContent_Declare(Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG        v3.16.0
        GIT_SHALLOW    ON)
    FetchContent_MakeAvailable(Catch2)

    enable_testing()
    add_executable(gyre_tests tests/DspTests.cpp tests/StaticTests.cpp tests/PlayTests.cpp tests/TwinTests.cpp)
    target_link_libraries(gyre_tests PRIVATE gyre_dsp Catch2::Catch2WithMain)
    add_test(NAME dsp COMMAND gyre_tests)
endif()
