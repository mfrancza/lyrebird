#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/ModelInterface.h"
#include "dsp/ModelFactory.h"
#include <atomic>

/**
 * Lyrebird VST3 Audio Processor
 *
 * This processor runs trained neural FIR models in real-time.
 * It processes audio sample-by-sample through the neural network.
 */
class LyrebirdAudioProcessor : public juce::AudioProcessor {
public:
    LyrebirdAudioProcessor();
    ~LyrebirdAudioProcessor() override;

    // AudioProcessor interface
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // Returns the bypass parameter so the host's bypass button drives it
    juce::AudioProcessorParameter* getBypassParameter() const override;

    // Model loading
    bool loadModel(const juce::File& modelFile);
    bool isModelLoaded() const { return neuralModel_ && neuralModel_->isLoaded(); }
    juce::String getLoadedModelPath() const { return loadedModelPath_; }
    juce::String getLastModelError() const;
    bool hasModelSwapPending() const { return modelSwapPending_.load(); }

    // Meter reads for the editor: atomic exchange to zero (call from UI thread only).
    // Each returns the maximum |sample| seen since the last call.
    // IN  = peak of inputGain * x (signal entering the model)
    // OUT = peak of y             (final output handed to the host)
    float readAndResetInMeterPeak()  noexcept;
    float readAndResetOutMeterPeak() noexcept;

    // For tests: inject models directly without going through file loading.
    // Sets them as staging models; the next processBlock call swaps them in.
    void setModelsForTesting(std::unique_ptr<lyrebird::IModel> left,
                             std::unique_ptr<lyrebird::IModel> right);

    // Model size management (internal; size will be detected from file in issue #32)
    lyrebird::ModelSize getModelSize() const { return currentModelSize_; }
    void setModelSize(lyrebird::ModelSize size);
    int getModelBufferLength() const;
    int getModelHiddenSize() const;
    int getModelNumLayers() const;

    // Editor scale — written by the editor when resized, persisted in state.
    // Accessed only from the message thread.
    float editorScale_ = 1.0f;

    // Parameter access via APVTS
    juce::AudioProcessorValueTreeState apvts_;

    // Typed parameter pointers (owned by apvts_, provided here for convenience)
    juce::AudioParameterFloat* dryWetParam = nullptr;
    juce::AudioParameterBool*  bypassParam = nullptr;
    juce::AudioParameterFloat* inputGainParam = nullptr;
    juce::AudioParameterFloat* outputGainParam = nullptr;

    // Build the APVTS parameter layout
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    // Active models used by audio thread (using IModel interface)
    std::unique_ptr<lyrebird::IModel> neuralModel_;
    std::unique_ptr<lyrebird::IModel> neuralModelRight_;

    // Staging models for thread-safe loading (loaded by UI thread)
    std::unique_ptr<lyrebird::IModel> stagingModel_;
    std::unique_ptr<lyrebird::IModel> stagingModelRight_;

    // Current model size
    lyrebird::ModelSize currentModelSize_ = lyrebird::ModelSize::Large;

    // Atomic flag to signal audio thread that new model is ready
    std::atomic<bool> modelSwapPending_{false};

    // Last error from model loading (protected by atomic flag)
    std::atomic<bool> lastErrorPending_{false};
    juce::String lastModelError_;
    juce::CriticalSection errorLock_;

    juce::String loadedModelPath_;

    double currentSampleRate_ = 44100.0;

    // Bypass smoothing to prevent clicks
    float bypassGain_ = 0.0f;  // 0 = bypassed (dry), 1 = active (wet)
    static constexpr float BYPASS_FADE_SAMPLES = 441.0f;  // ~10ms at 44.1kHz

    // Input/output gain smoothing – 20 ms ramp to prevent clicks on parameter changes.
    // Values are in the linear domain; parameters are stored as dB.
    // Initial value 1.0 = 0 dB (parameter default).
    juce::LinearSmoothedValue<float> inputGainSmoothed_{1.0f};
    juce::LinearSmoothedValue<float> outputGainSmoothed_{1.0f};
    static constexpr float GAIN_RAMP_SECONDS = 0.02f;  // 20 ms

    // Meter peak levels written by the audio thread, read by the UI thread.
    // Each holds the maximum |sample| since the editor last called readAndReset*().
    // Updated with a lock-free CAS max; never allocated or locked on the audio thread.
    std::atomic<float> inMeterPeak_{0.0f};
    std::atomic<float> outMeterPeak_{0.0f};

    // Lock-free atomic max: store max(current, newVal) without allocation or locking.
    static void atomicStoreMax(std::atomic<float>& atom, float newVal) noexcept;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LyrebirdAudioProcessor)
};
