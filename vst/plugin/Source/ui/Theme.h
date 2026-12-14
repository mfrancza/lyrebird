#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace lyrebird {

/**
 * Lyrebird UI visual language.
 *
 * All colour tokens, metric constants and font helpers live here.
 * No colour literal (hex or named) appears in any other source file.
 */
struct Theme {
    // -------------------------------------------------------------------------
    // Colour tokens
    // -------------------------------------------------------------------------

    /** Window background. */
    static juce::Colour background()    { return juce::Colour(0xFF15171C); }

    /** Controls panel backdrop. */
    static juce::Colour panel()         { return juce::Colour(0xFF1E2229); }

    /** Buttons, name field, knob bodies, meter wells. */
    static juce::Colour control()       { return juce::Colour(0xFF2A2F39); }

    /** Dividers, outlines, knob track. */
    static juce::Colour border()        { return juce::Colour(0xFF363C49); }

    /** Primary text, knob pointers, peak-hold marks. */
    static juce::Colour text()          { return juce::Colour(0xFFE9ECF1); }

    /** Labels, status line, meter scale, version text. */
    static juce::Colour textSecondary() { return juce::Colour(0xFF98A0AE); }

    /** Disabled icons and inactive knob arcs only. Never for informational text. */
    static juce::Colour textDisabled()  { return juce::Colour(0xFF5F6775); }

    /** Active / normal-signal colour: knob value arcs, power button, meter fill. */
    static juce::Colour accent()        { return juce::Colour(0xFF35C9B5); }

    /** Attention / warning: missing-model state, meter fill above −6 dBFS. */
    static juce::Colour warning()       { return juce::Colour(0xFFF5A524); }

    /** Failure / clipping: load errors, clip indicators. */
    static juce::Colour error()         { return juce::Colour(0xFFF0616D); }

    // -------------------------------------------------------------------------
    // Metric constants
    // -------------------------------------------------------------------------

    static constexpr float cornerRadiusControl = 6.0f;  ///< Corner radius for buttons, knobs, etc.
    static constexpr float cornerRadiusPanel   = 8.0f;  ///< Corner radius for panel regions.
    static constexpr float borderWidth         = 1.0f;

    /** Meter floor level in dBFS. */
    static constexpr float meterFloorDb        = -60.0f;

    /** Level above which the meter fill switches to the warning colour. */
    static constexpr float meterWarningDb      = -6.0f;

    // -------------------------------------------------------------------------
    // Font helpers  (JUCE 8 FontOptions; no deprecated Font constructors)
    // -------------------------------------------------------------------------

    /** 15 px bold — plugin wordmark. */
    static juce::Font wordmarkFont() {
        return juce::Font(juce::FontOptions{}
                              .withHeight(15.0f)
                              .withStyle("Bold"));
    }

    /** 14 px regular — model name field. */
    static juce::Font modelNameFont() {
        return juce::Font(juce::FontOptions{}.withHeight(14.0f));
    }

    /** 13 px regular — knob value text. */
    static juce::Font knobValueFont() {
        return juce::Font(juce::FontOptions{}.withHeight(13.0f));
    }

    /** 11 px regular — status line and meter scale. */
    static juce::Font statusFont() {
        return juce::Font(juce::FontOptions{}.withHeight(11.0f));
    }

    /** 10 px regular — upper-case control labels and version text. */
    static juce::Font labelFont() {
        return juce::Font(juce::FontOptions{}.withHeight(10.0f));
    }
};

} // namespace lyrebird
