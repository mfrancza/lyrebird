#include "LyrebirdLookAndFeel.h"

namespace lyrebird {

// ---------------------------------------------------------------------------
// Identifier keys used to pass knob properties through the JUCE system.
// ---------------------------------------------------------------------------
namespace {
const juce::Identifier kFillModeId("fillMode"); // int: 0=Unipolar, 1=Bipolar
const juce::Identifier kActiveId("active");     // bool
} // namespace

// ---------------------------------------------------------------------------
// Construction
// ---------------------------------------------------------------------------

LyrebirdLookAndFeel::LyrebirdLookAndFeel() {
    // Global colour overrides that apply to any component using this LAF.
    setColour(juce::ResizableWindow::backgroundColourId, Theme::background());
    setColour(juce::DocumentWindow::backgroundColourId,  Theme::background());

    // Labels
    setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::Label::textColourId,        Theme::text());
    setColour(juce::Label::outlineColourId,     juce::Colours::transparentBlack);
    setColour(juce::Label::textWhenEditingColourId, Theme::text());

    // Text buttons
    setColour(juce::TextButton::buttonColourId,   Theme::control());
    setColour(juce::TextButton::buttonOnColourId,  Theme::accent().withAlpha(0.25f));
    setColour(juce::TextButton::textColourOffId,   Theme::text());
    setColour(juce::TextButton::textColourOnId,    Theme::accent());

    // Combo box
    setColour(juce::ComboBox::backgroundColourId, Theme::control());
    setColour(juce::ComboBox::textColourId,        Theme::text());
    setColour(juce::ComboBox::outlineColourId,     Theme::border());
    setColour(juce::ComboBox::arrowColourId,       Theme::textSecondary());
    setColour(juce::ComboBox::focusedOutlineColourId, Theme::accent());

    // Popup menu
    setColour(juce::PopupMenu::backgroundColourId,         Theme::panel());
    setColour(juce::PopupMenu::textColourId,                Theme::text());
    setColour(juce::PopupMenu::headerTextColourId,          Theme::textSecondary());
    setColour(juce::PopupMenu::highlightedBackgroundColourId, Theme::accent().withAlpha(0.2f));
    setColour(juce::PopupMenu::highlightedTextColourId,     Theme::text());

    // Text editor
    setColour(juce::TextEditor::backgroundColourId,  Theme::control());
    setColour(juce::TextEditor::textColourId,          Theme::text());
    setColour(juce::TextEditor::highlightColourId,     Theme::accent().withAlpha(0.3f));
    setColour(juce::TextEditor::highlightedTextColourId, Theme::text());
    setColour(juce::TextEditor::outlineColourId,       Theme::border());
    setColour(juce::TextEditor::focusedOutlineColourId, Theme::accent());
    setColour(juce::CaretComponent::caretColourId,       Theme::accent());

    // Slider text box colours (picked up by any slider using this LAF)
    setColour(juce::Slider::textBoxTextColourId,       Theme::textSecondary());
    setColour(juce::Slider::textBoxBackgroundColourId,  juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxOutlineColourId,     juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxHighlightColourId,   Theme::accent().withAlpha(0.3f));

    // Tooltip
    setColour(juce::TooltipWindow::backgroundColourId, Theme::panel());
    setColour(juce::TooltipWindow::textColourId,        Theme::text());
    setColour(juce::TooltipWindow::outlineColourId,     Theme::border());

    // Scroll bar
    setColour(juce::ScrollBar::backgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::ScrollBar::thumbColourId,       Theme::border());
}

// ---------------------------------------------------------------------------
// Rotary slider
// ---------------------------------------------------------------------------

juce::Slider::RotaryParameters LyrebirdLookAndFeel::getSliderRotaryParameters() {
    // 270° arc: start at 7:30 (225° clockwise from 12 o'clock),
    //           end   at 4:30 (135° clockwise from 12 o'clock + one full turn).
    const float startAngle = juce::MathConstants<float>::pi * 1.25f; // 225°
    const float endAngle   = juce::MathConstants<float>::pi * 2.75f; // 495° (= 135° + 360°)
    return { startAngle, endAngle, true };
}

