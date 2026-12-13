/**
 * test_plugin_processor.cpp
 *
 * JUCE-linked Catch2 tests for LyrebirdAudioProcessor state management.
 *
 * Covers:
 *  - Versioned XML state round-trip
 *  - Defaults for all parameters
 *  - getBypassParameter() returns the bypass parameter
 */

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "PluginProcessor.h"

using Catch::Matchers::WithinAbs;

// ---------------------------------------------------------------------------
// Tests: parameter defaults
// ---------------------------------------------------------------------------

TEST_CASE("LyrebirdAudioProcessor – new parameter defaults", "[processor]") {
    LyrebirdAudioProcessor proc;

    REQUIRE(proc.dryWetParam     != nullptr);
    REQUIRE(proc.bypassParam     != nullptr);
    REQUIRE(proc.inputGainParam  != nullptr);
    REQUIRE(proc.outputGainParam != nullptr);

    REQUIRE_THAT(proc.dryWetParam->get(),     WithinAbs(1.0f, 0.001f));
    REQUIRE      (proc.bypassParam->get()     == false);
    REQUIRE_THAT(proc.inputGainParam->get(),  WithinAbs(0.0f, 0.001f));
    REQUIRE_THAT(proc.outputGainParam->get(), WithinAbs(0.0f, 0.001f));
}

TEST_CASE("LyrebirdAudioProcessor – parameter IDs are correct", "[processor]") {
    // Verify the APVTS-registered parameter IDs match what the rest of the
    // code (editor, processBlock) expects.
    LyrebirdAudioProcessor proc;

    REQUIRE(proc.apvts_.getParameter("dryWet")     != nullptr);
    REQUIRE(proc.apvts_.getParameter("bypass")      != nullptr);
    REQUIRE(proc.apvts_.getParameter("inputGain")   != nullptr);
    REQUIRE(proc.apvts_.getParameter("outputGain")  != nullptr);

    // modelSize parameter has been removed
    REQUIRE(proc.apvts_.getParameter("modelSize")   == nullptr);
}

// ---------------------------------------------------------------------------
// Tests: host bypass integration
// ---------------------------------------------------------------------------

TEST_CASE("LyrebirdAudioProcessor – getBypassParameter", "[processor]") {
    LyrebirdAudioProcessor proc;
    REQUIRE(proc.getBypassParameter() != nullptr);
    REQUIRE(proc.getBypassParameter() == proc.bypassParam);
}

// ---------------------------------------------------------------------------
// Tests: new XML state round-trip
// ---------------------------------------------------------------------------

TEST_CASE("LyrebirdAudioProcessor – state round-trip (new XML format)", "[processor]") {
    LyrebirdAudioProcessor proc;

    // Set non-default values on all parameters
    *proc.dryWetParam     = 0.5f;
    *proc.bypassParam     = true;
    *proc.inputGainParam  = 6.0f;
    *proc.outputGainParam = -3.0f;

    // Serialise to new XML format
    juce::MemoryBlock stateData;
    proc.getStateInformation(stateData);

    // Verify the data is XML (getXmlFromBinary must succeed)
    auto xmlCheck = juce::AudioProcessor::getXmlFromBinary(
        stateData.getData(), static_cast<int>(stateData.getSize()));
    REQUIRE(xmlCheck != nullptr);
    REQUIRE(xmlCheck->hasTagName("LyrebirdState"));
    REQUIRE(xmlCheck->getIntAttribute("version", 0) == 1);

    // Restore into a fresh processor
    LyrebirdAudioProcessor proc2;
    proc2.setStateInformation(stateData.getData(),
                               static_cast<int>(stateData.getSize()));

    REQUIRE_THAT(proc2.dryWetParam->get(),     WithinAbs(0.5f,  0.001f));
    REQUIRE      (proc2.bypassParam->get()     == true);
    REQUIRE_THAT(proc2.inputGainParam->get(),  WithinAbs(6.0f,  0.001f));
    REQUIRE_THAT(proc2.outputGainParam->get(), WithinAbs(-3.0f, 0.001f));
}

TEST_CASE("LyrebirdAudioProcessor – round-trip with no model loaded", "[processor]") {
    // A fresh processor has an empty model path; that must survive a round-trip.
    LyrebirdAudioProcessor proc;
    REQUIRE(proc.getLoadedModelPath().isEmpty());

    juce::MemoryBlock stateData;
    proc.getStateInformation(stateData);

    LyrebirdAudioProcessor proc2;
    proc2.setStateInformation(stateData.getData(),
                               static_cast<int>(stateData.getSize()));

    REQUIRE(proc2.getLoadedModelPath().isEmpty());
}

TEST_CASE("LyrebirdAudioProcessor – missing model file leaves path empty", "[processor]") {
    // State XML referencing a file that does not exist on this machine must not
    // leave loadedModelPath_ set to a stale value — getLoadedModelPath() and
    // isModelLoaded() must stay consistent (both indicating "nothing loaded").
    LyrebirdAudioProcessor proc;

    // Build a versioned XML state manually, pointing to a path that cannot exist.
    juce::XmlElement root("LyrebirdState");
    root.setAttribute("version", 1);
    root.setAttribute("modelPath", "/nonexistent/path/that/does/not/exist.json");
    root.setAttribute("editorScale", 1.0);

    juce::MemoryBlock stateData;
    juce::AudioProcessor::copyXmlToBinary(root, stateData);

    proc.setStateInformation(stateData.getData(), static_cast<int>(stateData.getSize()));

    REQUIRE(proc.getLoadedModelPath().isEmpty());
    REQUIRE(!proc.isModelLoaded());
}

TEST_CASE("LyrebirdAudioProcessor – unrecognised state data is ignored", "[processor]") {
    // Corrupt / foreign data must not crash or modify defaults.
    const char garbage[] = { 0x01, 0x02, 0x03, 0x04, 0x05 };

    LyrebirdAudioProcessor proc;
    REQUIRE_NOTHROW(proc.setStateInformation(garbage, static_cast<int>(sizeof(garbage))));

    // All parameters must remain at their defaults
    REQUIRE_THAT(proc.dryWetParam->get(),     WithinAbs(1.0f, 0.001f));
    REQUIRE      (proc.bypassParam->get()     == false);
    REQUIRE_THAT(proc.inputGainParam->get(),  WithinAbs(0.0f, 0.001f));
    REQUIRE_THAT(proc.outputGainParam->get(), WithinAbs(0.0f, 0.001f));
}
