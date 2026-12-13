#pragma once

#include "Theme.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace lyrebird {

/**
 * Flat-dark LookAndFeel for the Lyrebird plugin UI.
 *
 * Covers: buttons, combo box, popup menu, tooltip, text editor, and rotary
 * sliders (knobs).  All colours are taken from Theme — no literals here.
 *
 * FillMode for rotary sliders is communicated through Slider component
 * properties (Knob::kFillModeId, int: 0 = Unipolar, 1 = Bipolar) so that a
 * single LookAndFeel instance can serve both gain knobs and the mix knob.
 */
class LyrebirdLookAndFeel : public juce::LookAndFeel_V4 {
public:
    LyrebirdLookAndFeel();
    ~LyrebirdLookAndFeel() override = default;

    // ---- Rotary slider ----
    juce::Slider::RotaryParameters getSliderRotaryParameters() override;

    void drawRotarySlider(juce::Graphics&,
                          int x, int y, int width, int height,
                          float sliderPosProportional,
                          float rotaryStartAngle,
                          float rotaryEndAngle,
                          juce::Slider&) override;

    // ---- Slider text box ----
    juce::Label* createSliderTextBox(juce::Slider&) override;

    // ---- Button ----
    void drawButtonBackground(juce::Graphics&,
                              juce::Button&,
                              const juce::Colour& backgroundColour,
                              bool isMouseOverButton,
                              bool isButtonDown) override;

    void drawButtonText(juce::Graphics&,
                        juce::TextButton&,
                        bool isMouseOverButton,
                        bool isButtonDown) override;

    // ---- Combo box ----
    void drawComboBox(juce::Graphics&,
                      int width, int height,
                      bool isButtonDown,
                      int buttonX, int buttonY, int buttonW, int buttonH,
                      juce::ComboBox&) override;

    void positionComboBoxText(juce::ComboBox&, juce::Label&) override;

    juce::Font getComboBoxFont(juce::ComboBox&) override;

    // ---- Popup menu ----
    void drawPopupMenuBackground(juce::Graphics&, int width, int height) override;

    void drawPopupMenuItem(juce::Graphics&,
                           const juce::Rectangle<int>& area,
                           bool isSeparator,
                           bool isActive,
                           bool isHighlighted,
                           bool isTicked,
                           bool hasSubMenu,
                           const juce::String& text,
                           const juce::String& shortcutKeyText,
                           const juce::Drawable* icon,
                           const juce::Colour* textColour) override;

    juce::Font getPopupMenuFont() override;

    // ---- Tooltip ----
    juce::Rectangle<int> getTooltipBounds(const juce::String& tipText,
                                           juce::Point<int> screenPos,
                                           juce::Rectangle<int> parentArea) override;

    void drawTooltip(juce::Graphics&,
                     const juce::String& text,
                     int width, int height) override;

    // ---- Text editor ----
    void fillTextEditorBackground(juce::Graphics&,
                                  int width, int height,
                                  juce::TextEditor&) override;

    void drawTextEditorOutline(juce::Graphics&,
                               int width, int height,
                               juce::TextEditor&) override;

    // ---- Scroll bar ----
    void drawScrollbar(juce::Graphics&,
                       juce::ScrollBar&,
                       int x, int y, int width, int height,
                       bool isScrollbarVertical,
                       int thumbStartPosition,
                       int thumbSize,
                       bool isMouseOver,
                       bool isMouseDown) override;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LyrebirdLookAndFeel)
};

} // namespace lyrebird
