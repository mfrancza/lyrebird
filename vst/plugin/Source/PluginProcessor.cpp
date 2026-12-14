#include "PluginProcessor.h"
#include "ui/EditorConstants.h"

// createEditor() is defined in PluginEditor.cpp to decouple the editor from
// the processor compilation unit.  Forward-declare the editor here so that
// hasEditor() / createEditor() can compile without pulling in the full header.
class LyrebirdAudioProcessorEditor;

// ---------------------------------------------------------------------------
// Parameter layout
// ---------------------------------------------------------------------------

juce::AudioProcessorValueTreeState::ParameterLayout
LyrebirdAudioProcessor::createParameterLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    // Mix (dry/wet), 0–1 internally, displayed as 0–100 %
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"dryWet", 1},
        "Mix",
        juce::NormalisableRange<float>{0.0f, 1.0f, 0.01f},
        1.0f,
        juce::String{},
        juce::AudioProcessorParameter::genericParameter,
        [](float v, int) {
            return juce::String(juce::roundToInt(v * 100.0f)) + " %";
        },
        [](const juce::String& t) {
            return t.removeCharacters("%").trim().getFloatValue() / 100.0f;
        }));

    // Bypass toggle
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{"bypass", 1},
        "Bypass",
        false));

    // Input gain: −24 to +24 dB, 0.1 dB steps, default 0.0 dB
    // Declared here; audible effect added in the audio-path task (#33).
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"inputGain", 1},
        "Input Gain",
        juce::NormalisableRange<float>{-24.0f, 24.0f, 0.1f},
        0.0f,
        " dB"));

    // Output gain: −24 to +24 dB, 0.1 dB steps, default 0.0 dB
    // Declared here; audible effect added in the audio-path task (#33).
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"outputGain", 1},
        "Output Gain",
        juce::NormalisableRange<float>{-24.0f, 24.0f, 0.1f},
        0.0f,
        " dB"));

    return layout;
}

// ---------------------------------------------------------------------------
// Constructor / destructor
// ---------------------------------------------------------------------------

LyrebirdAudioProcessor::LyrebirdAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      // apvts_ must come first so parameters are registered before models load.
      // Member init order follows the declaration order in the header.
      apvts_(*this, nullptr, "Parameters", createParameterLayout()),
      neuralModel_(lyrebird::ModelFactory::create(lyrebird::ModelSize::Large)),
      neuralModelRight_(lyrebird::ModelFactory::create(lyrebird::ModelSize::Large)) {

    // Cache typed pointers into the APVTS-owned parameters for audio-thread use
    dryWetParam    = dynamic_cast<juce::AudioParameterFloat*>(apvts_.getParameter("dryWet"));
    bypassParam    = dynamic_cast<juce::AudioParameterBool*> (apvts_.getParameter("bypass"));
    inputGainParam = dynamic_cast<juce::AudioParameterFloat*>(apvts_.getParameter("inputGain"));
    outputGainParam = dynamic_cast<juce::AudioParameterFloat*>(apvts_.getParameter("outputGain"));

    jassert(dryWetParam != nullptr);
    jassert(bypassParam != nullptr);
    jassert(inputGainParam != nullptr);
    jassert(outputGainParam != nullptr);
}

LyrebirdAudioProcessor::~LyrebirdAudioProcessor() = default;

// ---------------------------------------------------------------------------
// AudioProcessor identity / MIDI stubs
// ---------------------------------------------------------------------------

const juce::String LyrebirdAudioProcessor::getName() const {
    return JucePlugin_Name;
}

bool LyrebirdAudioProcessor::acceptsMidi() const { return false; }
bool LyrebirdAudioProcessor::producesMidi() const { return false; }
bool LyrebirdAudioProcessor::isMidiEffect() const { return false; }

double LyrebirdAudioProcessor::getTailLengthSeconds() const { return 0.0; }

int LyrebirdAudioProcessor::getNumPrograms() { return 1; }
int LyrebirdAudioProcessor::getCurrentProgram() { return 0; }
void LyrebirdAudioProcessor::setCurrentProgram(int) {}
const juce::String LyrebirdAudioProcessor::getProgramName(int) { return {}; }
void LyrebirdAudioProcessor::changeProgramName(int, const juce::String&) {}