void LyrebirdLookAndFeel::drawRotarySlider(
    juce::Graphics& g,
    int x, int y, int width, int height,
    float sliderPosProportional,
    float startAngle,
    float endAngle,
    juce::Slider& slider)
{
    // Read knob properties.
    const int  fillModeInt = static_cast<int>(
        slider.getProperties().getWithDefault(kFillModeId, 0));
    const bool active = static_cast<bool>(
        slider.getProperties().getWithDefault(kActiveId, true));
    const bool bipolar = (fillModeInt == 1);

    const float cx = static_cast<float>(x) + static_cast<float>(width)  * 0.5f;
    const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
    const float outerR   = (std::min(width, height) * 0.5f) - 2.0f;
    const float trackW   = 3.0f;
    const float trackR   = outerR - trackW * 0.5f;
    const float knobR    = outerR * 0.58f;

    // ---- Track arc (background) ----
    {
        juce::Path track;
        track.addArc(cx - trackR, cy - trackR, trackR * 2.0f, trackR * 2.0f,
                     startAngle, endAngle, true);
        g.setColour(Theme::border());
        g.strokePath(track, juce::PathStrokeType(trackW,
                                                  juce::PathStrokeType::curved,
                                                  juce::PathStrokeType::rounded));
    }

    // ---- Value fill arc ----
    {
        const float currentAngle = startAngle
                                 + sliderPosProportional * (endAngle - startAngle);
        const juce::Colour fillColour =
            active ? Theme::accent() : Theme::textDisabled();

        juce::Path fill;

        if (bipolar) {
            // Fill from 12 o'clock (midAngle) to current position.
            const float midAngle = (startAngle + endAngle) * 0.5f;
            if (currentAngle > midAngle + 0.001f) {
                fill.addArc(cx - trackR, cy - trackR, trackR * 2.0f, trackR * 2.0f,
                            midAngle, currentAngle, true);
            } else if (currentAngle < midAngle - 0.001f) {
                fill.addArc(cx - trackR, cy - trackR, trackR * 2.0f, trackR * 2.0f,
                            currentAngle, midAngle, true);
            }
        } else {
            // Unipolar: fill from arc start to current position.
            if (sliderPosProportional > 0.001f) {
                fill.addArc(cx - trackR, cy - trackR, trackR * 2.0f, trackR * 2.0f,
                            startAngle, currentAngle, true);
            }
        }

        if (!fill.isEmpty()) {
            g.setColour(fillColour);
            g.strokePath(fill, juce::PathStrokeType(trackW,
                                                     juce::PathStrokeType::curved,
                                                     juce::PathStrokeType::rounded));
        }
    }

    // ---- Knob body ----
    g.setColour(Theme::control());
    g.fillEllipse(cx - knobR, cy - knobR, knobR * 2.0f, knobR * 2.0f);
    g.setColour(Theme::border());
    g.drawEllipse(cx - knobR, cy - knobR, knobR * 2.0f, knobR * 2.0f, 1.0f);

    // ---- Pointer line ----
    {
        const float currentAngle = startAngle
                                 + sliderPosProportional * (endAngle - startAngle);
        const float innerFrac = 0.25f;
        const float outerFrac = 0.80f;

        const float ix = cx + std::sin(currentAngle) * knobR * innerFrac;
        const float iy = cy - std::cos(currentAngle) * knobR * innerFrac;
        const float ox = cx + std::sin(currentAngle) * knobR * outerFrac;
        const float oy = cy - std::cos(currentAngle) * knobR * outerFrac;

        juce::Path ptr;
        ptr.startNewSubPath(ix, iy);
        ptr.lineTo(ox, oy);

        g.setColour(active ? Theme::text() : Theme::textSecondary());
        g.strokePath(ptr, juce::PathStrokeType(2.0f,
                                                juce::PathStrokeType::curved,
                                                juce::PathStrokeType::rounded));
    }
}

// ---------------------------------------------------------------------------
// Slider text box
// ---------------------------------------------------------------------------

