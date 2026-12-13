#include "Knob.h"

namespace lyrebird {

// ---------------------------------------------------------------------------
// Static property identifiers — also consumed by LyrebirdLookAndFeel::drawRotarySlider.
// ---------------------------------------------------------------------------
const juce::Identifier Knob::kFillModeId("fillMode");
const juce::Identifier Knob::kActiveId("active");

// ---------------------------------------------------------------------------
// Construction
// ---------------------------------------------------------------------------

Knob::Knob(const juce::String& labelText, FillMode fillMode)
    : labelText_(labelText)
    , fillMode_(fillMode)
{
    // ---- Label above the knob ----
    nameLabel_.setText(labelText_.toUpperCase(), juce::dontSendNotification);
    nameLabel_.setFont(Theme::labelFont());
    nameLabel_.setColour(juce::Label::textColourId, Theme::textSecondary());
    nameLabel_.setColour(juce::Label::backgroundColourId,
                          juce::Colours::transparentBlack);
    nameLabel_.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(nameLabel_);

    // ---- Rotary slider ----
    slider_.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);

    // 270° arc: start at 7:30 (225°), end at 4:30 (495° = 135° + 360°).
    slider_.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f,
                                juce::MathConstants<float>::pi * 2.75f,
                                true);

    // The text box below is editable by clicking it.
    slider_.setTextBoxStyle(juce::Slider::TextBoxBelow,
                             false /*read-only*/, 60, 18);

    // Colour overrides for the text box (supplement LookAndFeel defaults).
    slider_.setColour(juce::Slider::textBoxTextColourId,
                       Theme::textSecondary());
    slider_.setColour(juce::Slider::textBoxBackgroundColourId,
                       juce::Colours::transparentBlack);
    slider_.setColour(juce::Slider::textBoxOutlineColourId,
                       juce::Colours::transparentBlack);
    slider_.setColour(juce::Slider::textBoxHighlightColourId,
                       Theme::accent().withAlpha(0.3f));

    // Write properties so LyrebirdLookAndFeel::drawRotarySlider can read them.
    syncProperties();

    addAndMakeVisible(slider_);
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

void Knob::setDefaultValue(double defaultValue) {
    slider_.setDoubleClickReturnValue(true, defaultValue);
}

void Knob::setActive(bool active) {
    if (active_ == active)
        return;
    active_ = active;
    syncProperties();
    repaint();
}

// ---------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------

void Knob::resized() {
    auto area = getLocalBounds();

    // Label occupies the top ~14 px.
    const int labelH = 14;
    nameLabel_.setBounds(area.removeFromTop(labelH));

    // The rest is the slider (rotary area + text box below).
    slider_.setBounds(area);
}

// ---------------------------------------------------------------------------
// Private
// ---------------------------------------------------------------------------

void Knob::syncProperties() {
    slider_.getProperties().set(kFillModeId, static_cast<int>(fillMode_));
    slider_.getProperties().set(kActiveId,   active_);
}

} // namespace lyrebird
