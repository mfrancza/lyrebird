#include "PluginEditor.h"

// ---------------------------------------------------------------------------
// createEditor() — lives here to decouple editor from processor translation unit.
// ---------------------------------------------------------------------------

juce::AudioProcessorEditor* LyrebirdAudioProcessor::createEditor() {
    return new LyrebirdAudioProcessorEditor(*this);
}

// ---------------------------------------------------------------------------
// Layout constants (base size 520 × 360)
// ---------------------------------------------------------------------------

namespace {
    // Base canvas dimensions — keep in sync with LyrebirdAudioProcessorEditor::kBaseWidth/kBaseHeight.
    constexpr int kBaseW = 520;
    constexpr int kBaseH = 360;

    constexpr int kHeaderH    = 44;
    constexpr int kModelBarH  = 36;
    constexpr int kStatusH    = 24;
    constexpr int kSepH       = 1;
    constexpr int kModelBarY  = kHeaderH;
    constexpr int kStatusY    = kModelBarY + kModelBarH;
    constexpr int kPanelY     = kStatusY + kStatusH + kSepH;
    constexpr int kFooterH    = 40;
    constexpr int kPanelH     = kBaseH - kPanelY - kFooterH;
    constexpr int kPadH       = 16;    // horizontal edge padding
    constexpr int kBtnW       = 128;   // power button width
    constexpr int kBtnH       = 28;    // power button height
    constexpr int kBrowseW    = 72;
    constexpr int kBrowseH    = 24;
    constexpr int kPanelPadH  = 24;   // left/right inside controls panel
    constexpr int kPanelPadV  = 16;   // top inside controls panel
    constexpr int kMeterW     = 44;   // 22 bar + 22 scale
    constexpr int kInputW     = 84;
    constexpr int kMixW       = 100;
    constexpr int kOutputW    = 84;
    constexpr int kCtrlW      = kBaseW - 2 * kPanelPadH;   // 472
    constexpr int kGap        = (kCtrlW - kMeterW * 2 - kInputW - kMixW - kOutputW) / 4;  // 29
    constexpr int kLabelH     = 14;
    constexpr int kCtrlY      = kPanelY + kPanelPadV;
    constexpr int kCtrlBodyY  = kCtrlY + kLabelH;
    constexpr int kCtrlBodyH  = kPanelH - kPanelPadV - kLabelH - 8;
    constexpr int kInMeterX   = kPanelPadH;
    constexpr int kInputKnobX = kInMeterX   + kMeterW   + kGap;
    constexpr int kMixKnobX   = kInputKnobX + kInputW   + kGap;
    constexpr int kOutputKnobX= kMixKnobX   + kMixW     + kGap;
    constexpr int kOutMeterX  = kOutputKnobX + kOutputW + kGap;
    constexpr int kFooterY    = kBaseH - kFooterH;
} // anonymous namespace

// ---------------------------------------------------------------------------
// Constructor
// ---------------------------------------------------------------------------

