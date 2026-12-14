#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/ModelInterface.h"
#include "dsp/ModelFactory.h"
#include <atomic>

/**
 * Status of the currently loaded model.
 *
 * The processor updates this whenever the model state changes and broadcasts
 * via modelStatusBroadcaster so the editor and other listeners can refresh.
 */
struct ModelStatus {
    enum class State {
        Empty,   ///< No model has ever been loaded or the last attempt was cleared.
        Loaded,  ///< A model is loaded and running on the audio thread.
        Missing  ///< The session's model path was restored but the file is absent.
    };

    State state = State::Empty;

    /** File path of the loaded or missing model. Empty when state == Empty. */
    juce::String file;

    /** Detected size of the loaded model. Meaningful only when state == Loaded. */
    lyrebird::ModelSize size = lyrebird::ModelSize::Large;

    /** Reason for the last failed load. Cleared on a successful load. */
    juce::String lastError;
};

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

    // Model loading – size is detected automatically from the model file.
    // Returns false and leaves the previously loaded model running if the load fails.
    bool loadModel(const juce::File& modelFile);

    // Model status query
    ModelStatus getModelStatus() const;
    bool isModelLoaded() const;
    juce::String getLoadedModelPath() const;
    juce::String getLastModelError() const;

    // Convenience accessors for the active model's configuration.
    // Return 0 when no model is loaded.
    int getModelBufferLength() const;
    int getModelHiddenSize() const;
    int getModelNumLayers() const;

    // Broadcaster that fires whenever ModelStatus changes.
    // Listeners (e.g. PluginEditor) should call addChangeListener on this.
    juce::ChangeBroadcaster modelStatusBroadcaster;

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

    // Staging models for thread-safe loading (written by message thread)
    std::unique_ptr<lyrebird::IModel> stagingModel_;
    std::unique_ptr<lyrebird::IModel> stagingModelRight_;

    // Lock protecting the staging slots.
    // Message thread: ScopedLock while writing.
    // Audio thread: tryEnter(), skip the swap if contended.
    juce::CriticalSection stagingLock_;

    // Atomic flag to signal audio thread that new model is ready
    std::atomic<bool> modelSwapPending_{false};

    // Model status (read/written on the message thread; read by audio thread only
    // through the size/latency fields which are stable after each swap)
    ModelStatus modelStatus_;

    // Protects modelStatus_ for reads from other threads
    mutable juce::CriticalSection statusLock_;

    double currentSampleRate_ = 44100.0;

    // Bypass smoothing to prevent clicks
    float bypassGain_ = 0.0f;  // 0 = bypassed (dry), 1 = active (wet)
    static constexpr float BYPASS_FADE_SAMPLES = 441.0f;  // ~10ms at 44.1kHz

    // Update status and broadcast the change. Call on the message thread.
    void setModelStatus(const ModelStatus& newStatus);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LyrebirdAudioProcessor)
};
