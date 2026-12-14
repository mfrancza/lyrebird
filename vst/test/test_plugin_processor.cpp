/**
 * test_plugin_processor.cpp
 *
 * JUCE-linked Catch2 tests for LyrebirdAudioProcessor state management
 * and audio-path behaviour.
 *
 * Covers:
 *  - Versioned XML state round-trip
 *  - Defaults for all parameters
 *  - getBypassParameter() returns the bypass parameter
 *  - Automatic model size detection from the model file config
 *  - Unsupported model configuration is rejected
 *  - Missing model file on restore enters Missing state
 *  - A failed load leaves the previously loaded model running
 *  - processBlock signal path: gain, mix, bypass, and meter taps
 */

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "PluginProcessor.h"

using Catch::Matchers::WithinAbs;

// Path to the Large test fixture (buffer=512, hidden=128, layers=3)
#define LARGE_MODEL_PATH FIXTURES_DIR "/test_model.json"

// ---------------------------------------------------------------------------
// Test helpers
// ---------------------------------------------------------------------------

namespace {

/**
 * A minimal IModel stub that is always "loaded" and passes each sample through
 * unchanged.  Used to exercise the processor signal path (gain, mix, bypass)
 * with predictable values, without needing a real model file.
 */
class TestPassthroughModel : public lyrebird::IModel {
public:
    void        reset()                              override {}
    float       processSample(float input)           override { return input; }
    bool        loadModel(const std::string&)        override { return false; }
    bool        loadModelFromJson(const nlohmann::json&) override { return true; }
    bool        isLoaded()   const                   override { return true; }
    void        warmup(int)                          override {}
    int         getBufferLength()  const             override { return 512; }
    int         getHiddenSize()    const             override { return 128; }
    int         getNumLayers()     const             override { return 3;   }
    int         getLatencySamples() const            override { return 0;   }
    std::string getLastError()     const             override { return {};   }
    void        clearError()                         override {}
};

/** Inject two independent passthrough stubs so the processor treats them as a
 *  loaded stereo pair.  The next processBlock call swaps them in. */
void injectPassthroughModels(LyrebirdAudioProcessor& proc) {
    proc.setModelsForTesting(
        std::make_unique<TestPassthroughModel>(),
        std::make_unique<TestPassthroughModel>());
}

/** Fill all samples in every channel of `buf` with `value`. */
void fillBuffer(juce::AudioBuffer<float>& buf, float value) {
    for (int ch = 0; ch < buf.getNumChannels(); ++ch)
        for (int i = 0; i < buf.getNumSamples(); ++i)
            buf.setSample(ch, i, value);
}

} // namespace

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

// ---------------------------------------------------------------------------
// Tests: processBlock signal path
//
// All tests use TestPassthroughModel (processSample returns its input) so the
// expected output can be computed analytically.
//
// Signal flow:
//   dry    = x
//   wet    = outputGain * model(inputGain * x)   <- with passthrough: inGain * x
//   y      = dry + bypassGain * mix * (wet - dry)
//
// Meter taps:
//   IN  = peak of (inputGain * x)
//   OUT = peak of y
// ---------------------------------------------------------------------------

TEST_CASE("processBlock – bypass equals dry signal", "[processor][processBlock]") {
    // With bypass = true, bypassGain target = 0 and bypassGain_ starts at 0
    // after the model-swap reset, so there is no fade.  Every output sample
    // must equal the corresponding input sample regardless of other parameters.
    LyrebirdAudioProcessor proc;
    *proc.bypassParam     = true;
    *proc.dryWetParam     = 1.0f;
    *proc.outputGainParam = 12.0f;  // non-zero; must not reach the output
    *proc.inputGainParam  = 0.0f;
    proc.prepareToPlay(44100.0, 512);
    injectPassthroughModels(proc);

    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buf(2, 512);
    fillBuffer(buf, 0.5f);

    proc.processBlock(buf, midi);  // model swap + process

    // y = x + 0 * mix * (...) = x
    for (int i = 0; i < buf.getNumSamples(); ++i) {
        REQUIRE_THAT(buf.getSample(0, i), WithinAbs(0.5f, 0.001f));
        REQUIRE_THAT(buf.getSample(1, i), WithinAbs(0.5f, 0.001f));
    }
}

TEST_CASE("processBlock – mix=0 equals dry signal regardless of output gain", "[processor][processBlock]") {
    // y = dry + bypassGain * 0 * (...) = dry  for any bypassGain and outputGain.
    LyrebirdAudioProcessor proc;
    *proc.bypassParam     = false;
    *proc.dryWetParam     = 0.0f;   // full dry
    *proc.outputGainParam = 24.0f;  // maximum gain; must not reach the output
    *proc.inputGainParam  = 0.0f;
    proc.prepareToPlay(44100.0, 512);
    injectPassthroughModels(proc);

    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buf(2, 512);
    fillBuffer(buf, 0.5f);

    proc.processBlock(buf, midi);  // model swap + process

    // mix = 0: output = dry = 0.5 for every sample, regardless of bypassGain ramp
    for (int i = 0; i < buf.getNumSamples(); ++i) {
        REQUIRE_THAT(buf.getSample(0, i), WithinAbs(0.5f, 0.001f));
        REQUIRE_THAT(buf.getSample(1, i), WithinAbs(0.5f, 0.001f));
    }
}

