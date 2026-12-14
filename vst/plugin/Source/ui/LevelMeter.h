#pragma once

#include "MeterBallistics.h"
#include "Theme.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <atomic>

namespace lyrebird {

/**
 * Vertical level meter, −60 to 0 dBFS.
 *
 * Visual features:
 *  - Accent-colour fill below −6 dBFS, warning-colour fill above.
 *  - Peak-hold mark (a thin horizontal line in the text colour).
 *  - Clip indicator at the top that latches at or above 0 dBFS and clears
 *    on mouse click.
 *  - Optional scale labels on the left or right side.
 *
 * Usage:
 *  1. Call setLevel(linearPeak) whenever a new peak value is available
 *     (e.g. read from a processor atomic at 30 Hz).
 *  2. The component runs its own 30 Hz timer while visible and handles
 *     ballistics and repaints internally.
 *
 * The meter has no knowledge of the audio processor; it accepts plain linear
 * amplitude values.
 */
class LevelMeter : public juce::Component,
                   public juce::SettableTooltipClient,
                   private juce::Timer {
public:
    enum class ScaleSide { Left, Right };

    explicit LevelMeter(ScaleSide scaleSide = ScaleSide::Right);
    ~LevelMeter() override;

    /**
     * Submit a new peak amplitude value.
     *
     * Thread-safe: may be called from any thread.  The meter stores the
     * maximum value received since the last timer tick.
     *
     * @param linearPeak  Max |sample| since the last call.
     *                    1.0 = 0 dBFS, 0.0 = silence, >1.0 = clip.
     */
    void setLevel(float linearPeak) noexcept;

    /** Clear the latched clip indicator. */
    void clearClip() noexcept;

    /** Reset ballistics and clear the clip indicator. Must be called from the message thread. */
    void reset() noexcept;

    // ---- Component ----
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void visibilityChanged() override;

private:
    // ---- Timer ----
    static constexpr int kTimerHz = 30;
    void timerCallback() override;

    // ---- dB mapping ----
    float dbToNorm(float dB) const noexcept; ///< 0.0 = floor, 1.0 = 0 dBFS
    float normToY (float norm, int barHeight) const noexcept; ///< pixels from top

    // ---- Layout helpers ----
    juce::Rectangle<int> clipIndicatorBounds() const;
    juce::Rectangle<int> barBounds() const;
    juce::Rectangle<int> scaleBounds() const;

    ScaleSide             scaleSide_;
    std::atomic<float>    pendingPeak_{ 0.0f };
    MeterBallistics       ballistics_;

    static constexpr int kClipIndicatorH = 6;
    static constexpr int kScaleWidth     = 22;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LevelMeter)
};

} // namespace lyrebird