// ---------------------------------------------------------------------------
// Bypass parameter (host bypass integration)
// ---------------------------------------------------------------------------

juce::AudioProcessorParameter* LyrebirdAudioProcessor::getBypassParameter() const {
    return bypassParam;
}

// ---------------------------------------------------------------------------
// Prepare / release
// ---------------------------------------------------------------------------

void LyrebirdAudioProcessor::prepareToPlay(double sampleRate, int /*samplesPerBlock*/) {
    currentSampleRate_ = sampleRate;

    if (neuralModel_)      neuralModel_->reset();
    if (neuralModelRight_) neuralModelRight_->reset();

    if (neuralModel_)      neuralModel_->warmup(100);
    if (neuralModelRight_) neuralModelRight_->warmup(100);

    setLatencySamples(neuralModel_ ? neuralModel_->getLatencySamples() : 0);

    // Initialise gain smoothers at the new sample rate and snap them to the
    // current parameter values so there is no ramp at the start of playback.
    inputGainSmoothed_.reset(sampleRate, GAIN_RAMP_SECONDS);
    inputGainSmoothed_.setCurrentAndTargetValue(
        juce::Decibels::decibelsToGain(inputGainParam->get()));

    outputGainSmoothed_.reset(sampleRate, GAIN_RAMP_SECONDS);
    outputGainSmoothed_.setCurrentAndTargetValue(
        juce::Decibels::decibelsToGain(outputGainParam->get()));
}

void LyrebirdAudioProcessor::releaseResources() {}

bool LyrebirdAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;

    return true;
}

// ---------------------------------------------------------------------------
// Audio processing
// ---------------------------------------------------------------------------

void LyrebirdAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                          juce::MidiBuffer& /*midiMessages*/) {
    juce::ScopedNoDenormals noDenormals;

    auto totalNumInputChannels  = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();

    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear(i, 0, buffer.getNumSamples());

    if (modelSwapPending_.load(std::memory_order_acquire)) {
        std::swap(neuralModel_,      stagingModel_);
        std::swap(neuralModelRight_, stagingModelRight_);
        modelSwapPending_.store(false, std::memory_order_release);
        bypassGain_ = 0.0f;
    }

    if (!neuralModel_      || !neuralModel_->isLoaded() ||
        !neuralModelRight_ || !neuralModelRight_->isLoaded())
        return;

    // bypassParam: false = active (wet), true = bypassed (dry)
    float targetBypassGain = bypassParam->get() ? 0.0f : 1.0f;
    float fadeRate = 1.0f / (BYPASS_FADE_SAMPLES
                              * static_cast<float>(currentSampleRate_ / 44100.0));
    float dryWet = dryWetParam->get();

    // Advance gain targets once per block (parameter reads outside the sample loop).
    // LinearSmoothedValue produces a per-sample linear ramp over GAIN_RAMP_SECONDS.
    inputGainSmoothed_.setTargetValue(
        juce::Decibels::decibelsToGain(inputGainParam->get()));
    outputGainSmoothed_.setTargetValue(
        juce::Decibels::decibelsToGain(outputGainParam->get()));

    // Block-wide peak accumulators for the meter taps.
    float inBlockPeak  = 0.0f;
    float outBlockPeak = 0.0f;

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample) {
        bypassGain_ = (bypassGain_ < targetBypassGain)
                        ? std::min(bypassGain_ + fadeRate, targetBypassGain)
                        : std::max(bypassGain_ - fadeRate, targetBypassGain);

        // Advance the gain smoothers one step (same values used for all channels).
        float inGain  = inputGainSmoothed_.getNextValue();
        float outGain = outputGainSmoothed_.getNextValue();

        // Per-sample peak across channels.
        float inSamplePeak  = 0.0f;
        float outSamplePeak = 0.0f;

        // Signal flow:
        //   dry = x
        //   wet = outputGain * model(inputGain * x)
        //   y   = dry + bypassGain * mix * (wet - dry)
        if (totalNumInputChannels >= 1) {
            float* ch     = buffer.getWritePointer(0);
            float  dry    = ch[sample];
            float  modelIn = inGain * dry;
            float  wet    = outGain * neuralModel_->processSample(modelIn);
            float  y      = dry + bypassGain_ * dryWet * (wet - dry);
            ch[sample]    = y;

            inSamplePeak  = std::max(inSamplePeak,  std::abs(modelIn));
            outSamplePeak = std::max(outSamplePeak, std::abs(y));
        }

        if (totalNumInputChannels >= 2) {
            float* ch     = buffer.getWritePointer(1);
            float  dry    = ch[sample];
            float  modelIn = inGain * dry;
            float  wet    = outGain * neuralModelRight_->processSample(modelIn);
            float  y      = dry + bypassGain_ * dryWet * (wet - dry);
            ch[sample]    = y;

            inSamplePeak  = std::max(inSamplePeak,  std::abs(modelIn));
            outSamplePeak = std::max(outSamplePeak, std::abs(y));
        }

        inBlockPeak  = std::max(inBlockPeak,  inSamplePeak);
        outBlockPeak = std::max(outBlockPeak, outSamplePeak);
    }

    // Publish meter peaks: store max(current atomic, blockPeak) so that a
    // quiet block never erases the peak from an earlier loud block.
    atomicStoreMax(inMeterPeak_,  inBlockPeak);
    atomicStoreMax(outMeterPeak_, outBlockPeak);
}