LyrebirdAudioProcessorEditor::LyrebirdAudioProcessorEditor(LyrebirdAudioProcessor& p)
    : AudioProcessorEditor(&p)
    , audioProcessor(p)
    , tooltipWindow_(this, 500)
    , cornerResizer_(this, &constrainer_)
{
    // ---- Look and feel -------------------------------------------------------
    setLookAndFeel(&lookAndFeel_);

    // ---- Resizing -----------------------------------------------------------
    constrainer_.setFixedAspectRatio(static_cast<double>(kBaseWidth) / kBaseHeight);
    constrainer_.setMinimumSize(static_cast<int>(kMinScale * kBaseWidth),
                                static_cast<int>(kMinScale * kBaseHeight));
    constrainer_.setMaximumSize(static_cast<int>(kMaxScale * kBaseWidth),
                                static_cast<int>(kMaxScale * kBaseHeight));

    // ---- Content component --------------------------------------------------
    // All UI children live here; a scale transform is applied so the base layout
    // appears at the correct size without reflowing.
    contentComponent_.setBounds(0, 0, kBaseWidth, kBaseHeight);
    addAndMakeVisible(contentComponent_);

    // ---- Wordmark -----------------------------------------------------------
    wordmarkLabel_.setText("LYREBIRD", juce::dontSendNotification);
    wordmarkLabel_.setFont(lyrebird::Theme::wordmarkFont());
    wordmarkLabel_.setColour(juce::Label::textColourId,       lyrebird::Theme::text());
    wordmarkLabel_.setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    wordmarkLabel_.setJustificationType(juce::Justification::centredLeft);
    contentComponent_.addAndMakeVisible(wordmarkLabel_);

    // ---- Power button -------------------------------------------------------
    powerButton_.setTooltip("Toggle bypass");
    contentComponent_.addAndMakeVisible(powerButton_);

    // ---- Model bar: name label ----------------------------------------------
    modelNameLabel_.setFont(lyrebird::Theme::modelNameFont());
    modelNameLabel_.setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    modelNameLabel_.setJustificationType(juce::Justification::centredLeft);
    contentComponent_.addAndMakeVisible(modelNameLabel_);

    // ---- Model bar: browse button -------------------------------------------
    browseButton_.setTooltip("Browse for a model file (.json)");
    browseButton_.onClick = [this] {
        fileChooser_ = std::make_unique<juce::FileChooser>(
            "Select Lyrebird Model", juce::File{}, "*.json");
        auto flags = juce::FileBrowserComponent::openMode
                   | juce::FileBrowserComponent::canSelectFiles;
        auto* self = this;  // explicit name so MSVC resolves 'this' unambiguously in the inner lambda
        fileChooser_->launchAsync(flags,
            [self, safeThis = juce::Component::SafePointer<LyrebirdAudioProcessorEditor>(self)]
            (const juce::FileChooser& fc)
        {
            if (safeThis == nullptr) return;
            const auto file = fc.getResult();
            if (file.existsAsFile()) {
                if (self->audioProcessor.loadModel(file)) {
                    self->updateModelBar();
                } else {
                    // Keep the status label visible with the error until the next
                    // successful load.  Full error state (issue #37) is deferred.
                    self->statusLabel_.setText(
                        "Failed to load model: " + self->audioProcessor.getLastModelError(),
                        juce::dontSendNotification);
                    self->statusLabel_.setColour(juce::Label::textColourId,
                                                lyrebird::Theme::error());
                }
            }
        });
    };
    contentComponent_.addAndMakeVisible(browseButton_);

    // ---- Status line --------------------------------------------------------
    statusLabel_.setFont(lyrebird::Theme::statusFont());
    statusLabel_.setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    statusLabel_.setJustificationType(juce::Justification::centredLeft);
    contentComponent_.addAndMakeVisible(statusLabel_);

    // ---- IN meter label -----------------------------------------------------
    inMeterLabel_.setText("IN", juce::dontSendNotification);
    inMeterLabel_.setFont(lyrebird::Theme::labelFont());
    inMeterLabel_.setColour(juce::Label::textColourId,       lyrebird::Theme::textSecondary());
    inMeterLabel_.setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    inMeterLabel_.setJustificationType(juce::Justification::centred);
    contentComponent_.addAndMakeVisible(inMeterLabel_);

    // ---- IN meter -----------------------------------------------------------
    inMeter_.setTooltip("Input level: peak of inputGain \xc3\x97 signal entering the model");
    contentComponent_.addAndMakeVisible(inMeter_);

    // ---- Input knob ---------------------------------------------------------
    inputKnob_.getSlider().setRange(-24.0, 24.0, 0.1);
    inputKnob_.getSlider().setTextValueSuffix(" dB");
    inputKnob_.setDefaultValue(0.0);
    inputKnob_.getSlider().setTooltip("Input Gain (\xe2\x88\x92" "24 to +24 dB)");
    contentComponent_.addAndMakeVisible(inputKnob_);

    // ---- Mix knob -----------------------------------------------------------
    mixKnob_.getSlider().setRange(0.0, 1.0, 0.01);
    mixKnob_.getSlider().textFromValueFunction = [](double v) {
        return juce::String(juce::roundToInt(v * 100.0)) + " %";
    };
    mixKnob_.getSlider().valueFromTextFunction = [](const juce::String& t) {
        return t.removeCharacters("%").trim().getDoubleValue() / 100.0;
    };
    mixKnob_.setDefaultValue(1.0);
    mixKnob_.getSlider().setTooltip("Mix (dry/wet blend, 0\xe2\x80\x93" "100%)");
    contentComponent_.addAndMakeVisible(mixKnob_);

    // ---- Output knob --------------------------------------------------------
    outputKnob_.getSlider().setRange(-24.0, 24.0, 0.1);
    outputKnob_.getSlider().setTextValueSuffix(" dB");
    outputKnob_.setDefaultValue(0.0);
    outputKnob_.getSlider().setTooltip("Output Gain (\xe2\x88\x92" "24 to +24 dB, applied to wet signal)");
    contentComponent_.addAndMakeVisible(outputKnob_);

    // ---- OUT meter ----------------------------------------------------------
    outMeter_.setTooltip("Output level: peak of final signal returned to host");
    contentComponent_.addAndMakeVisible(outMeter_);

    // ---- OUT meter label ----------------------------------------------------
    outMeterLabel_.setText("OUT", juce::dontSendNotification);
    outMeterLabel_.setFont(lyrebird::Theme::labelFont());
    outMeterLabel_.setColour(juce::Label::textColourId,       lyrebird::Theme::textSecondary());
    outMeterLabel_.setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    outMeterLabel_.setJustificationType(juce::Justification::centred);
    contentComponent_.addAndMakeVisible(outMeterLabel_);

    // ---- Footer: version label ----------------------------------------------
    versionLabel_.setText("v" + juce::String(JucePlugin_VersionString),
                          juce::dontSendNotification);
    versionLabel_.setFont(lyrebird::Theme::labelFont());
    versionLabel_.setColour(juce::Label::textColourId,       lyrebird::Theme::textSecondary());
    versionLabel_.setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    versionLabel_.setJustificationType(juce::Justification::centredLeft);
    contentComponent_.addAndMakeVisible(versionLabel_);

    // ---- Corner resizer (child of editor, sits on top of everything) --------
    // setResizable(true, false): tell JUCE's VST3 wrapper that the host may
    // resize us (canResize() = true); false = we provide our own corner grip.
    setResizable(true, false);
    addAndMakeVisible(cornerResizer_);

    // ---- APVTS attachments --------------------------------------------------
    // Create after ranges are configured so the attachment syncs the initial value.
    inputGainAttachment_ = std::make_unique<
        juce::AudioProcessorValueTreeState::SliderAttachment>(
            audioProcessor.apvts_, "inputGain", inputKnob_.getSlider());
    mixAttachment_ = std::make_unique<
        juce::AudioProcessorValueTreeState::SliderAttachment>(
            audioProcessor.apvts_, "dryWet", mixKnob_.getSlider());
    outputGainAttachment_ = std::make_unique<
        juce::AudioProcessorValueTreeState::SliderAttachment>(
            audioProcessor.apvts_, "outputGain", outputKnob_.getSlider());
    bypassAttachment_ = std::make_unique<
        juce::AudioProcessorValueTreeState::ButtonAttachment>(
            audioProcessor.apvts_, "bypass", powerButton_);

    // ---- Position children (at base size 520×360) ---------------------------
    layoutContentChildren();

    // ---- Initial state ------------------------------------------------------
    updateModelBar();
    updateKnobActiveState();

    // ---- Restore scale and set initial editor size --------------------------
    scale_ = juce::jlimit(kMinScale, kMaxScale, audioProcessor.editorScale_);
    const int w = juce::roundToInt(scale_ * kBaseWidth);
    const int h = juce::roundToInt(scale_ * kBaseHeight);
    setSize(w, h);  // triggers resized() which applies the transform

    // ---- 30 Hz meter/state timer --------------------------------------------
    startTimerHz(30);
}