juce::Label* LyrebirdLookAndFeel::createSliderTextBox(juce::Slider& slider) {
    auto* label = LookAndFeel_V4::createSliderTextBox(slider);
    label->setFont(Theme::knobValueFont());
    label->setColour(juce::Label::textColourId,        Theme::textSecondary());
    label->setColour(juce::Label::backgroundColourId,   juce::Colours::transparentBlack);
    label->setColour(juce::Label::outlineColourId,      juce::Colours::transparentBlack);
    label->setColour(juce::Label::textWhenEditingColourId, Theme::text());
    label->setJustificationType(juce::Justification::centred);
    return label;
}

// ---------------------------------------------------------------------------
// Button
// ---------------------------------------------------------------------------

void LyrebirdLookAndFeel::drawButtonBackground(
    juce::Graphics& g,
    juce::Button& button,
    const juce::Colour& /*backgroundColour*/,
    bool isMouseOverButton,
    bool isButtonDown)
{
    const auto bounds = button.getLocalBounds().toFloat()
                            .reduced(0.5f);
    const float corner = Theme::cornerRadiusControl;

    juce::Colour fill = Theme::control();
    if (button.getToggleState())
        fill = Theme::accent().withAlpha(0.18f);
    if (isButtonDown)
        fill = fill.brighter(0.15f);
    else if (isMouseOverButton)
        fill = fill.brighter(0.08f);

    g.setColour(fill);
    g.fillRoundedRectangle(bounds, corner);

    juce::Colour outline = isMouseOverButton ? Theme::accent() : Theme::border();
    g.setColour(outline);
    g.drawRoundedRectangle(bounds, corner, Theme::borderWidth);
}

void LyrebirdLookAndFeel::drawButtonText(
    juce::Graphics& g,
    juce::TextButton& button,
    bool /*isMouseOverButton*/,
    bool /*isButtonDown*/)
{
    g.setFont(Theme::statusFont());
    g.setColour(button.getToggleState() ? Theme::accent() : Theme::text());

    const int yIndent    = juce::jmin(4, button.proportionOfHeight(0.3f));
    const int cornerSize = juce::jmin(button.getHeight(), button.getWidth()) / 2;
    const int fontHeight = juce::roundToInt(Theme::statusFont().getHeight() * 0.6f);
    const int leftIndent  = juce::jmin(fontHeight, 2 + cornerSize / (button.isConnectedOnLeft()  ? 4 : 2));
    const int rightIndent = juce::jmin(fontHeight, 2 + cornerSize / (button.isConnectedOnRight() ? 4 : 2));
    const int textWidth  = button.getWidth() - leftIndent - rightIndent;

    if (textWidth > 0)
        g.drawFittedText(button.getButtonText(),
                         leftIndent, yIndent,
                         textWidth, button.getHeight() - yIndent * 2,
                         juce::Justification::centred, 2);
}

// ---------------------------------------------------------------------------
// Combo box
// ---------------------------------------------------------------------------

void LyrebirdLookAndFeel::drawComboBox(
    juce::Graphics& g,
    int width, int height,
    bool /*isButtonDown*/,
    int buttonX, int buttonY, int buttonW, int buttonH,
    juce::ComboBox& box)
{
    const auto bounds = juce::Rectangle<float>(0.0f, 0.0f,
                                               static_cast<float>(width),
                                               static_cast<float>(height));
    const float corner = Theme::cornerRadiusControl;

    g.setColour(Theme::control());
    g.fillRoundedRectangle(bounds, corner);

    juce::Colour outline = box.hasKeyboardFocus(false) ? Theme::accent() : Theme::border();
    g.setColour(outline);
    g.drawRoundedRectangle(bounds.reduced(0.5f), corner, Theme::borderWidth);

    // Arrow
    const juce::Rectangle<int> arrowZone(buttonX, buttonY, buttonW, buttonH);
    const float arrowSize = static_cast<float>(arrowZone.getHeight()) * 0.35f;
    const float arrowX    = arrowZone.getCentreX();
    const float arrowY    = arrowZone.getCentreY() - arrowSize * 0.5f;

    juce::Path arrow;
    arrow.startNewSubPath(arrowX - arrowSize, arrowY);
    arrow.lineTo(arrowX,                arrowY + arrowSize);
    arrow.lineTo(arrowX + arrowSize,    arrowY);

    g.setColour(Theme::textSecondary());
    g.strokePath(arrow, juce::PathStrokeType(1.5f, juce::PathStrokeType::mitered,
                                              juce::PathStrokeType::square));
}

