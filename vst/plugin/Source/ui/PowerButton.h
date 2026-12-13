#pragma once

#include "Theme.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace lyrebird {

/**
 * Power / bypass toggle button.
 *
 * Toggle state semantics match the `bypass` parameter:
 *   getToggleState() == false  →  ON  (active, accent coloured)
 *   getToggleState() == true   →  BYPASSED  (dimmed)
 *
 * The button remains interactive in all plugin states; the host's bypass
 * parameter drives the same underlying parameter.
 */
class PowerButton : public juce::Button {
public:
    PowerButton();
    ~PowerButton() override = default;

    /**
     * Paint the button.
     *
     * ON state:       accent-coloured indicator dot + "ON" text.
     * BYPASSED state: dimmed indicator dot + "BYPASSED" text.
     */
    void paintButton(juce::Graphics& g,
                     bool isMouseOverButton,
                     bool isButtonDown) override;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PowerButton)
};

} // namespace lyrebird