// ---------------------------------------------------------------------------
// Destructor
// ---------------------------------------------------------------------------

LyrebirdAudioProcessorEditor::~LyrebirdAudioProcessorEditor()
{
    stopTimer();

    // Detach APVTS attachments before components are destroyed.
    bypassAttachment_.reset();
    outputGainAttachment_.reset();
    mixAttachment_.reset();
    inputGainAttachment_.reset();

    // Clear look-and-feel reference before the LAF object is destroyed.
    setLookAndFeel(nullptr);
}

// ---------------------------------------------------------------------------
// layoutContentChildren() — position all children at base 520×360 coords
// ---------------------------------------------------------------------------

void LyrebirdAudioProcessorEditor::layoutContentChildren()
{
    // ---- Header ----
    wordmarkLabel_.setBounds(kPadH, 0,
                             kBaseWidth - kPadH * 2 - kBtnW - kPadH, kHeaderH);
    powerButton_.setBounds  (kBaseWidth - kPadH - kBtnW,
                             (kHeaderH - kBtnH) / 2,
                             kBtnW, kBtnH);

    // ---- Model bar ----
    modelNameLabel_.setBounds(kPadH, kModelBarY,
                              kBaseWidth - kPadH * 2 - kBrowseW - 8, kModelBarH);
    browseButton_.setBounds  (kBaseWidth - kPadH - kBrowseW,
                              kModelBarY + (kModelBarH - kBrowseH) / 2,
                              kBrowseW, kBrowseH);

    // ---- Status line ----
    statusLabel_.setBounds(kPadH, kStatusY, kBaseWidth - kPadH * 2, kStatusH);

    // ---- Controls panel: labels above each meter ----
    inMeterLabel_.setBounds (kInMeterX,  kCtrlY, kMeterW, kLabelH);
    outMeterLabel_.setBounds(kOutMeterX, kCtrlY, kMeterW, kLabelH);

    // ---- Controls panel: main controls ----
    inMeter_.setBounds   (kInMeterX,    kCtrlBodyY, kMeterW,  kCtrlBodyH);
    inputKnob_.setBounds (kInputKnobX,  kCtrlBodyY, kInputW,  kCtrlBodyH);
    mixKnob_.setBounds   (kMixKnobX,    kCtrlBodyY, kMixW,    kCtrlBodyH);
    outputKnob_.setBounds(kOutputKnobX, kCtrlBodyY, kOutputW, kCtrlBodyH);
    outMeter_.setBounds  (kOutMeterX,   kCtrlBodyY, kMeterW,  kCtrlBodyH);

    // ---- Footer ----
    versionLabel_.setBounds(kPadH, kFooterY, 200, kFooterH);
}

