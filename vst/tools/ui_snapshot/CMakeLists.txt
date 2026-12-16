# Lyrebird UI Snapshot Tool
#
# Small executable that creates the plugin processor and editor, drives the
# editor into each named UI state, and writes one PNG per state to an output
# directory.  Runs on Linux without a physical display via xvfb-run.
#
# Usage (from vst/):
#   cmake -B build -DBUILD_SNAPSHOT_TOOL=ON -DJUCE_COPY_PLUGIN_AFTER_BUILD=OFF
#   cmake --build build --target lyrebird_ui_snapshot -j$(nproc)
#   xvfb-run -a build/tools/ui_snapshot/lyrebird_ui_snapshot_artefacts/Release/lyrebird_ui_snapshot \
#       --output ui-snapshots \
#       --model test/fixtures/test_model.json

juce_add_gui_app(lyrebird_ui_snapshot
    PRODUCT_NAME "lyrebird_ui_snapshot"
)

set(PLUGIN_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../plugin/Source")

target_sources(lyrebird_ui_snapshot
    PRIVATE
        main.cpp
        "${PLUGIN_SOURCE_DIR}/PluginProcessor.cpp"
        "${PLUGIN_SOURCE_DIR}/PluginEditor.cpp"
        "${PLUGIN_SOURCE_DIR}/dsp/NeuralFIRModel.cpp"
        "${PLUGIN_SOURCE_DIR}/dsp/ModelFactory.cpp"
        "${PLUGIN_SOURCE_DIR}/dsp/ModelSmall.cpp"
        "${PLUGIN_SOURCE_DIR}/dsp/ModelMedium.cpp"
        "${PLUGIN_SOURCE_DIR}/dsp/ModelLarge.cpp"
        "${PLUGIN_SOURCE_DIR}/dsp/RingBuffer.cpp"
        "${PLUGIN_SOURCE_DIR}/ui/LyrebirdLookAndFeel.cpp"
        "${PLUGIN_SOURCE_DIR}/ui/Knob.cpp"
        "${PLUGIN_SOURCE_DIR}/ui/PowerButton.cpp"
        "${PLUGIN_SOURCE_DIR}/ui/LevelMeter.cpp"
        "${PLUGIN_SOURCE_DIR}/ui/ModelBar.cpp"
)

target_include_directories(lyrebird_ui_snapshot
    PRIVATE
        "${PLUGIN_SOURCE_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}/../../modules/RTNeural/modules/json"
)

target_compile_definitions(lyrebird_ui_snapshot
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_APPLICATION_NAME_STRING="LyrebirdSnapshot"
        JUCE_APPLICATION_VERSION_STRING="1.0.0"

        # Minimal plugin-define stubs required by PluginProcessor.cpp.
        # (JucePlugin_Name is used in LyrebirdAudioProcessor::getName().)
        JucePlugin_Name="LyrebirdVST"
        JucePlugin_Desc="Lyrebird"
        JucePlugin_Manufacturer="Lyrebird"
        JucePlugin_ManufacturerCode=0x4c797265
        JucePlugin_PluginCode=0x4c796672
        JucePlugin_IsSynth=0
        JucePlugin_WantsMidiInput=0
        JucePlugin_ProducesMidiOutput=0
        JucePlugin_IsMidiEffect=0
        JucePlugin_EditorRequiresKeyboardFocus=0
        JucePlugin_Version=1.0.0
        JucePlugin_VersionCode=0x010000
        JucePlugin_VersionString="1.0.0"
)

target_link_libraries(lyrebird_ui_snapshot
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
        RTNeural
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)