// ---------------------------------------------------------------------------
// Meter accessors and helpers
// ---------------------------------------------------------------------------

/**
 * Lock-free atomic max: load the current value and CAS-loop until the atom
 * holds max(current, newVal).  Called only from the audio thread; no allocation
 * or locking.  std::atomic<float> is lock-free on all supported platforms.
 */
void LyrebirdAudioProcessor::atomicStoreMax(std::atomic<float>& atom,
                                             float newVal) noexcept {
    float current = atom.load(std::memory_order_relaxed);
    while (current < newVal) {
        // compare_exchange_weak updates `current` on failure, so the loop
        // re-checks the condition against the freshly-read value.
        if (atom.compare_exchange_weak(current, newVal,
                                       std::memory_order_relaxed,
                                       std::memory_order_relaxed))
            break;
    }
}

/**
 * Returns the maximum |inputGain * x| seen since the last call and resets
 * the accumulator to zero.  Call from the UI thread only (e.g. a 30 Hz timer).
 */
float LyrebirdAudioProcessor::readAndResetInMeterPeak() noexcept {
    return inMeterPeak_.exchange(0.0f, std::memory_order_relaxed);
}

/**
 * Returns the maximum |y| (final output) seen since the last call and resets
 * the accumulator to zero.  Call from the UI thread only.
 */
float LyrebirdAudioProcessor::readAndResetOutMeterPeak() noexcept {
    return outMeterPeak_.exchange(0.0f, std::memory_order_relaxed);
}

/**
 * Inject models directly without going through file loading.
 * Intended for unit tests only.  Sets them as staging models; the next
 * processBlock call will swap them in.
 */
void LyrebirdAudioProcessor::setModelsForTesting(
        std::unique_ptr<lyrebird::IModel> left,
        std::unique_ptr<lyrebird::IModel> right) {
    if (left)  left->reset();
    if (right) right->reset();
    stagingModel_      = std::move(left);
    stagingModelRight_ = std::move(right);
    modelSwapPending_.store(true, std::memory_order_release);
}

// ---------------------------------------------------------------------------
// Model loading
// ---------------------------------------------------------------------------

bool LyrebirdAudioProcessor::loadModel(const juce::File& modelFile) {
    std::string path = modelFile.getFullPathName().toStdString();

    auto newModel      = lyrebird::ModelFactory::create(currentModelSize_);
    auto newModelRight = lyrebird::ModelFactory::create(currentModelSize_);

    bool success = newModel->loadModel(path);
    if (success)
        success = newModelRight->loadModel(path);

    if (success) {
        newModel->reset();
        newModelRight->reset();

        stagingModel_      = std::move(newModel);
        stagingModelRight_ = std::move(newModelRight);

        loadedModelPath_ = modelFile.getFullPathName();
        modelSwapPending_.store(true, std::memory_order_release);

        const juce::ScopedLock sl(errorLock_);
        lastModelError_.clear();
        lastErrorPending_.store(false, std::memory_order_release);
    } else {
        const juce::ScopedLock sl(errorLock_);
        lastModelError_ = juce::String(newModel->getLastError());
        lastErrorPending_.store(true, std::memory_order_release);
    }

    return success;
}

