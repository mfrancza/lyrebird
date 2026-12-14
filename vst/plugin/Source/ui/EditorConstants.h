#pragma once

namespace lyrebird {

/**
 * Editor window scale limits.
 *
 * Shared between PluginEditor (which enforces them in the constrainer and
 * resized()) and PluginProcessor (which clamps them in setStateInformation).
 * Change only here if the allowed scale range needs updating.
 */
static constexpr float kEditorScaleMin = 0.75f;
static constexpr float kEditorScaleMax = 2.0f;

} // namespace lyrebird
