/*
  Lyrebird UI Snapshot Tool

  Renders the plugin editor to PNG files, one per named UI state, without
  opening a DAW or a real audio device.

  Run with:
    xvfb-run -a ./lyrebird_ui_snapshot [--output <dir>] [--model <path>]

  Flags:
    --output / -o  Directory to write PNGs into   (default: ./ui-snapshots)
    --model  / -m  Path to a test model JSON file (needed for the
                   "model_loaded" state)

  States captured at this task (issue #35):
    no_model_loaded.png   Default state, nothing loaded
    model_loaded.png      A model is loaded (requires --model)

  Later tasks can extend the states list to cover: bypassed, load_error,
  missing_model, drag_over, scale_0_75x, scale_2x.
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <iostream>

//==============================================================================
/** Write a full-component snapshot to a PNG file. */
static bool writeSnapshot (juce::Component& component, const juce::File& outputFile)
{
    auto image = component.createComponentSnapshot (component.getLocalBounds());

    if (image.isNull())
    {
        std::cerr << "createComponentSnapshot returned null for "
                  << outputFile.getFileName() << "\n";
        return false;
    }

    auto outStream = outputFile.createOutputStream();
    if (! outStream)
    {
        std::cerr << "Cannot create output file: "
                  << outputFile.getFullPathName() << "\n";
        return false;
    }

    juce::PNGImageFormat png;
    if (! png.writeImageToStream (image, *outStream))
    {
        std::cerr << "Failed to write PNG: " << outputFile.getFullPathName() << "\n";
        return false;
    }

    std::cout << "Wrote " << outputFile.getFullPathName() << "\n";
    return true;
}

//==============================================================================
/**
 * Promote the staged model to the active model.
 *
 * loadModel() stores the loaded weights in a staging slot and sets an
 * atomic flag; the actual swap only happens inside processBlock().  Run
 * one silent block here so that isModelLoaded() returns true when the
 * editor is constructed and updateModelInfo() is called.
 */
static void triggerModelSwap (LyrebirdAudioProcessor& proc)
{
    proc.prepareToPlay (44100.0, 512);

    juce::AudioBuffer<float> buf (2, 512);
    buf.clear();
    juce::MidiBuffer midi;
    proc.processBlock (buf, midi);
}

//==============================================================================
class SnapshotApp : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "lyrebird-ui-snapshot"; }
    const juce::String getApplicationVersion() override { return "1.0.0"; }
    bool moreThanOneInstanceAllowed() override { return true; }

    void initialise (const juce::String& /*commandLine*/) override
    {
        // ── Parse command-line arguments ──────────────────────────────────────
        auto args = getCommandLineParameterArray();

        juce::File outputDir;
        juce::File modelFile;

        for (int i = 0; i < args.size(); ++i)
        {
            if ((args[i] == "--output" || args[i] == "-o") && i + 1 < args.size())
                outputDir = juce::File (args[++i]);
            else if ((args[i] == "--model" || args[i] == "-m") && i + 1 < args.size())
                modelFile = juce::File (args[++i]);
        }

        if (outputDir == juce::File{})
            outputDir = juce::File::getCurrentWorkingDirectory()
                            .getChildFile ("ui-snapshots");

        outputDir.createDirectory();

        int failed = 0;

        // ── State: no model loaded ────────────────────────────────────────────
        // This is the default state immediately after the processor is created.
        {
            LyrebirdAudioProcessor proc;
            LyrebirdAudioProcessorEditor editor (proc);

            if (! writeSnapshot (editor,
                                 outputDir.getChildFile ("no_model_loaded.png")))
                ++failed;
        }

        // ── State: model loaded ───────────────────────────────────────────────
        // Requires --model pointing to a compatible test-fixture JSON.
        if (modelFile != juce::File{})
        {
            if (! modelFile.existsAsFile())
            {
                std::cerr << "Model file not found: "
                          << modelFile.getFullPathName() << "\n";
                ++failed;
            }
            else
            {
                LyrebirdAudioProcessor proc;

                if (proc.loadModel (modelFile))
                {
                    // Promote the staged model so the editor sees it as loaded.
                    triggerModelSwap (proc);

                    LyrebirdAudioProcessorEditor editor (proc);

                    if (! writeSnapshot (editor,
                                        outputDir.getChildFile ("model_loaded.png")))
                        ++failed;
                }
                else
                {
                    std::cerr << "Failed to load model: "
                              << modelFile.getFullPathName() << "\n";
                    ++failed;
                }
            }
        }

        // ── Future states go here ─────────────────────────────────────────────
        // Later tasks can add states below.  Each state should:
        //   1. Create a LyrebirdAudioProcessor.
        //   2. Drive it into the desired condition (bypass, error, missing, …).
        //   3. Construct LyrebirdAudioProcessorEditor.
        //   4. Call writeSnapshot() with an output filename that matches the
        //      state name in the design doc.
        //
        // Planned states (issues #36 and #37):
        //   bypassed        (proc.bypassParam = true before creating editor)
        //   load_error      (after a failed loadModel, before retry)
        //   missing_model   (setStateInformation with a path that no longer exists)
        //   drag_over       (once the editor exposes a drag-overlay method)
        //   scale_0_75x     (editor resized to 0.75× base dimensions)
        //   scale_2x        (editor resized to 2× base dimensions)

        if (failed > 0)
            setApplicationReturnValue (1);

        quit();
    }

    void shutdown() override {}
    void systemRequestedQuit() override { quit(); }
    void anotherInstanceStarted (const juce::String&) override {}
};

START_JUCE_APPLICATION (SnapshotApp)