// ---------------------------------------------------------------------------
// resized() — called whenever the editor window size changes
// ---------------------------------------------------------------------------

void LyrebirdAudioProcessorEditor::resized()
{
    // Recompute scale from the editor's actual width.
    if (getWidth() > 0)
        scale_ = juce::jlimit(kMinScale, kMaxScale,
                              static_cast<float>(getWidth()) / kBaseWidth);

    // Persist so it appears in the next getStateInformation() call.
    audioProcessor.editorScale_ = scale_;

    // Scale the content component in place.
    contentComponent_.setTransform(juce::AffineTransform::scale(scale_));

    // Keep the corner resizer at the actual bottom-right of the editor.
    const int gripSize = 16;
    cornerResizer_.setBounds(getWidth()  - gripSize,
                             getHeight() - gripSize,
                             gripSize, gripSize);
}

// ---------------------------------------------------------------------------
// paint() — background and controls panel fill (drawn at editor-local coords)
// ---------------------------------------------------------------------------

void LyrebirdAudioProcessorEditor::paint(juce::Graphics& g)
{
    // Fill entire editor with the background colour.
    g.fillAll(lyrebird::Theme::background());

    // Controls panel backdrop drawn in editor-local coords (after scale).
    // Panel base coords: y=kPanelY, h=kPanelH
    const float py = static_cast<float>(kPanelY)  * scale_;
    const float ph = static_cast<float>(kPanelH)  * scale_;

    g.setColour(lyrebird::Theme::panel());
    g.fillRect(0.0f, py, static_cast<float>(getWidth()), ph);

    // Thin separator between model/status area and panel.
    g.setColour(lyrebird::Theme::border());
    g.fillRect(0.0f, py - 1.0f * scale_, static_cast<float>(getWidth()), 1.0f * scale_);

    // Thin separator between header and model bar.
    const float hy = static_cast<float>(kHeaderH) * scale_;
    g.setColour(lyrebird::Theme::border());
    g.fillRect(0.0f, hy, static_cast<float>(getWidth()), 1.0f * scale_);
}