void LyrebirdLookAndFeel::positionComboBoxText(juce::ComboBox& box, juce::Label& label) {
    label.setBounds(4, 1, box.getWidth() - 30, box.getHeight() - 2);
    label.setFont(getComboBoxFont(box));
}

juce::Font LyrebirdLookAndFeel::getComboBoxFont(juce::ComboBox& /*box*/) {
    return Theme::statusFont();
}

// ---------------------------------------------------------------------------
// Popup menu
// ---------------------------------------------------------------------------

void LyrebirdLookAndFeel::drawPopupMenuBackground(juce::Graphics& g,
                                                   int width, int height) {
    const auto bounds = juce::Rectangle<float>(0.0f, 0.0f,
                                               static_cast<float>(width),
                                               static_cast<float>(height));
    g.setColour(Theme::panel());
    g.fillRoundedRectangle(bounds, Theme::cornerRadiusControl);
    g.setColour(Theme::border());
    g.drawRoundedRectangle(bounds.reduced(0.5f), Theme::cornerRadiusControl,
                            Theme::borderWidth);
}

void LyrebirdLookAndFeel::drawPopupMenuItem(
    juce::Graphics& g,
    const juce::Rectangle<int>& area,
    bool isSeparator,
    bool isActive,
    bool isHighlighted,
    bool isTicked,
    bool /*hasSubMenu*/,
    const juce::String& text,
    const juce::String& shortcutKeyText,
    const juce::Drawable* icon,
    const juce::Colour* textColour)
{
    if (isSeparator) {
        const auto r = area.toFloat().reduced(5.0f, 0.0f);
        g.setColour(Theme::border());
        g.fillRect(r.getX(), std::floor(r.getCentreY()), r.getWidth(), 1.0f);
        return;
    }

    const juce::Colour colour = textColour ? *textColour
                              : isActive   ? Theme::text()
                                           : Theme::textDisabled();

    if (isHighlighted && isActive) {
        g.setColour(Theme::accent().withAlpha(0.18f));
        g.fillRoundedRectangle(area.toFloat().reduced(2.0f, 1.0f),
                               Theme::cornerRadiusControl * 0.5f);
    }

    g.setFont(getPopupMenuFont());
    g.setColour(colour);

    const int indent  = area.getHeight();
    const int textW   = area.getWidth() - indent * 2;
    const int textX   = area.getX() + indent;
    const int textY   = area.getY();
    const int textH   = area.getHeight();

    // Tick mark
    if (isTicked) {
        g.setColour(Theme::accent());
        const float tickSize = static_cast<float>(area.getHeight()) * 0.35f;
        const float tickX    = area.getX() + (indent - tickSize) * 0.5f;
        const float tickY    = area.getCentreY() - tickSize * 0.5f;
        juce::Path tick;
        tick.startNewSubPath(tickX, tickY + tickSize * 0.5f);
        tick.lineTo(tickX + tickSize * 0.3f, tickY + tickSize);
        tick.lineTo(tickX + tickSize, tickY);
        g.strokePath(tick, juce::PathStrokeType(1.5f));
        g.setColour(colour);
    }

    if (icon != nullptr) {
        const juce::Rectangle<float> iconArea(static_cast<float>(area.getX()),
                                              static_cast<float>(area.getY()),
                                              static_cast<float>(indent),
                                              static_cast<float>(area.getHeight()));
        icon->drawWithin(g, iconArea,
                         juce::RectanglePlacement::centred |
                         juce::RectanglePlacement::onlyReduceInSize, 1.0f);
    }

    g.drawFittedText(text, textX, textY, textW, textH,
                     juce::Justification::centredLeft, 1);

    if (shortcutKeyText.isNotEmpty()) {
        g.setColour(Theme::textSecondary());
        g.drawFittedText(shortcutKeyText,
                         area.getX(), area.getY(),
                         area.getWidth() - indent, area.getHeight(),
                         juce::Justification::centredRight, 1);
    }
}

