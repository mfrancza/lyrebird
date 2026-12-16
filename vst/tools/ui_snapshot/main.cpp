/*
  Lyrebird UI Snapshot Tool

  Renders the plugin editor to PNG files, one per named UI state, without
  opening a DAW or a real audio device.

  Run with:
    xvfb-run -a ./lyrebird_ui_snapshot [--output <dir>] [--model <path>]

  Flags:
    --output / -o  Directory to write PNGs into   (default: ./ui-snapshots)
    --model  / -m  Path to a test model JSON file (needed for most states)

  States captured:
    no_model_loaded.png     Default state, nothing loaded
    model_loaded.png        A model is loaded (requires --model)
    bypassed.png            Model loaded, bypass parameter set to true
    load_error.png          Model loaded, then a bad file load attempted
    missing.png             Session restored with a model path that no longer exists
    drag_over.png           A .json file is being dragged over the window
    scale_0_75x.png         Editor at 0.75x base size (390 x 270)
    scale_2x.png            Editor at 2x base size (1040 x 720)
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

/**
 * Build a minimal LyrebirdState XML block and feed it to setStateInformation.
 * Used to inject a model path (possibly non-existent) so we can reach the
 * Missing state without calling loadModel() with a real file.
 */
static void injectStateWithPath (LyrebirdAudioProcessor& proc,
                                 const juce::String& modelPath)
{
    juce::XmlElement root ("LyrebirdState");
    root.setAttribute ("version", 1);
    root.setAttribute ("modelPath", modelPath);
    root.setAttribute ("editorScale", 1.0);

    juce::MemoryBlock block;
    juce::AudioProcessor::copyXmlToBinary (root, block);
    proc.setStateInformation (block.getData(), (int) block.getSize());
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
        // ---- Parse command-line arguments ------------------------------------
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

        // ---- State: no model loaded ------------------------------------------
        {
            LyrebirdAudioProcessor proc;
            LyrebirdAudioProcessorEditor editor (proc);

            if (! writeSnapshot (editor,
                                 outputDir.getChildFile ("no_model_loaded.png")))
                ++failed;
        }

        // ---- State: missing model --------------------------------------------
        // Inject a state with a path that doesn't exist; setStateInformation
        // detects the missing file and enters the Missing state.
        {
            LyrebirdAudioProcessor proc;
            injectStateWithPath (proc, "/nonexistent/models/my_effect.json");

            LyrebirdAudioProcessorEditor editor (proc);

            if (! writeSnapshot (editor,
                                 outputDir.getChildFile ("missing.png")))
                ++failed;
        }

        // ---- States that require a model file --------------------------------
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
                // ---- State: model loaded -------------------------------------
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

                // ---- State: bypassed -----------------------------------------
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

                // ---- State: load error ---------------------------------------
                // Load the real model first so the name bar shows something
                // meaningful, then attempt to load a non-existent file so the
                // error overlay appears over the loaded state.
                {
                    LyrebirdAudioProcessor proc;

                    if (proc.loadModel (modelFile))
                    {
                        triggerModelSwap (proc);

                        // Attempt a load that will fail — this sets lastError in
                        // ModelStatus.  The previously loaded model keeps running.
                        proc.loadModel (juce::File ("/nonexistent/bad_model.json"));

                        LyrebirdAudioProcessorEditor editor (proc);

                        if (! writeSnapshot (editor,
                                            outputDir.getChildFile ("load_error.png")))
                            ++failed;
                    }
                    else
                    {
                        std::cerr << "Failed to load model for load_error state\n";
                        ++failed;
                    }
                }

                // ---- State: drag-over ----------------------------------------
                {
                    LyrebirdAudioProcessor proc;

                    if (proc.loadModel (modelFile))
                    {
                        triggerModelSwap (proc);

                        LyrebirdAudioProcessorEditor editor (proc);
                        editor.simulateDragOver (true, "my_new_effect.json");

                        if (! writeSnapshot (editor,
                                            outputDir.getChildFile ("drag_over.png")))
                            ++failed;
                    }
                    else
                    {
                        std::cerr << "Failed to load model for drag_over state\n";
                        ++failed;
                    }
                }

                // ---- State: scale 0.75x (390 x 270) -------------------------
                {
                    LyrebirdAudioProcessor proc;

                    if (proc.loadModel (modelFile))
                    {
                        triggerModelSwap (proc);

                        // Set the saved scale so the editor constructs at 0.75x.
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

                // ---- State: scale 2x (1040 x 720) ---------------------------
                {
                    LyrebirdAudioProcessor proc;

                    if (proc.loadModel (modelFile))
                    {
                        triggerModelSwap (proc);

                        // Set the saved scale so the editor constructs at 2x.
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
            // No model file provided: only no_model_loaded and missing can be captured.
            std::cout << "No --model provided; skipping model_loaded, bypassed, "
                         "load_error, drag_over, scale_0_75x, scale_2x states.\n";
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
