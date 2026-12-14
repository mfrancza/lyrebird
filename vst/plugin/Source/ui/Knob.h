#pragma once

#include "Theme.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace lyrebird {

/**
 * Rotary knob with an upper-case label above and an editable value text below.
 *
 *  - 270° arc drawn by LyrebirdLookAndFeel::drawRotarySlider.
 *  - Unipolar fill: arc fills from the start (bottom-left) to the value.
 *  - Bipolar fill:  arc fills from 12 o'clock to the value in both directions.
 *  - Double-click on the rotary area resets to the default value.
 *  - Mouse wheel adjusts the value.
 *  - Clicking the value text below opens the inline editor.
 *  - setActive(false) dims the arc (bypass / no-model state).
 *
 * The underlying juce::Slider is exposed via getSlider() so callers can set the
 * range, default value, text-value conversion, parameter attachment, tooltip etc.
 */
class Knob : public juce::Component {
public:
    /** Whether the fill arc starts at the arc origin (Unipolar) or at 12 o'clock (Bipolar). */
    enum class FillMode { Unipolar = 0, Bipolar = 1 };

    /** Property key written to the slider's component properties and read by LyrebirdLookAndFeel. */
    static const juce::Identifier kFillModeId;
    /** Property key for the active/inactive state passed to the LookAndFeel. */
    static const juce::Identifier kActiveId;

    /**
     * @param labelText  Displayed above the knob in upper case.
     * @param fillMode   Unipolar or Bipolar arc fill.
     */
    explicit Knob(const juce::String& labelText,
                  FillMode fillMode = FillMode::Unipolar);

    ~Knob() override = default;

    // ---- Slider access ----

    /** Returns the underlying Slider for range, attachment and tooltip setup. */
    juce::Slider& getSlider() noexcept       { return slider_; }
    const juce::Slider& getSlider() const noexcept { return slider_; }

    // ---- Knob state ----

    /**
     * Set the value that double-clicking the rotary area restores.
     * Call after configuring the slider range.
     */
    void setDefaultValue(double defaultValue);

    /**
     * When false the arc is drawn in the disabled (dimmed) colour.
     * The control remains interactive in all states.
     */
    void setActive(bool active);
    bool isActive() const noexcept { return active_; }

    // ---- Component ----
    void resized() override;

private:
    juce::String labelText_;
    FillMode     fillMode_;
    bool         active_ = true;

    juce::Label  nameLabel_;
    juce::Slider slider_;

    void syncProperties();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Knob)
};

} // namespace lyrebird
