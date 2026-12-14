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

  States captured:
    no_model_loaded.png     Default state, nothing loaded
    model_loaded.png        A model is loaded (requires --model)
    bypassed.png            Model loaded, bypass parameter set to true
    scale_0_75x.png         Editor at 0.75× base size (390 × 270)
    scale_2x.png            Editor at 2× base size (1040 × 720)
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
 * editor is constructed.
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
        {
            LyrebirdAudioProcessor proc;
            LyrebirdAudioProcessorEditor editor (proc);

            if (! writeSnapshot (editor,
                                 outputDir.getChildFile ("no_model_loaded.png")))
                ++failed;
        }

        // ── States that require a model file ──────────────────────────────────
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
                // ── State: model loaded ───────────────────────────────────────
                {
                    LyrebirdAudioProcessor proc;

                    if (proc.loadModel (modelFile))
                    {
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

                // ── State: bypassed ───────────────────────────────────────────
                {
                    LyrebirdAudioProcessor proc;

                    if (proc.loadModel (modelFile))
                    {
                        triggerModelSwap (proc);

                        // Set bypass parameter to true before constructing editor.
                        if (auto* bypassParam = dynamic_cast<juce::AudioParameterBool*>(
                                proc.apvts_.getParameter ("bypass")))
                        {
                            *bypassParam = true;
                        }

                        LyrebirdAudioProcessorEditor editor (proc);

                        if (! writeSnapshot (editor,
                                            outputDir.getChildFile ("bypassed.png")))
                            ++failed;
                    }
                    else
                    {
                        std::cerr << "Failed to load model for bypassed state\n";
                        ++failed;
                    }
                }

                // ── State: scale 0.75× (390 × 270) ───────────────────────────
                {
                    LyrebirdAudioProcessor proc;

                    if (proc.loadModel (modelFile))
                    {
                        triggerModelSwap (proc);

                        // Set the saved scale so the editor constructs at 0.75×.
                        proc.editorScale_ = 0.75f;

                        LyrebirdAudioProcessorEditor editor (proc);

                        if (! writeSnapshot (editor,
                                            outputDir.getChildFile ("scale_0_75x.png")))
                            ++failed;
                    }
                    else
                    {
                        std::cerr << "Failed to load model for scale_0_75x state\n";
                        ++failed;
                    }
                }

                // ── State: scale 2× (1040 × 720) ─────────────────────────────
                {
                    LyrebirdAudioProcessor proc;

                    if (proc.loadModel (modelFile))
                    {
                        triggerModelSwap (proc);

                        // Set the saved scale so the editor constructs at 2×.
                        proc.editorScale_ = 2.0f;

                        LyrebirdAudioProcessorEditor editor (proc);

                        if (! writeSnapshot (editor,
                                            outputDir.getChildFile ("scale_2x.png")))
                            ++failed;
                    }
                    else
                    {
                        std::cerr << "Failed to load model for scale_2x state\n";
                        ++failed;
                    }
                }
            }
        }
        else
        {
            // No model file provided — only the no_model_loaded state can be captured.
            std::cout << "No --model provided; skipping model_loaded, bypassed, "
                         "scale_0_75x, scale_2x states.\n";
        }

        if (failed > 0)
            setApplicationReturnValue (1);

        quit();
    }

    void shutdown() override {}
    void systemRequestedQuit() override { quit(); }
    void anotherInstanceStarted (const juce::String&) override {}
};

START_JUCE_APPLICATION (SnapshotApp)
