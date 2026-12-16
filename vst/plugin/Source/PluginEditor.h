#pragma once

#include "PluginProcessor.h"
#include "ui/EditorConstants.h"
#include "ui/Theme.h"
#include "ui/LyrebirdLookAndFeel.h"
#include "ui/Knob.h"
#include "ui/PowerButton.h"
#include "ui/LevelMeter.h"
#include "ui/ModelBar.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

/**
 * Lyrebird VST3 Plugin Editor — issue #36 rebuild, model bar issue #37.
 *
 * Layout is fixed at 520 × 360 (base size) and a single scale transform is
 * applied over the content component, so every size looks identical.
 * Scale runs from 0.75× (390 × 270) to 2× (1040 × 720) with a locked
 * aspect ratio.  The scale is persisted in the processor's saved state.
 *
 * Controls are bound to the APVTS through SliderAttachment / ButtonAttachment
 * so host automation moves the knobs.  Meters are fed at 30 Hz from the
 * processor's peak taps while the editor is visible.
 *
 * Drag-and-drop of a single .json file anywhere on the window loads the model.
 * While dragging a file over the window, a dashed overlay names the file.
 */
class LyrebirdAudioProcessorEditor : public juce::AudioProcessorEditor,
                                     public juce::FileDragAndDropTarget,
                                     private juce::Timer {
public:
    explicit LyrebirdAudioProcessorEditor(LyrebirdAudioProcessor&);
    ~LyrebirdAudioProcessorEditor() override;

    // ---- Component overrides ----
    void paint(juce::Graphics&) override;
    void resized() override;

    // ---- FileDragAndDropTarget ----
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void fileDragEnter(const juce::StringArray& files, int x, int y) override;
    void fileDragExit(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;

    /**
     * Testing / snapshot helper: simulate a drag-over state without a real
     * file drag (used by the UI snapshot tool).
     */
    void simulateDragOver(bool active, const juce::String& filename = {});

private:
    // ---- Base geometry ----
    static constexpr int   kBaseWidth  = 520;
    static constexpr int   kBaseHeight = 360;
    static constexpr float kMinScale   = lyrebird::kEditorScaleMin;
    static constexpr float kMaxScale   = lyrebird::kEditorScaleMax;

    // ---- Processor reference ----
    LyrebirdAudioProcessor& audioProcessor;

    // ---- Look and feel ----
    lyrebird::LyrebirdLookAndFeel lookAndFeel_;

    // ---- Tooltip window ----
    juce::TooltipWindow tooltipWindow_;

    // ---- Content component: all UI lives here, laid out at base size ----
    juce::Component contentComponent_;

    // ---- Header: wordmark + power button ----
    juce::Label           wordmarkLabel_;
    lyrebird::PowerButton powerButton_;

    // ---- Model bar: Previous / Name / Next / Browse + status line (issue #37) ----
    lyrebird::ModelBar modelBar_;

    // ---- Controls panel: IN meter, 3 knobs, OUT meter ----
    juce::Label              inMeterLabel_;
    lyrebird::LevelMeter     inMeter_{lyrebird::LevelMeter::ScaleSide::Right};
    lyrebird::Knob           inputKnob_{"Input", lyrebird::Knob::FillMode::Bipolar};
    lyrebird::Knob           mixKnob_{"Mix",   lyrebird::Knob::FillMode::Unipolar};
    lyrebird::Knob           outputKnob_{"Output", lyrebird::Knob::FillMode::Bipolar};
    lyrebird::LevelMeter     outMeter_{lyrebird::LevelMeter::ScaleSide::Left};
    juce::Label              outMeterLabel_;

    // ---- Footer ----
    juce::Label versionLabel_;

    // ---- Resize corner ----
    juce::ComponentBoundsConstrainer constrainer_;
    juce::ResizableCornerComponent   cornerResizer_;  // initialised in ctor list

    // ---- APVTS attachments ----
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>
        inputGainAttachment_, mixAttachment_, outputGainAttachment_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        bypassAttachment_;

    // ---- Drag-and-drop state ----
    bool         isDragOver_   = false;
    juce::String dragFileName_;

    // ---- Current scale (kept in sync with the editor's actual size) ----
    float scale_ = 1.0f;

    // ---- Helpers ----
    void layoutContentChildren();
    void updateModelBar();
    void updateKnobActiveState();

    // ---- Timer (30 Hz): feed meter taps from the processor ----
    void timerCallback() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LyrebirdAudioProcessorEditor)
};
