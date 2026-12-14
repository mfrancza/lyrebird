/**
 * test_plugin_processor.cpp
 *
 * JUCE-linked Catch2 tests for LyrebirdAudioProcessor state management.
 *
 * Covers:
 *  - Versioned XML state round-trip
 *  - Defaults for all parameters
 *  - getBypassParameter() returns the bypass parameter
 *  - Automatic model size detection from the model file config
 *  - Unsupported model configuration is rejected
 *  - Missing model file on restore enters Missing state
 *  - A failed load leaves the previously loaded model running
 */

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "PluginProcessor.h"

using Catch::Matchers::WithinAbs;

// Path to the Large test fixture (buffer=512, hidden=128, layers=3)
static const char* LARGE_MODEL_PATH = FIXTURES_DIR "/test_model.json";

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

// ---------------------------------------------------------------------------
// Tests: model size detection
// ---------------------------------------------------------------------------

TEST_CASE("LyrebirdAudioProcessor – initial status is Empty", "[processor][model]") {
    LyrebirdAudioProcessor proc;
    REQUIRE(proc.getModelStatus().state == ModelStatus::State::Empty);
    REQUIRE(!proc.isModelLoaded());
    REQUIRE(proc.getLoadedModelPath().isEmpty());
}

TEST_CASE("LyrebirdAudioProcessor – detectModelSize for all three presets", "[processor][model]") {
    using lyrebird::ModelSize;
    using lyrebird::detectModelSize;

    // Small: buffer=128, hidden=32, layers=2
    auto small = detectModelSize(128, 32, 2);
    REQUIRE(small.has_value());
    REQUIRE(*small == ModelSize::Small);

    // Medium: buffer=256, hidden=64, layers=2
    auto medium = detectModelSize(256, 64, 2);
    REQUIRE(medium.has_value());
    REQUIRE(*medium == ModelSize::Medium);

    // Large: buffer=512, hidden=128, layers=3
    auto large = detectModelSize(512, 128, 3);
    REQUIRE(large.has_value());
    REQUIRE(*large == ModelSize::Large);
}

TEST_CASE("LyrebirdAudioProcessor – detectModelSize rejects unsupported config", "[processor][model]") {
    using lyrebird::detectModelSize;

    // Wrong buffer_length
    REQUIRE(!detectModelSize(1024, 128, 3).has_value());
    // Wrong hidden_size
    REQUIRE(!detectModelSize(512,  64,  3).has_value());
    // Wrong num_layers
    REQUIRE(!detectModelSize(512,  128, 2).has_value());
    // All wrong
    REQUIRE(!detectModelSize(0, 0, 0).has_value());
}

TEST_CASE("LyrebirdAudioProcessor – loadModel detects Large from fixture", "[processor][model]") {
    LyrebirdAudioProcessor proc;

    juce::File modelFile(LARGE_MODEL_PATH);
    if (!modelFile.existsAsFile())
        SKIP("Test fixture not found: " LARGE_MODEL_PATH);

    bool ok = proc.loadModel(modelFile);
    REQUIRE(ok);

    ModelStatus status = proc.getModelStatus();
    REQUIRE(status.state == ModelStatus::State::Loaded);
    REQUIRE(status.size  == lyrebird::ModelSize::Large);
    REQUIRE(status.file  == modelFile.getFullPathName());
    REQUIRE(status.lastError.isEmpty());
    REQUIRE(proc.isModelLoaded());
}

TEST_CASE("LyrebirdAudioProcessor – unsupported config is rejected with an error", "[processor][model]") {
    // Create a temporary JSON with an unsupported configuration.
    juce::TemporaryFile tmpFile(".json");
    {
        juce::FileOutputStream out(tmpFile.getFile());
        out.writeText(
            R"({"config":{"buffer_length":1024,"hidden_size":256,"num_layers":4},"layers":[]})",
            false, false, nullptr);
    }

    LyrebirdAudioProcessor proc;
    bool ok = proc.loadModel(tmpFile.getFile());
    REQUIRE(!ok);

    ModelStatus status = proc.getModelStatus();
    REQUIRE(status.state != ModelStatus::State::Loaded);
    REQUIRE(status.lastError.isNotEmpty());
    // Error must name the configuration found.
    REQUIRE(status.lastError.contains("1024"));
    REQUIRE(status.lastError.contains("256"));
    REQUIRE(status.lastError.contains("4"));
}