juce::String LyrebirdAudioProcessor::getLastModelError() const {
    const juce::ScopedLock sl(errorLock_);
    return lastModelError_;
}

void LyrebirdAudioProcessor::setModelSize(lyrebird::ModelSize size) {
    if (size == currentModelSize_)
        return;

    auto newModel      = lyrebird::ModelFactory::create(size);
    auto newModelRight = lyrebird::ModelFactory::create(size);

    stagingModel_      = std::move(newModel);
    stagingModelRight_ = std::move(newModelRight);

    currentModelSize_ = size;
    modelSwapPending_.store(true, std::memory_order_release);
    loadedModelPath_.clear();

    const juce::ScopedLock sl(errorLock_);
    lastModelError_.clear();
    lastErrorPending_.store(false, std::memory_order_release);
}

int LyrebirdAudioProcessor::getModelBufferLength() const {
    return lyrebird::getBufferLengthForSize(currentModelSize_);
}

int LyrebirdAudioProcessor::getModelHiddenSize() const {
    return lyrebird::getHiddenSizeForSize(currentModelSize_);
}

int LyrebirdAudioProcessor::getModelNumLayers() const {
    return lyrebird::getNumLayersForSize(currentModelSize_);
}

// ---------------------------------------------------------------------------
// Editor
// ---------------------------------------------------------------------------

bool LyrebirdAudioProcessor::hasEditor() const { return true; }

// createEditor() is defined in PluginEditor.cpp

// ---------------------------------------------------------------------------
// State persistence
// ---------------------------------------------------------------------------

/**
 * Serialise state as versioned XML containing:
 *   - version attribute (int)
 *   - modelPath attribute (string)
 *   - editorScale attribute (float, default 1.0 until the editor rebuild)
 *   - <Parameters> child with the APVTS ValueTree
 *
 * The version attribute is reserved for future format changes; there is no
 * legacy binary format to fall back to.
 */
void LyrebirdAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    juce::XmlElement root("LyrebirdState");
    root.setAttribute("version", 1);
    root.setAttribute("modelPath", loadedModelPath_);
    root.setAttribute("editorScale", static_cast<double>(editorScale_));

    if (auto paramsXml = apvts_.copyState().createXml())
        root.addChildElement(paramsXml.release());

    juce::AudioProcessor::copyXmlToBinary(root, destData);
}

/**
 * Restore state from the versioned XML format written by getStateInformation().
 * Unrecognised data (wrong tag name, corrupt binary) is silently ignored and
 * parameters keep their constructor defaults.
 */
void LyrebirdAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    if (auto xmlState = juce::AudioProcessor::getXmlFromBinary(data, sizeInBytes)) {
        if (xmlState->hasTagName("LyrebirdState")) {
            // Restore APVTS parameters
            if (auto* paramsEl = xmlState->getChildByName(apvts_.state.getType())) {
                apvts_.replaceState(juce::ValueTree::fromXml(*paramsEl));
            }

            // Restore model path.  loadModel() sets loadedModelPath_ on success;
            // if the file is missing we leave loadedModelPath_ empty so that
            // getLoadedModelPath() and isModelLoaded() stay consistent.
            juce::String modelPath = xmlState->getStringAttribute("modelPath");
            if (modelPath.isNotEmpty()) {
                juce::File f(modelPath);
                if (f.existsAsFile())
                    loadModel(f);
            }

            // Restore editor scale (clamped to valid range, using shared limits).
            const double savedScale = xmlState->getDoubleAttribute("editorScale", 1.0);
            editorScale_ = static_cast<float>(juce::jlimit(
                static_cast<double>(lyrebird::kEditorScaleMin),
                static_cast<double>(lyrebird::kEditorScaleMax),
                savedScale));
        }
    }
}

// ---------------------------------------------------------------------------
// Plugin entry point
// ---------------------------------------------------------------------------

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new LyrebirdAudioProcessor();
}
