/**
 * test_plugin_processor.cpp
 *
 * JUCE-linked Catch2 tests for LyrebirdAudioProcessor state management.
 *
 * Covers:
 *  - New-format state round-trip (versioned XML)
 *  - Loading a legacy binary blob written by the previous release
 *  - Defaults for the new inputGain and outputGain parameters
 *  - getBypassParameter() returns the bypass parameter
 */

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "PluginProcessor.h"

using Catch::Matchers::WithinAbs;

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

/** Build a legacy binary blob: float mix, bool bypass, String path, int size. */
static juce::MemoryBlock makeLegacyBlob(float mix, bool bypass,
                                         const juce::String& path, int size) {
    juce::MemoryBlock blob;
    juce::MemoryOutputStream stream(blob, true);
    stream.writeFloat(mix);
    stream.writeBool(bypass);
    stream.writeString(path);
    stream.writeInt(size);
    return blob;
}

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

TEST_CASE("LyrebirdAudioProcessor – parameter IDs are stable", "[processor]") {
    // The host-visible parameter IDs must not change between releases.
    LyrebirdAudioProcessor proc;

    REQUIRE(proc.apvts_.getParameter("dryWet")    != nullptr);
    REQUIRE(proc.apvts_.getParameter("bypass")     != nullptr);
    REQUIRE(proc.apvts_.getParameter("inputGain")  != nullptr);
    REQUIRE(proc.apvts_.getParameter("outputGain") != nullptr);

    // modelSize parameter has been removed
    REQUIRE(proc.apvts_.getParameter("modelSize")  == nullptr);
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

TEST_CASE("LyrebirdAudioProcessor – round-trip preserves model path", "[processor]") {
    // Load legacy state that carries a model path, then round-trip through
    // the new XML format.  The path must survive the full cycle even if the
    // file no longer exists on disk.
    const juce::String fakePath = "/old/legacy/my_effect.json";
    auto legacyBlob = makeLegacyBlob(0.8f, false, fakePath, 2 /*Large*/);

    LyrebirdAudioProcessor proc;
    proc.setStateInformation(legacyBlob.getData(),
                              static_cast<int>(legacyBlob.getSize()));

    REQUIRE(proc.getLoadedModelPath() == fakePath);

    // Round-trip through new XML
    juce::MemoryBlock xmlBlob;
    proc.getStateInformation(xmlBlob);

    LyrebirdAudioProcessor proc2;
    proc2.setStateInformation(xmlBlob.getData(),
                               static_cast<int>(xmlBlob.getSize()));

    REQUIRE(proc2.getLoadedModelPath() == fakePath);
}

// ---------------------------------------------------------------------------
// Tests: legacy binary state loading
// ---------------------------------------------------------------------------

TEST_CASE("LyrebirdAudioProcessor – legacy binary blob loads correctly",
          "[processor]") {
    // Simulate state saved by the previous release:
    //   float mix=0.75, bool bypass=true, String path="/old/model.json", int size=1
    auto blob = makeLegacyBlob(0.75f, true, "/old/model.json", 1 /*Medium*/);

    LyrebirdAudioProcessor proc;
    proc.setStateInformation(blob.getData(), static_cast<int>(blob.getSize()));

    REQUIRE_THAT(proc.dryWetParam->get(), WithinAbs(0.75f, 0.001f));
    REQUIRE      (proc.bypassParam->get() == true);

    // New parameters must take their defaults (not some garbage value)
    REQUIRE_THAT(proc.inputGainParam->get(),  WithinAbs(0.0f, 0.001f));
    REQUIRE_THAT(proc.outputGainParam->get(), WithinAbs(0.0f, 0.001f));

    // Path is remembered even though the file doesn't exist
    REQUIRE(proc.getLoadedModelPath() == "/old/model.json");
}

TEST_CASE("LyrebirdAudioProcessor – legacy blob with missing path field",
          "[processor]") {
    // Minimum viable legacy blob: just the mix float + bypass bool, no path or size
    juce::MemoryBlock blob;
    {
        juce::MemoryOutputStream stream(blob, true);
        stream.writeFloat(0.3f);
        stream.writeBool(false);
    }

    LyrebirdAudioProcessor proc;
    proc.setStateInformation(blob.getData(), static_cast<int>(blob.getSize()));

    REQUIRE_THAT(proc.dryWetParam->get(), WithinAbs(0.3f, 0.001f));
    REQUIRE      (proc.bypassParam->get() == false);

    // New params keep their defaults
    REQUIRE_THAT(proc.inputGainParam->get(),  WithinAbs(0.0f, 0.001f));
    REQUIRE_THAT(proc.outputGainParam->get(), WithinAbs(0.0f, 0.001f));
}

TEST_CASE("LyrebirdAudioProcessor – legacy blob trailing size is ignored",
          "[processor]") {
    // The old format ends with an int that encoded model size.
    // It must be consumed (not cause a parse failure) and ignored.
    auto blob = makeLegacyBlob(1.0f, false, "", 0 /*Small*/);

    LyrebirdAudioProcessor proc;
    // Must not crash or assert
    REQUIRE_NOTHROW(proc.setStateInformation(blob.getData(),
                                              static_cast<int>(blob.getSize())));

    // inputGain and outputGain stay at default regardless of the size int
    REQUIRE_THAT(proc.inputGainParam->get(),  WithinAbs(0.0f, 0.001f));
    REQUIRE_THAT(proc.outputGainParam->get(), WithinAbs(0.0f, 0.001f));
}