juce::Font LyrebirdLookAndFeel::getPopupMenuFont() {
    return Theme::statusFont();
}

// ---------------------------------------------------------------------------
// Tooltip
// ---------------------------------------------------------------------------

juce::Rectangle<int> LyrebirdLookAndFeel::getTooltipBounds(
    const juce::String& tipText,
    juce::Point<int> screenPos,
    juce::Rectangle<int> parentArea)
{
    // Measure the text at our label font size.
    const juce::Font f = Theme::labelFont();
    const int maxW     = 220;
    const int textW    = juce::jmin(maxW,
                                     static_cast<int>(
                                         f.getStringWidth(tipText)) + 16);
    const int textH    = static_cast<int>(f.getHeight()) * 2 + 10;

    // Position below and to the right of the mouse, constrained to the parent.
    juce::Rectangle<int> r(screenPos.x + 12, screenPos.y + 12, textW, textH);
    return r.constrainedWithin(parentArea);
}

void LyrebirdLookAndFeel::drawTooltip(juce::Graphics& g,
                                       const juce::String& text,
                                       int width, int height)
{
    const auto bounds = juce::Rectangle<float>(0.0f, 0.0f,
                                               static_cast<float>(width),
                                               static_cast<float>(height));
    g.setColour(Theme::panel());
    g.fillRoundedRectangle(bounds, Theme::cornerRadiusControl);
    g.setColour(Theme::border());
    g.drawRoundedRectangle(bounds.reduced(0.5f), Theme::cornerRadiusControl,
                            Theme::borderWidth);

    g.setFont(Theme::labelFont());
    g.setColour(Theme::text());
    g.drawFittedText(text, 8, 4, width - 16, height - 8,
                     juce::Justification::centredLeft, 2);
}

// ---------------------------------------------------------------------------
// Text editor
// ---------------------------------------------------------------------------

void LyrebirdLookAndFeel::fillTextEditorBackground(juce::Graphics& g,
                                                    int width, int height,
                                                    juce::TextEditor& editor)
{
    g.setColour(editor.findColour(juce::TextEditor::backgroundColourId));
    g.fillRoundedRectangle(0.0f, 0.0f,
                            static_cast<float>(width),
                            static_cast<float>(height),
                            Theme::cornerRadiusControl * 0.5f);
}

void LyrebirdLookAndFeel::drawTextEditorOutline(juce::Graphics& g,
                                                 int width, int height,
                                                 juce::TextEditor& editor)
{
    juce::Colour outline = editor.hasKeyboardFocus(true)
                               ? Theme::accent()
                               : Theme::border();
    g.setColour(outline);
    g.drawRoundedRectangle(0.5f, 0.5f,
                            static_cast<float>(width)  - 1.0f,
                            static_cast<float>(height) - 1.0f,
                            Theme::cornerRadiusControl * 0.5f,
                            Theme::borderWidth);
}

// ---------------------------------------------------------------------------
// Scroll bar
// ---------------------------------------------------------------------------

void LyrebirdLookAndFeel::drawScrollbar(
    juce::Graphics& g,
    juce::ScrollBar& /*bar*/,
    int x, int y, int width, int height,
    bool isVertical,
    int thumbStart, int thumbSize,
    bool isMouseOver,
    bool /*isMouseDown*/)
{
    const auto thumb = juce::Rectangle<float>(
        static_cast<float>(x + (isVertical ? 2 : thumbStart)),
        static_cast<float>(y + (isVertical ? thumbStart : 2)),
        static_cast<float>(isVertical ? width  - 4 : thumbSize),
        static_cast<float>(isVertical ? thumbSize  : height - 4));

    g.setColour(isMouseOver ? Theme::textSecondary() : Theme::border());
    g.fillRoundedRectangle(thumb, 3.0f);
}

} // namespace lyrebird
