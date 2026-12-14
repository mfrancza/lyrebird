#pragma once

#include <algorithm>
#include <cmath>

namespace lyrebird {

/**
 * Meter ballistics with no JUCE dependency.
 *
 * Implements:
 *   - Instant attack   (level jumps immediately to a louder value)
 *   - 24 dB/s release  (level falls at 24 dB per second)
 *   - 1.5 s peak hold  (peak mark held for 1.5 s, then falls at release rate)
 *   - Clip latch       (latches at or above 0 dBFS; cleared explicitly)
 *
 * Call update() on each UI timer tick with the peak amplitude since the last
 * read and the elapsed time in seconds.  Query the display properties after
 * each call.
 */
class MeterBallistics {
public:
    static constexpr float kFloorDb         = -60.0f;
    static constexpr float kClipThresholdDb =   0.0f;
    static constexpr float kReleaseDbPerSec =  24.0f;
    static constexpr float kPeakHoldSec     =   1.5f;

    MeterBallistics() noexcept { reset(); }

    /**
     * Feed a new block-peak linear amplitude and advance time by dt seconds.
     *
     * @param peakLinear  Max absolute sample value since the last call.
     *                    0.0 = silence, 1.0 = 0 dBFS, >1.0 = clip.
     * @param dt          Elapsed time in seconds since the previous call.
     */
    void update(float peakLinear, float dt) noexcept {
        const float newDb = linearToDb(peakLinear);

        // Clip latch: set on the way up, cleared only by clearClip().
        if (newDb >= kClipThresholdDb)
            clipped_ = true;

        // Instant attack, 24 dB/s release.
        if (newDb >= levelDb_) {
            levelDb_ = newDb;
        } else {
            levelDb_ = std::max(newDb, levelDb_ - kReleaseDbPerSec * dt);
        }
        levelDb_ = std::max(levelDb_, kFloorDb);

        // Peak hold: reset whenever the displayed level sets a new high.
        // Guard against kFloorDb equality so silence ticks after reset() do
        // not spuriously activate the hold when both levelDb_ and peakDb_ are
        // at the floor.
        if (levelDb_ >= peakDb_ && levelDb_ > kFloorDb) {
            peakDb_          = levelDb_;
            peakHoldTimer_   = 0.0f;
            peakHoldActive_  = true;
        } else {
            peakHoldTimer_ += dt;
            if (peakHoldTimer_ >= kPeakHoldSec) {
                // Hold period expired: let the peak mark fall at release rate.
                peakDb_ = std::max(kFloorDb, peakDb_ - kReleaseDbPerSec * dt);
                if (peakDb_ <= levelDb_ || peakDb_ <= kFloorDb)
                    peakHoldActive_ = false;
            }
        }
    }

    /** Current displayed level in dBFS (kFloorDb … 0). */
    float getLevelDb() const noexcept { return levelDb_; }

    /** Peak-hold mark level in dBFS. */
    float getPeakDb() const noexcept { return peakDb_; }

    /** Whether the peak-hold mark should be rendered. */
    bool isPeakHoldActive() const noexcept { return peakHoldActive_; }

    /** Whether the clip indicator is latched. */
    bool isClipped() const noexcept { return clipped_; }

    /** Clear the clip latch (call when the user clicks the indicator). */
    void clearClip() noexcept { clipped_ = false; }

    /** Reset all state to silence. */
    void reset() noexcept {
        levelDb_        = kFloorDb;
        peakDb_         = kFloorDb;
        peakHoldTimer_  = 0.0f;
        peakHoldActive_ = false;
        clipped_        = false;
    }

private:
    static float linearToDb(float linear) noexcept {
        if (linear <= 0.0f)
            return kFloorDb;
        const float db = 20.0f * std::log10(linear);
        return std::max(db, kFloorDb);
    }

    float levelDb_       = kFloorDb;
    float peakDb_        = kFloorDb;
    float peakHoldTimer_ = 0.0f;
    bool  peakHoldActive_ = false;
    bool  clipped_        = false;
};

} // namespace lyrebird