// ---------------------------------------------------------------------------
// updateModelBar() — refresh name label and status text
// ---------------------------------------------------------------------------

void LyrebirdAudioProcessorEditor::updateModelBar()
{
    if (audioProcessor.isModelLoaded()) {
        const juce::File f(audioProcessor.getLoadedModelPath());
        modelNameLabel_.setText(f.getFileNameWithoutExtension(),
                                juce::dontSendNotification);
        modelNameLabel_.setColour(juce::Label::textColourId, lyrebird::Theme::text());

        const juce::String info = juce::String::formatted(
            "Buffer: %d  |  Hidden: %d  |  Layers: %d",
            audioProcessor.getModelBufferLength(),
            audioProcessor.getModelHiddenSize(),
            audioProcessor.getModelNumLayers());
        statusLabel_.setText(info, juce::dontSendNotification);
        statusLabel_.setColour(juce::Label::textColourId, lyrebird::Theme::textSecondary());
    } else {
        modelNameLabel_.setText("No model loaded", juce::dontSendNotification);
        modelNameLabel_.setColour(juce::Label::textColourId, lyrebird::Theme::textSecondary());
        // Drag-and-drop will be added in issue #37; show browse-only hint for now.
        statusLabel_.setText("No model loaded \xe2\x80\x94 click Browse to select a .json file.",
                             juce::dontSendNotification);
        statusLabel_.setColour(juce::Label::textColourId, lyrebird::Theme::textSecondary());
    }
}

// ---------------------------------------------------------------------------
// updateKnobActiveState() — dim arcs when effect is not being heard
// ---------------------------------------------------------------------------

void LyrebirdAudioProcessorEditor::updateKnobActiveState()
{
    const bool bypassed    = audioProcessor.bypassParam->get();
    const bool modelLoaded = audioProcessor.isModelLoaded();
    const bool active      = !bypassed && modelLoaded;

    inputKnob_.setActive(active);
    mixKnob_.setActive(active);
    outputKnob_.setActive(active);
}

// ---------------------------------------------------------------------------
// timerCallback() — 30 Hz: feed meter taps and refresh UI state
// ---------------------------------------------------------------------------

void LyrebirdAudioProcessorEditor::timerCallback()
{
    // Feed processor peak taps into meters.
    inMeter_.setLevel(audioProcessor.readAndResetInMeterPeak());
    outMeter_.setLevel(audioProcessor.readAndResetOutMeterPeak());

    // Refresh knob active state.
    updateKnobActiveState();

    // Detect when the loaded model changes (e.g., after setStateInformation
    // while the editor is open) and refresh the model bar.
    const juce::String currentPath = audioProcessor.getLoadedModelPath();
    if (currentPath != lastKnownModelPath_) {
        lastKnownModelPath_ = currentPath;
        updateModelBar();
    }
}
