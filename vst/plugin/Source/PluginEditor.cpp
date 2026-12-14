#include "PluginEditor.h"

// ---------------------------------------------------------------------------
// createEditor() lives here so that PluginProcessor.cpp does not need to
// include the editor header (keeping the two compilation units decoupled).
// ---------------------------------------------------------------------------

juce::AudioProcessorEditor* LyrebirdAudioProcessor::createEditor() {
    return new LyrebirdAudioProcessorEditor(*this);
}

// ---------------------------------------------------------------------------
// Editor implementation
// ---------------------------------------------------------------------------

LyrebirdAudioProcessorEditor::LyrebirdAudioProcessorEditor(LyrebirdAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p) {

    // Title
    titleLabel.setText("Lyrebird", juce::dontSendNotification);
    titleLabel.setFont(juce::Font(24.0f, juce::Font::bold));
    titleLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(titleLabel);

    // Load Model Button
    loadModelButton.setButtonText("Load Model...");
    loadModelButton.addListener(this);
    addAndMakeVisible(loadModelButton);

    // Bypass Button – reads from the APVTS-backed parameter
    bypassButton.setButtonText("Bypass");
    bypassButton.addListener(this);
    bypassButton.setToggleState(audioProcessor.bypassParam->get(),
                                juce::dontSendNotification);
    addAndMakeVisible(bypassButton);

    // Dry/Wet Slider – reads from the APVTS-backed parameter
    dryWetSlider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    dryWetSlider.setRange(0.0, 1.0, 0.01);
    dryWetSlider.setValue(audioProcessor.dryWetParam->get(),
                          juce::dontSendNotification);
    dryWetSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 20);
    dryWetSlider.addListener(this);
    addAndMakeVisible(dryWetSlider);

    // Dry/Wet Label
    dryWetLabel.setText("Mix", juce::dontSendNotification);
    dryWetLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(dryWetLabel);

    // Model Info Label
    modelInfoLabel.setJustificationType(juce::Justification::centred);
    modelInfoLabel.setFont(juce::Font(12.0f));
    addAndMakeVisible(modelInfoLabel);

    updateModelInfo();

    // Listen for model status changes broadcast by the processor.
    audioProcessor.modelStatusBroadcaster.addChangeListener(this);

    setSize(300, 340);
}

LyrebirdAudioProcessorEditor::~LyrebirdAudioProcessorEditor() {
    audioProcessor.modelStatusBroadcaster.removeChangeListener(this);
}

void LyrebirdAudioProcessorEditor::paint(juce::Graphics& g) {
    g.fillAll(juce::Colour(0xff2d2d2d));
    g.setColour(juce::Colour(0xff3d3d3d));
    g.drawRect(getLocalBounds(), 2);
}

void LyrebirdAudioProcessorEditor::resized() {
    auto area = getLocalBounds().reduced(20);

    titleLabel.setBounds(area.removeFromTop(40));
    area.removeFromTop(10);

    modelInfoLabel.setBounds(area.removeFromTop(40));
    area.removeFromTop(10);

    loadModelButton.setBounds(area.removeFromTop(30).reduced(40, 0));
    area.removeFromTop(15);

    auto knobArea = area.removeFromTop(100);
    dryWetSlider.setBounds(knobArea.reduced(60, 0));

    dryWetLabel.setBounds(area.removeFromTop(20));
    area.removeFromTop(15);

    bypassButton.setBounds(area.removeFromTop(30).reduced(80, 0));
}

void LyrebirdAudioProcessorEditor::buttonClicked(juce::Button* button) {
    if (button == &loadModelButton) {
        fileChooser = std::make_unique<juce::FileChooser>(
            "Select Model File", juce::File{}, "*.json");

        auto flags = juce::FileBrowserComponent::openMode
                   | juce::FileBrowserComponent::canSelectFiles;

        fileChooser->launchAsync(flags, [this](const juce::FileChooser& fc) {
            auto file = fc.getResult();
            if (file.existsAsFile()) {
                if (!audioProcessor.loadModel(file)) {
                    juce::String errorMsg = audioProcessor.getLastModelError();
                    if (errorMsg.isEmpty())
                        errorMsg = "Failed to load model.";

                    juce::AlertWindow::showMessageBoxAsync(
                        juce::AlertWindow::WarningIcon,
                        "Model Load Error",
                        errorMsg);
                }
                // updateModelInfo() is called via the change listener.
            }
        });
    } else if (button == &bypassButton) {
        *audioProcessor.bypassParam = bypassButton.getToggleState();
    }
}

void LyrebirdAudioProcessorEditor::sliderValueChanged(juce::Slider* slider) {
    if (slider == &dryWetSlider)
        *audioProcessor.dryWetParam = static_cast<float>(dryWetSlider.getValue());
}

void LyrebirdAudioProcessorEditor::changeListenerCallback(juce::ChangeBroadcaster* source) {
    if (source == &audioProcessor.modelStatusBroadcaster)
        updateModelInfo();
}

void LyrebirdAudioProcessorEditor::updateModelInfo() {
    ModelStatus status = audioProcessor.getModelStatus();

    switch (status.state) {
        case ModelStatus::State::Loaded: {
            juce::File modelFile(status.file);
            juce::String sizeName = juce::String(lyrebird::getModelSizeName(status.size));
            juce::String info = sizeName + ": " + modelFile.getFileNameWithoutExtension() + "\n";
            info += juce::String::formatted("Buffer: %d | Hidden: %d | Layers: %d",
                lyrebird::getBufferLengthForSize(status.size),
                lyrebird::getHiddenSizeForSize(status.size),
                lyrebird::getNumLayersForSize(status.size));
            modelInfoLabel.setText(info, juce::dontSendNotification);
            modelInfoLabel.setColour(juce::Label::textColourId, juce::Colours::lightgreen);
            break;
        }
        case ModelStatus::State::Missing: {
            juce::File modelFile(status.file);
            juce::String info = "Missing: " + modelFile.getFileNameWithoutExtension() + "\n";
            info += "File not found – load a replacement";
            modelInfoLabel.setText(info, juce::dontSendNotification);
            modelInfoLabel.setColour(juce::Label::textColourId, juce::Colour(0xffF5A524)); // warning amber
            break;
        }
        case ModelStatus::State::Empty:
        default: {
            modelInfoLabel.setText("No model loaded\nDrop a .json file or click Load",
                                   juce::dontSendNotification);
            modelInfoLabel.setColour(juce::Label::textColourId, juce::Colours::grey);
            break;
        }
    }
}
