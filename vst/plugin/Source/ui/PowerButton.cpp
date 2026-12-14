#include "PowerButton.h"

namespace lyrebird {

// ---------------------------------------------------------------------------
// Construction
// ---------------------------------------------------------------------------

PowerButton::PowerButton()
    : juce::Button("PowerButton")
{
    setClickingTogglesState(true);
    setTooltip("Toggle bypass");
}

// ---------------------------------------------------------------------------
// Painting
// ---------------------------------------------------------------------------

void PowerButton::paintButton(juce::Graphics& g,
                               bool isMouseOverButton,
                               bool isButtonDown)
{
    const bool bypassed = getToggleState(); // true  = bypassed
    const bool active   = !bypassed;

    const auto bounds  = getLocalBounds().toFloat().reduced(0.5f);
    const float corner = Theme::cornerRadiusControl;

    // ---- Background ----
    juce::Colour bgColour = active
                                ? Theme::accent().withAlpha(0.15f)
                                : Theme::control();
    if (isButtonDown)
        bgColour = bgColour.brighter(0.15f);
    else if (isMouseOverButton)
        bgColour = bgColour.brighter(0.08f);

    g.setColour(bgColour);
    g.fillRoundedRectangle(bounds, corner);

    // ---- Border ----
    juce::Colour borderColour = active ? Theme::accent() : Theme::border();
    if (isMouseOverButton && !active)
        borderColour = Theme::textSecondary();

    g.setColour(borderColour);
    g.drawRoundedRectangle(bounds, corner, Theme::borderWidth);

    // ---- Indicator dot ----
    const float dotRadius = std::min(bounds.getHeight(), 10.0f) * 0.35f;
    const float dotX      = bounds.getX() + dotRadius * 1.8f;
    const float dotY      = bounds.getCentreY();

    g.setColour(active ? Theme::accent() : Theme::textDisabled());
    g.fillEllipse(dotX - dotRadius, dotY - dotRadius,
                  dotRadius * 2.0f, dotRadius * 2.0f);

    // ---- Label text ----
    const juce::String label = active ? "ON" : "BYPASSED";
    const float textLeft  = dotX + dotRadius * 2.0f + 4.0f;
    const float textRight = bounds.getRight() - 6.0f;
    const float textW     = textRight - textLeft;

    g.setFont(Theme::labelFont());
    g.setColour(active ? Theme::text() : Theme::textSecondary());

    if (textW > 0.0f)
        g.drawFittedText(label,
                         static_cast<int>(textLeft),
                         0,
                         static_cast<int>(textW),
                         getHeight(),
                         juce::Justification::centredLeft, 1);
}

} // namespace lyrebird
