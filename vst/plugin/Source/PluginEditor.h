#pragma once

#include "PluginProcessor.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

/**
 * Lyrebird VST3 Plugin Editor (GUI)
 *
 * Minimal editor kept compiling while the full UI rebuild (issue #36) is in
 * progress.  Controls for model loading, dry/wet mix and bypass are still
 * functional.  The model-size combo-box has been removed (size is now detected
 * automatically from the model file, per the design spec).
 *
 * Implements juce::ChangeListener to receive model status updates from the
 * processor so that a model loaded by setStateInformation() while the editor
 * is open is immediately reflected in the UI.
 */
class LyrebirdAudioProcessorEditor : public juce::AudioProcessorEditor,
                                     public juce::Button::Listener,
                                     public juce::Slider::Listener,
                                     public juce::ChangeListener {
public:
    explicit LyrebirdAudioProcessorEditor(LyrebirdAudioProcessor&);
    ~LyrebirdAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

    void buttonClicked(juce::Button* button) override;
    void sliderValueChanged(juce::Slider* slider) override;
    void changeListenerCallback(juce::ChangeBroadcaster* source) override;

private:
    LyrebirdAudioProcessor& audioProcessor;

    // GUI Components
    juce::TextButton  loadModelButton;
    juce::ToggleButton bypassButton;
    juce::Slider      dryWetSlider;
    juce::Label       dryWetLabel;
    juce::Label       modelInfoLabel;
    juce::Label       titleLabel;

    // File chooser
    std::unique_ptr<juce::FileChooser> fileChooser;

    void updateModelInfo();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LyrebirdAudioProcessorEditor)
};
