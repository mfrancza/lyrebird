#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <cmath>

// MeterBallistics is a header-only plain-C++ class with no JUCE dependency.
#include "ui/MeterBallistics.h"

using namespace lyrebird;
using Catch::Matchers::WithinAbs;

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

static float dbToLinear(float dB) {
    return std::pow(10.0f, dB / 20.0f);
}

// ---------------------------------------------------------------------------
// Initial state
// ---------------------------------------------------------------------------

TEST_CASE("MeterBallistics initial state", "[meter_ballistics]") {
    MeterBallistics m;

    REQUIRE_THAT(m.getLevelDb(),  WithinAbs(MeterBallistics::kFloorDb, 0.01f));
    REQUIRE_THAT(m.getPeakDb(),   WithinAbs(MeterBallistics::kFloorDb, 0.01f));
    REQUIRE_FALSE(m.isPeakHoldActive());
    REQUIRE_FALSE(m.isClipped());
}

// ---------------------------------------------------------------------------
// Instant attack
// ---------------------------------------------------------------------------

TEST_CASE("MeterBallistics instant attack", "[meter_ballistics]") {
    MeterBallistics m;

    // Feed a signal at -12 dBFS.
    m.update(dbToLinear(-12.0f), 1.0f / 30.0f);

    REQUIRE_THAT(m.getLevelDb(), WithinAbs(-12.0f, 0.1f));
}

TEST_CASE("MeterBallistics instant attack on louder signal", "[meter_ballistics]") {
    MeterBallistics m;

    m.update(dbToLinear(-20.0f), 1.0f / 30.0f);
    // A louder signal arrives: level must jump immediately.
    m.update(dbToLinear(-6.0f),  1.0f / 30.0f);

    REQUIRE_THAT(m.getLevelDb(), WithinAbs(-6.0f, 0.1f));
}

// ---------------------------------------------------------------------------
// 24 dB/s release
// ---------------------------------------------------------------------------

TEST_CASE("MeterBallistics 24 dB/s release", "[meter_ballistics]") {
    MeterBallistics m;

    // Prime the meter to -6 dBFS.
    m.update(dbToLinear(-6.0f), 1.0f / 30.0f);
    REQUIRE_THAT(m.getLevelDb(), WithinAbs(-6.0f, 0.1f));

    // Now silence: level must fall at 24 dB/s.
    const float dt = 1.0f;  // 1 second
    m.update(0.0f, dt);

    // Expected: -6 - 24 * 1 = -30 dBFS (clamped to floor if below)
    REQUIRE_THAT(m.getLevelDb(), WithinAbs(-30.0f, 0.5f));
}

TEST_CASE("MeterBallistics release rate is 24 dB per second", "[meter_ballistics]") {
    MeterBallistics m;

    // Prime to 0 dBFS.
    m.update(1.0f, 1.0f / 30.0f);
    REQUIRE_THAT(m.getLevelDb(), WithinAbs(0.0f, 0.1f));

    // 0.5 s of silence → should drop 12 dB.
    m.update(0.0f, 0.5f);
    REQUIRE_THAT(m.getLevelDb(), WithinAbs(-12.0f, 0.5f));
}

TEST_CASE("MeterBallistics release clamps to floor", "[meter_ballistics]") {
    MeterBallistics m;

    m.update(dbToLinear(-6.0f), 1.0f / 30.0f);

    // 10 seconds of silence — well past the floor.
    m.update(0.0f, 10.0f);
    REQUIRE_THAT(m.getLevelDb(),
                 WithinAbs(MeterBallistics::kFloorDb, 0.1f));
}

// ---------------------------------------------------------------------------
// Peak hold — 1.5 s
// ---------------------------------------------------------------------------

TEST_CASE("MeterBallistics peak hold activates on signal", "[meter_ballistics]") {
    MeterBallistics m;

    m.update(dbToLinear(-12.0f), 1.0f / 30.0f);

    REQUIRE(m.isPeakHoldActive());
    REQUIRE_THAT(m.getPeakDb(), WithinAbs(-12.0f, 0.1f));
}

TEST_CASE("MeterBallistics peak mark stays during hold period", "[meter_ballistics]") {
    MeterBallistics m;

    // Prime to -6 dBFS.
    m.update(dbToLinear(-6.0f), 1.0f / 30.0f);
    const float peakAtPrime = m.getPeakDb();

    // Let just under 1.5 s of silence pass (many small ticks).
    const float dt = 1.0f / 30.0f;
    const int   ticks = static_cast<int>(1.4f / dt); // 42 ticks ≈ 1.4 s
    for (int i = 0; i < ticks; ++i)
        m.update(0.0f, dt);

    // Peak hold should still be active and unchanged.
    REQUIRE(m.isPeakHoldActive());
    REQUIRE_THAT(m.getPeakDb(), WithinAbs(peakAtPrime, 0.5f));
}

TEST_CASE("MeterBallistics peak mark falls after hold period", "[meter_ballistics]") {
    MeterBallistics m;

    m.update(dbToLinear(-6.0f), 1.0f / 30.0f);

    // Let 1.5 s + a few ticks pass in silence.
    const float dt    = 1.0f / 30.0f;
    const int   ticks = static_cast<int>((MeterBallistics::kPeakHoldSec + 0.5f) / dt);
    for (int i = 0; i < ticks; ++i)
        m.update(0.0f, dt);

    // Peak should have started falling from -6 dBFS.
    REQUIRE_THAT(m.getPeakDb(), WithinAbs(-6.0f - MeterBallistics::kReleaseDbPerSec * 0.5f,
                                           1.0f));
}

