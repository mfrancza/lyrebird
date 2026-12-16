#pragma once

#include "Theme.h"
#include <juce_gui_basics/juce_gui_basics.h>

// Forward declarations so PluginProcessor.h stays out of this header.
class LyrebirdAudioProcessor;

namespace lyrebird {

/**
 * Model bar and status line for the Lyrebird plugin editor.
 *
 * Layout (all coords at the base 520 px wide canvas):
 *   Row 1 (kBarH = 36 px)    — [‹] [Name▾] [›] [Browse]
 *   Row 2 (kStatusH = 24 px) — status text, optionally with [×] or [Locate…]
 *
 * Status line states (driven by the processor's ModelStatus):
 *   Loaded  — model details + position in folder (e.g. "2 of 5")
 *   Empty   — hint to drop a file or click Browse
 *   Missing — amber text naming the searched folder + [Locate…] button
 *   Error   — red error text + [×] dismiss (overlays the state above)
 *
 * The error display is local to this component: a failed load leaves the
 * processor status unchanged, so this component tracks it separately via
 * the lastSeenError_ / showError_ pair.  The error clears when the user
 * clicks × or when a successful load arrives via the ChangeListener.
 */
class ModelBar : public juce::Component,
                 private juce::ChangeListener {
public:
    /** Height of the button row. */
    static constexpr int kBarH    = 36;
    /** Height of the status line. */
    static constexpr int kStatusH = 24;
    /** Total height the editor must allocate for this component. */
    static constexpr int kTotalH  = kBarH + kStatusH;

    explicit ModelBar(LyrebirdAudioProcessor& processor);
    ~ModelBar() override;

    // ---- Component overrides ----
    void paint(juce::Graphics&) override;
    void resized() override;

    /**
     * Re-read the processor's ModelStatus and refresh all visible elements.
     * Safe to call from the message thread at any time (also called by the
     * ChangeListener whenever the processor broadcasts a status change).
     */
    void refresh();

    /**
     * Load a file and refresh.  Also called by the editor's drag-and-drop
     * handler so the same logic (load → save folder → refresh) is not
     * duplicated.
     */
    void loadFile(const juce::File& file);

private:
    LyrebirdAudioProcessor& processor_;

    // ---- Bar row (Row 1) ----
    juce::TextButton prevButton_;    ///< ‹  Navigate to previous model in folder
    juce::TextButton nameButton_;    ///< Current model name, clicks opens list menu
    juce::TextButton nextButton_;    ///< ›  Navigate to next model in folder
    juce::TextButton browseButton_;  ///< Opens the system file chooser

    // ---- Status row (Row 2) ----
    juce::Label      statusLabel_;
    juce::TextButton dismissButton_;  ///< × to dismiss load errors
    juce::TextButton locateButton_;   ///< Locate… — appears only in Missing state

    // ---- Error display state ----
    bool         showError_    = false;
    juce::String errorText_;
    juce::String lastSeenError_;   ///< detects new errors from the processor

    // ---- File chooser (keep alive until async callback fires) ----
    std::unique_ptr<juce::FileChooser> fileChooser_;

    // ---- ChangeListener ----
    void changeListenerCallback(juce::ChangeBroadcaster*) override;

    // ---- Folder helpers ----
    /** List all .json files in the same folder as the current model, sorted
     *  case-insensitively.  Returns an empty array when no model is loaded. */
    juce::Array<juce::File> listModelsInCurrentFolder() const;

    /** Returns the 0-based index of the current model in the given list, or -1. */
    int indexOfCurrentModel(const juce::Array<juce::File>& models) const;

    // ---- Browse folder preference (per-user settings file) ----
    juce::File getBrowseStartFolder() const;
    void saveLastFolder(const juce::File& folder);

    // ---- Actions ----
    void navigatePrev();
    void navigateNext();
    void openBrowse();
    void openLocate();
    void showNameMenu();

    // ---- Internal state application ----
    void applyState();  ///< update all child components from processor status + showError_

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModelBar)
};

} // namespace lyrebird