// ---------------------------------------------------------------------------
// Tests: missing file on restore
// ---------------------------------------------------------------------------

TEST_CASE("LyrebirdAudioProcessor – missing model file on restore enters Missing state", "[processor][model]") {
    // State XML referencing a file that does not exist on this machine must
    // enter the Missing state so the path is preserved for future saves.
    LyrebirdAudioProcessor proc;

    juce::XmlElement root("LyrebirdState");
    root.setAttribute("version", 1);
    root.setAttribute("modelPath", "/nonexistent/path/that/does/not/exist.json");
    root.setAttribute("editorScale", 1.0);

    juce::MemoryBlock stateData;
    juce::AudioProcessor::copyXmlToBinary(root, stateData);

    proc.setStateInformation(stateData.getData(), static_cast<int>(stateData.getSize()));

    ModelStatus status = proc.getModelStatus();
    REQUIRE(status.state == ModelStatus::State::Missing);
    // Path is preserved so it survives subsequent saves.
    REQUIRE(status.file.isNotEmpty());
    REQUIRE(status.file.contains("nonexistent"));
    // No model is active.
    REQUIRE(!proc.isModelLoaded());
}

TEST_CASE("LyrebirdAudioProcessor – missing path is preserved in saved state", "[processor][model]") {
    // After a Missing restore the path must be re-saved so the session keeps
    // tracking it until the user loads a replacement.
    LyrebirdAudioProcessor proc;
    const juce::String missingPath = "/nonexistent/path/model.json";

    juce::XmlElement root("LyrebirdState");
    root.setAttribute("version", 1);
    root.setAttribute("modelPath", missingPath);
    root.setAttribute("editorScale", 1.0);

    juce::MemoryBlock stateData;
    juce::AudioProcessor::copyXmlToBinary(root, stateData);
    proc.setStateInformation(stateData.getData(), static_cast<int>(stateData.getSize()));

    // Re-save state: the path must still be there.
    juce::MemoryBlock stateData2;
    proc.getStateInformation(stateData2);

    auto xmlCheck = juce::AudioProcessor::getXmlFromBinary(
        stateData2.getData(), static_cast<int>(stateData2.getSize()));
    REQUIRE(xmlCheck != nullptr);
    REQUIRE(xmlCheck->getStringAttribute("modelPath") == missingPath);
}

// ---------------------------------------------------------------------------
// Tests: failed load keeps the previous model
// ---------------------------------------------------------------------------

TEST_CASE("LyrebirdAudioProcessor – failed load leaves previous model running", "[processor][model]") {
    LyrebirdAudioProcessor proc;

    // Load the valid fixture first.
    juce::File modelFile(LARGE_MODEL_PATH);
    if (!modelFile.existsAsFile())
        SKIP("Test fixture not found: " LARGE_MODEL_PATH);

    bool first = proc.loadModel(modelFile);
    REQUIRE(first);
    REQUIRE(proc.isModelLoaded());
    ModelStatus statusAfterFirst = proc.getModelStatus();
    REQUIRE(statusAfterFirst.state == ModelStatus::State::Loaded);

    // Now attempt to load an unsupported model.
    juce::TemporaryFile tmpFile(".json");
    {
        juce::FileOutputStream out(tmpFile.getFile());
        out.writeText(
            R"({"config":{"buffer_length":1024,"hidden_size":256,"num_layers":4},"layers":[]})",
            false, false, nullptr);
    }

    bool second = proc.loadModel(tmpFile.getFile());
    REQUIRE(!second);

    // The first model must still be loaded and the status file unchanged.
    ModelStatus statusAfterFail = proc.getModelStatus();
    REQUIRE(statusAfterFail.state == ModelStatus::State::Loaded);
    REQUIRE(statusAfterFail.file  == statusAfterFirst.file);
    REQUIRE(proc.isModelLoaded());
    // Error is recorded.
    REQUIRE(proc.getLastModelError().isNotEmpty());
}

// ---------------------------------------------------------------------------
// Tests: misc robustness
// ---------------------------------------------------------------------------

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