TEST_CASE("MeterBallistics peak hold resets when louder signal arrives",
          "[meter_ballistics]") {
    MeterBallistics m;

    m.update(dbToLinear(-12.0f), 1.0f / 30.0f);
    REQUIRE_THAT(m.getPeakDb(), WithinAbs(-12.0f, 0.1f));

    // A louder signal resets the peak and the hold timer.
    m.update(dbToLinear(-3.0f), 1.0f / 30.0f);
    REQUIRE_THAT(m.getPeakDb(), WithinAbs(-3.0f, 0.1f));

    // The hold timer reset, so the peak should still be active after a short time.
    m.update(0.0f, 0.5f); // 0.5 s < kPeakHoldSec
    REQUIRE(m.isPeakHoldActive());
}

// ---------------------------------------------------------------------------
// Clip latch
// ---------------------------------------------------------------------------

TEST_CASE("MeterBallistics clip latch on 0 dBFS", "[meter_ballistics]") {
    MeterBallistics m;

    // 0 dBFS exactly triggers the latch.
    m.update(1.0f, 1.0f / 30.0f);

    REQUIRE(m.isClipped());
}

TEST_CASE("MeterBallistics clip latch on above 0 dBFS", "[meter_ballistics]") {
    MeterBallistics m;

    // Signal above 1.0 (over 0 dBFS) also latches clip.
    m.update(1.5f, 1.0f / 30.0f);

    REQUIRE(m.isClipped());
}

TEST_CASE("MeterBallistics no clip below 0 dBFS", "[meter_ballistics]") {
    MeterBallistics m;

    m.update(dbToLinear(-0.1f), 1.0f / 30.0f); // just below 0 dBFS

    REQUIRE_FALSE(m.isClipped());
}

TEST_CASE("MeterBallistics clip latch persists after level drops", "[meter_ballistics]") {
    MeterBallistics m;

    m.update(1.5f, 1.0f / 30.0f); // clip
    REQUIRE(m.isClipped());

    // Let the level decay entirely.
    m.update(0.0f, 10.0f);
    REQUIRE(m.isClipped()); // still latched
}

TEST_CASE("MeterBallistics clearClip clears the latch", "[meter_ballistics]") {
    MeterBallistics m;

    m.update(2.0f, 1.0f / 30.0f);
    REQUIRE(m.isClipped());

    m.clearClip();
    REQUIRE_FALSE(m.isClipped());
}

TEST_CASE("MeterBallistics clip re-latches after clearClip if signal is loud",
          "[meter_ballistics]") {
    MeterBallistics m;

    m.update(2.0f, 1.0f / 30.0f);
    m.clearClip();
    REQUIRE_FALSE(m.isClipped());

    // Another clipping peak re-latches.
    m.update(1.1f, 1.0f / 30.0f);
    REQUIRE(m.isClipped());
}

// ---------------------------------------------------------------------------
// Reset
// ---------------------------------------------------------------------------

TEST_CASE("MeterBallistics reset clears all state", "[meter_ballistics]") {
    MeterBallistics m;

    m.update(2.0f, 0.1f); // fill everything
    m.reset();

    REQUIRE_THAT(m.getLevelDb(),  WithinAbs(MeterBallistics::kFloorDb, 0.01f));
    REQUIRE_THAT(m.getPeakDb(),   WithinAbs(MeterBallistics::kFloorDb, 0.01f));
    REQUIRE_FALSE(m.isPeakHoldActive());
    REQUIRE_FALSE(m.isClipped());
}

// ---------------------------------------------------------------------------
// Floor clamping
// ---------------------------------------------------------------------------

TEST_CASE("MeterBallistics level never drops below floor", "[meter_ballistics]") {
    MeterBallistics m;
    m.update(0.0f, 100.0f); // long silence from default state
    REQUIRE(m.getLevelDb() >= MeterBallistics::kFloorDb);
    REQUIRE(m.getPeakDb()  >= MeterBallistics::kFloorDb);
}

TEST_CASE("MeterBallistics zero-amplitude input maps to floor", "[meter_ballistics]") {
    MeterBallistics m;
    m.update(0.0f, 1.0f / 30.0f);
    REQUIRE_THAT(m.getLevelDb(), WithinAbs(MeterBallistics::kFloorDb, 0.01f));
}

TEST_CASE("MeterBallistics peak hold not activated by silence after reset", "[meter_ballistics]") {
    // After construction or reset(), both levelDb_ and peakDb_ start at kFloorDb.
    // A silence tick must NOT set peakHoldActive_ (the floor equality must not
    // count as a "new high").
    MeterBallistics m;
    m.update(0.0f, 1.0f / 30.0f);
    REQUIRE_FALSE(m.isPeakHoldActive());

    // Same check after an explicit reset().
    m.update(1.0f, 1.0f / 30.0f); // prime with real signal
    m.reset();
    m.update(0.0f, 1.0f / 30.0f);
    REQUIRE_FALSE(m.isPeakHoldActive());
}

// ---------------------------------------------------------------------------
// Realistic 30 Hz simulation
// ---------------------------------------------------------------------------

TEST_CASE("MeterBallistics 30 Hz simulation: burst then silence",
          "[meter_ballistics]") {
    MeterBallistics m;
    const float dt = 1.0f / 30.0f;

    // 10 frames of -6 dBFS signal.
    for (int i = 0; i < 10; ++i)
        m.update(dbToLinear(-6.0f), dt);

    REQUIRE_THAT(m.getLevelDb(), WithinAbs(-6.0f, 0.2f));
    REQUIRE_THAT(m.getPeakDb(),  WithinAbs(-6.0f, 0.2f));

    // 60 frames (2 s) of silence — past peak hold, level at floor.
    for (int i = 0; i < 60; ++i)
        m.update(0.0f, dt);

    REQUIRE(m.getLevelDb() < -6.0f);  // level has fallen
}
