#include "LevelMeter.h"

namespace lyrebird {

// ---------------------------------------------------------------------------
// Construction / destruction
// ---------------------------------------------------------------------------

LevelMeter::LevelMeter(ScaleSide scaleSide)
    : scaleSide_(scaleSide)
{
    // MeterBallistics default constructor calls reset(); no explicit call needed here.
}

LevelMeter::~LevelMeter() {
    stopTimer();
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

void LevelMeter::setLevel(float linearPeak) noexcept {
    // Store the maximum peak since the last timer tick (lock-free).
    float current = pendingPeak_.load(std::memory_order_relaxed);
    while (linearPeak > current) {
        if (pendingPeak_.compare_exchange_weak(current, linearPeak,
                                               std::memory_order_relaxed))
            break;
    }
}

void LevelMeter::clearClip() noexcept {
    ballistics_.clearClip();
    repaint(clipIndicatorBounds());
}

void LevelMeter::reset() noexcept {
    pendingPeak_.store(0.0f, std::memory_order_relaxed);
    ballistics_.reset();
    repaint();
}

// ---------------------------------------------------------------------------
// Timer
// ---------------------------------------------------------------------------

void LevelMeter::timerCallback() {
    constexpr float dt = 1.0f / static_cast<float>(kTimerHz);
    const float peak = pendingPeak_.exchange(0.0f, std::memory_order_relaxed);
    ballistics_.update(peak, dt);
    repaint();
}

void LevelMeter::visibilityChanged() {
    if (isVisible())
        startTimerHz(kTimerHz);
    else
        stopTimer();
}

// ---------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------

void LevelMeter::resized() {
    // Nothing to lay out — sub-regions are computed in paint() and in the
    // helper methods below.
}

juce::Rectangle<int> LevelMeter::clipIndicatorBounds() const {
    return getLocalBounds().removeFromTop(kClipIndicatorH);
}

juce::Rectangle<int> LevelMeter::barBounds() const {
    auto b = getLocalBounds().withTrimmedTop(kClipIndicatorH + 2);
    if (scaleSide_ == ScaleSide::Right)
        b = b.withTrimmedRight(kScaleWidth);
    else
        b = b.withTrimmedLeft(kScaleWidth);
    return b;
}

juce::Rectangle<int> LevelMeter::scaleBounds() const {
    auto b = getLocalBounds().withTrimmedTop(kClipIndicatorH + 2);
    if (scaleSide_ == ScaleSide::Right)
        return b.removeFromRight(kScaleWidth);
    else
        return b.removeFromLeft(kScaleWidth);
}

// ---------------------------------------------------------------------------
// dB mapping helpers
// ---------------------------------------------------------------------------

float LevelMeter::dbToNorm(float dB) const noexcept {
    // 0 = -60 dBFS (floor), 1 = 0 dBFS (top)
    return (dB - Theme::meterFloorDb) / (-Theme::meterFloorDb);
}

float LevelMeter::normToY(float norm, int barHeight) const noexcept {
    // norm 0 → bottom, norm 1 → top; y increases downward in JUCE.
    return static_cast<float>(barHeight) * (1.0f - norm);
}

// ---------------------------------------------------------------------------
// Painting
// ---------------------------------------------------------------------------

void LevelMeter::paint(juce::Graphics& g) {
    const auto clipRect = clipIndicatorBounds();
    const auto bar      = barBounds();
    const auto scale    = scaleBounds();
    const int  barH     = bar.getHeight();
    const int  barX     = bar.getX();
    const int  barY     = bar.getY();
    const int  barW     = bar.getWidth();

    // ---- Clip indicator ----
    {
        const juce::Colour clipCol = ballistics_.isClipped()
                                         ? Theme::error()
                                         : Theme::control();
        g.setColour(clipCol);
        g.fillRoundedRectangle(clipRect.toFloat(),
                               Theme::cornerRadiusControl * 0.5f);

        g.setColour(Theme::border());
        g.drawRoundedRectangle(clipRect.toFloat().reduced(0.5f),
                               Theme::cornerRadiusControl * 0.5f,
                               Theme::borderWidth);
    }

    // ---- Meter well (background) ----
    g.setColour(Theme::control());
    g.fillRoundedRectangle(bar.toFloat(),
                            Theme::cornerRadiusControl * 0.5f);
    g.setColour(Theme::border());
    g.drawRoundedRectangle(bar.toFloat().reduced(0.5f),
                            Theme::cornerRadiusControl * 0.5f,
                            Theme::borderWidth);

    // ---- Level fill ----
    {
        const float levelDb   = ballistics_.getLevelDb();
        const float levelNorm = juce::jlimit(0.0f, 1.0f, dbToNorm(levelDb));
        const float levelY    = normToY(levelNorm, barH);

        const float warningNorm = juce::jlimit(0.0f, 1.0f,
                                               dbToNorm(Theme::meterWarningDb));
        const float warningY = normToY(warningNorm, barH);

        // Normal fill (accent) — from level up to the warning threshold or top.
        if (levelNorm > 0.001f) {
            if (levelNorm <= warningNorm) {
                // Entirely in the accent zone.
                g.setColour(Theme::accent());
                g.fillRect(barX + 1,
                           static_cast<int>(barY + levelY),
                           barW - 2,
                           barH - static_cast<int>(levelY) - 1);
            } else {
                // Anchor integer Y-coordinates once so the two zones share a
                // common boundary pixel and no truncation gap appears between them.
                const int levelYi   = static_cast<int>(barY + levelY);
                const int warningYi = static_cast<int>(barY + warningY);

                // Accent zone: from warning threshold to bottom of fill.
                g.setColour(Theme::accent());
                g.fillRect(barX + 1, warningYi, barW - 2,
                           barH - (warningYi - barY) - 1);

                // Warning zone: from level to warning threshold.
                g.setColour(Theme::warning());
                g.fillRect(barX + 1, levelYi, barW - 2, warningYi - levelYi);
            }
        }
    }

    // ---- Peak-hold mark ----
    if (ballistics_.isPeakHoldActive()) {
        const float peakNorm = juce::jlimit(0.0f, 1.0f,
                                             dbToNorm(ballistics_.getPeakDb()));
        const float peakY    = normToY(peakNorm, barH);
        const float py       = static_cast<float>(barY) + peakY;

        g.setColour(Theme::text());
        g.fillRect(static_cast<float>(barX + 2), py - 1.0f,
                   static_cast<float>(barW - 4), 2.0f);
    }

    // ---- Scale labels ----
    {
        g.setFont(Theme::labelFont());
        g.setColour(Theme::textSecondary());

        const int scaleX = scale.getX();
        const int scaleW = scale.getWidth();

        // Label positions: 0, −6, −12, −24, −36, −48, −60 dBFS
        static constexpr float kLabels[] = { 0.0f, -6.0f, -12.0f, -24.0f,
                                             -36.0f, -48.0f, -60.0f };

        for (float db : kLabels) {
            const float norm = juce::jlimit(0.0f, 1.0f, dbToNorm(db));
            const float y    = static_cast<float>(barY) + normToY(norm, barH);
            const juce::String txt = (db == 0.0f) ? "0" : juce::String(static_cast<int>(db));

            const juce::Justification just = (scaleSide_ == ScaleSide::Right)
                                                 ? juce::Justification::centredLeft
                                                 : juce::Justification::centredRight;

            g.drawFittedText(txt,
                             scaleX, static_cast<int>(y) - 5,
                             scaleW, 10, just, 1);
        }
    }
}

// ---------------------------------------------------------------------------
// Mouse
// ---------------------------------------------------------------------------

void LevelMeter::mouseDown(const juce::MouseEvent& e) {
    if (clipIndicatorBounds().contains(e.getPosition()))
        clearClip();
}

} // namespace lyrebird
