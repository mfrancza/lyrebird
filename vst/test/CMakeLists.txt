# Unit tests for Lyrebird DSP components
#
# Can be built standalone or as part of the main project.
# test_plugin_processor requires the JUCE-linked shared code and is only
# built when this directory is included from the top-level CMakeLists.txt
# (i.e. not when built standalone).

# Only set project if building standalone
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    cmake_minimum_required(VERSION 3.21)
    project(LyrebirdTests)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(LYREBIRD_STANDALONE_TESTS ON)
else()
    set(LYREBIRD_STANDALONE_TESTS OFF)
endif()

# Fetch Catch2 for testing
include(FetchContent)
FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.4.0
)
FetchContent_MakeAvailable(Catch2)

# Only add RTNeural if building standalone (not already added by parent)
if(LYREBIRD_STANDALONE_TESTS AND NOT TARGET RTNeural)
    set(RTNEURAL_XSIMD ON CACHE BOOL "Use XSIMD backend")
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../modules/RTNeural rtneural_build)
endif()

# ---------------------------------------------------------------------------
# Ring buffer tests (no RTNeural or JUCE dependency)
# ---------------------------------------------------------------------------
add_executable(test_ring_buffer
    test_ring_buffer.cpp
)

target_include_directories(test_ring_buffer
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../plugin/Source
)

target_link_libraries(test_ring_buffer
    PRIVATE
        Catch2::Catch2WithMain
)

# ---------------------------------------------------------------------------
# Neural model tests (RTNeural, no JUCE)
# ---------------------------------------------------------------------------
add_executable(test_neural_model
    test_neural_model.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../plugin/Source/dsp/NeuralFIRModel.cpp
)

target_include_directories(test_neural_model
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../plugin/Source
        ${CMAKE_CURRENT_SOURCE_DIR}/../modules/RTNeural/modules/json
)

target_link_libraries(test_neural_model
    PRIVATE
        Catch2::Catch2WithMain
        RTNeural
)

# ---------------------------------------------------------------------------
# MeterBallistics tests (plain C++, no JUCE or RTNeural dependency)
# ---------------------------------------------------------------------------
add_executable(test_meter_ballistics
    test_meter_ballistics.cpp
)

target_include_directories(test_meter_ballistics
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../plugin/Source
)

target_link_libraries(test_meter_ballistics
    PRIVATE
        Catch2::Catch2WithMain
)

# ---------------------------------------------------------------------------
# Plugin processor tests (JUCE-linked, requires parent project)
#
# Links against LyrebirdVST – the CMake target created by juce_add_plugin.
# JUCE creates a STATIC library named LyrebirdVST (OUTPUT_NAME
# "Lyrebird_SharedCode") that contains all compiled plugin source files and
# their JUCE compile definitions.  RTNeural is a PRIVATE dependency of
# LyrebirdVST and is not propagated automatically, so it must be linked
# explicitly here.
# ---------------------------------------------------------------------------
if(NOT LYREBIRD_STANDALONE_TESTS)
    add_executable(test_plugin_processor
        test_plugin_processor.cpp
    )

    target_include_directories(test_plugin_processor
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/../plugin/Source
    )

    target_compile_definitions(test_plugin_processor
        PRIVATE
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            FIXTURES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
    )

    target_link_libraries(test_plugin_processor
        PRIVATE
            LyrebirdVST
            juce::juce_audio_processors
            RTNeural
            Catch2::Catch2WithMain
    )
endif()

# ---------------------------------------------------------------------------
# Register DSP tests with CTest
# ---------------------------------------------------------------------------
include(CTest)
include(Catch)
catch_discover_tests(test_ring_buffer)
catch_discover_tests(test_neural_model)
catch_discover_tests(test_meter_ballistics)
if(NOT LYREBIRD_STANDALONE_TESTS)
    catch_discover_tests(test_plugin_processor)
endif()