TEST_CASE("processBlock – outputGain applied to wet path only", "[processor][processBlock]") {
    // With a passthrough model and mix=1, bypass=off:
    //   y = outGain * inGain * x   (derived from the signal-flow formula above)
    //
    // The bypass ramp (bypassGain: 0 → 1) takes ~441 samples at 44.1 kHz.
    // We process one silent block first so the ramp is complete, then test
    // a block of known amplitude.
    const float inputSample   = 0.5f;
    const float outGainDB     = 6.0f;
    const float outGainLinear = juce::Decibels::decibelsToGain(outGainDB);

    LyrebirdAudioProcessor proc;
    *proc.bypassParam     = false;
    *proc.dryWetParam     = 1.0f;
    *proc.outputGainParam = outGainDB;
    *proc.inputGainParam  = 0.0f;  // 0 dB (1.0 linear)
    proc.prepareToPlay(44100.0, 512);
    injectPassthroughModels(proc);

    juce::MidiBuffer midi;

    // Block 1 (512 samples > 441-sample ramp): silence, lets bypass ramp settle.
    juce::AudioBuffer<float> silence(2, 512);
    silence.clear();
    proc.processBlock(silence, midi);  // model swap + bypass ramp

    // Block 2: steady-state processing with known amplitude.
    juce::AudioBuffer<float> buf(2, 512);
    fillBuffer(buf, inputSample);
    proc.processBlock(buf, midi);

    // y = outGain * 1.0 * 0.5 = outGain * 0.5
    // Verify on the last sample where bypassGain == 1 is guaranteed.
    const float expected = outGainLinear * inputSample;
    REQUIRE_THAT(buf.getSample(0, 511), WithinAbs(expected, 0.01f));
    REQUIRE_THAT(buf.getSample(1, 511), WithinAbs(expected, 0.01f));
}

TEST_CASE("processBlock – meter values for a known input", "[processor][processBlock]") {
    // After steady state:
    //   IN  peak = inputGain * |x|
    //   OUT peak = outputGain * inputGain * |x|  (passthrough model)
    const float inputSample   = 0.4f;
    const float inGainDB      = 6.0f;
    const float inGainLinear  = juce::Decibels::decibelsToGain(inGainDB);
    // outputGain = 0 dB so only inputGain scales the signal.
    const float expectedInPeak  = inGainLinear * inputSample;   // ≈ 0.80
    const float expectedOutPeak = inGainLinear * inputSample;   // ≈ 0.80 (outGain = 1.0)

    LyrebirdAudioProcessor proc;
    *proc.bypassParam     = false;
    *proc.dryWetParam     = 1.0f;
    *proc.inputGainParam  = inGainDB;
    *proc.outputGainParam = 0.0f;  // 0 dB
    proc.prepareToPlay(44100.0, 512);
    injectPassthroughModels(proc);

    juce::MidiBuffer midi;

    // Block 1: silence, settles bypass ramp and clears any startup meter values.
    juce::AudioBuffer<float> silence(2, 512);
    silence.clear();
    proc.processBlock(silence, midi);
    proc.readAndResetInMeterPeak();
    proc.readAndResetOutMeterPeak();

    // Block 2: known amplitude.
    juce::AudioBuffer<float> buf(2, 512);
    fillBuffer(buf, inputSample);
    proc.processBlock(buf, midi);

    REQUIRE_THAT(proc.readAndResetInMeterPeak(),  WithinAbs(expectedInPeak,  0.01f));
    REQUIRE_THAT(proc.readAndResetOutMeterPeak(), WithinAbs(expectedOutPeak, 0.01f));
}

TEST_CASE("processBlock – loud block peak held after quiet blocks", "[processor][processBlock]") {
    // The atomic meter accumulates max(current, blockPeak).  A quiet block
    // must never overwrite the loud peak stored from an earlier block.
    // Also verifies that after the editor reads (exchange to zero) subsequent
    // blocks report only the new, quiet level.
    //
    // bypass = true: bypassGain_ target = 0, starts at 0 (model-swap reset) →
    // no ramp, y = x, so OUT meter exactly tracks the input amplitude.
    LyrebirdAudioProcessor proc;
    *proc.bypassParam     = true;
    *proc.dryWetParam     = 1.0f;
    *proc.inputGainParam  = 0.0f;
    *proc.outputGainParam = 0.0f;
    proc.prepareToPlay(44100.0, 512);
    injectPassthroughModels(proc);

    juce::MidiBuffer midi;

    // Loud block: amplitude 1.0.
    juce::AudioBuffer<float> loud(2, 512);
    fillBuffer(loud, 1.0f);
    proc.processBlock(loud, midi);  // model swap + loud block → OUT peak = 1.0

    // Several quiet blocks without reading the meter.
    for (int repeat = 0; repeat < 5; ++repeat) {
        juce::AudioBuffer<float> quiet(2, 512);
        fillBuffer(quiet, 0.001f);
        proc.processBlock(quiet, midi);
    }

    // The meter must still report the loud peak, not the quiet level.
    REQUIRE_THAT(proc.readAndResetOutMeterPeak(), WithinAbs(1.0f, 0.001f));

    // After the exchange-to-zero, the next read reflects only the quiet level.
    juce::AudioBuffer<float> quiet2(2, 512);
    fillBuffer(quiet2, 0.001f);
    proc.processBlock(quiet2, midi);
    REQUIRE_THAT(proc.readAndResetOutMeterPeak(), WithinAbs(0.001f, 0.001f));
}
