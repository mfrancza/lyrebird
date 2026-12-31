# Lyrebird VST3 Plugin

A real-time VST3 audio plugin and Standalone app that runs trained Lyrebird neural FIR models for DAW integration.

## Features

- Real-time neural network inference using RTNeural (XSIMD backend)
- Input gain, dry/wet mix, and output gain knobs (−24 to +24 dB; mix 0–100 %)
- Bypass with click-free crossfade; the host's own bypass button is wired to the same parameter
- Input and output level meters with peak hold and clip indicators
- Model browser: Previous/Next navigation, model name drop-down, drag-and-drop loading, remembered browse folder
- Automatic model size detection from the model file (Small / Medium / Large); no manual size selection required
- Stereo support (each channel processed independently with the same model)
- Automatic latency compensation
- Resizable window (0.75× to 2×, locked aspect ratio); size saved with the session
- All controls bound to host parameters — automation of Input, Mix, Output and Bypass is fully supported
- Sessions saved with the previous release load correctly; Mix and Bypass are restored

## Requirements

- Docker (recommended), OR:
- CMake 3.21+
- C++17 compiler (GCC 9+, Clang 10+, MSVC 2019+)
- Git (for submodules)
- Linux: JUCE dependencies (see Native Build below)

## Building with Docker (Recommended)

Docker provides a consistent build environment with all dependencies pre-installed.

### Quick Start

```bash
cd lyrebird/vst

# Build the plugin
./build.sh

# Build and run tests
./build.sh test

# Open interactive shell
./build.sh shell

# Clean build artifacts
./build.sh clean
```

### Using Docker Compose

```bash
# Build plugin
docker-compose run --rm build

# Run tests
docker-compose run --rm test

# Interactive shell
docker-compose run --rm shell
```

### Manual Docker Commands

```bash
# Build the Docker image
docker build -t lyrebird-vst-builder .

# Run full build with tests
docker run --rm -v $(pwd)/..:/workspace lyrebird-vst-builder

# Interactive shell
docker run --rm -it -v $(pwd)/..:/workspace lyrebird-vst-builder bash
```

The VST3 plugin will be output to:
```
build/plugin/LyrebirdVST_artefacts/VST3/Lyrebird.vst3
```

## Native Build (without Docker)

### Linux Dependencies

```bash
sudo apt install -y \
    build-essential cmake git pkg-config \
    libasound2-dev libjack-jackd2-dev ladspa-sdk \
    libcurl4-openssl-dev libfreetype6-dev \
    libx11-dev libxcomposite-dev libxcursor-dev \
    libxext-dev libxinerama-dev libxrandr-dev \
    libxrender-dev libwebkit2gtk-4.0-dev \
    libglu1-mesa-dev mesa-common-dev
```

### Clone Submodules

```bash
cd lyrebird/vst
git submodule add https://github.com/juce-framework/JUCE modules/JUCE
git submodule add https://github.com/jatinchowdhury18/RTNeural modules/RTNeural
```

Or if submodules are already configured:

```bash
git submodule update --init --recursive
```

### Configure and Build

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

### Build with Tests

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTS=ON
cmake --build build --config Release
ctest --test-dir build
```

## Exporting Models

Convert trained PyTorch models to the RTNeural JSON format:

```bash
cd lyrebird/vst/python
python export_model.py ../../models/russian_fuzz_fir_model.pth russian_fuzz.json \
    --buffer_length 512 \
    --hidden_size 128 \
    --num_layers 3
```

### Arguments

| Argument | Description |
|----------|-------------|
| `model_path` | Path to the trained .pth file |
| `output_path` | Path for the output JSON file |
| `--buffer_length` | Buffer length used during training |
| `--hidden_size` | Hidden layer size |
| `--num_layers` | Number of hidden layers |
| `--num_channels` | Number of audio channels (default: 1) |

The exported JSON encodes the model architecture alongside the weights. The plugin reads the architecture from the file and selects the matching implementation automatically. The three supported size presets are:

| Size | Buffer length | Hidden size | Layers | Latency @ 44.1 kHz |
|------|--------------|-------------|--------|---------------------|
| Small | 128 samples | 32 | 2 | ~2.9 ms |
| Medium | 256 samples | 64 | 2 | ~5.8 ms |
| Large | 512 samples | 128 | 3 | ~11.6 ms |

A file whose configuration does not match one of these three presets is rejected with an error that names the configuration found.

## Usage in DAW

1. Copy `Lyrebird.vst3` to your VST3 plugin folder:
   - **Windows:** `C:\Program Files\Common Files\VST3\`
   - **macOS:** `/Library/Audio/Plug-Ins/VST3/`
   - **Linux:** `~/.vst3/`

2. Load the plugin on an audio track in your DAW.

3. Click **Browse** (or drag a `.json` model file onto the window) to load a model.  
   The plugin detects the model size from the file — no manual size selection is needed.

4. Adjust the **Input**, **Mix** and **Output** knobs. Double-click any knob to reset it to its default.

5. Use the **‹** and **›** arrows or click the model name to navigate between models in the same folder. Browse always opens in the last folder a model was loaded from.

6. The **power button** in the top-right corner toggles bypass; the host's own bypass button also drives it.

If a session is restored and the model file has moved, the plugin enters a **Missing** state: the status line names the folder that was searched and a **Locate…** button opens the file chooser to recover it. The saved path is kept until a new model is loaded.

## Standalone App

The build also produces a Standalone application (`LyrebirdVST`). The UI and controls are identical to the VST3; audio device selection uses JUCE's built-in settings window (accessible from the app menu).

## Limitations

- **Sample rate:** Models trained at 44.1 kHz work best at that rate
- **Mono models:** Stereo is processed as two independent mono channels; a mono model processes each channel with identical weights
- **CPU only:** No GPU acceleration (but SIMD-optimized via XSIMD)
- **Background loading:** Models are loaded on the message thread; a large model (≈ 2 MB JSON) causes a brief pause

## Project Structure

```
vst/
├── CMakeLists.txt           # Top-level CMake
├── README.md                # This file
├── Dockerfile               # Docker build environment
├── docker-compose.yml       # Docker compose config
├── build.sh                 # Build helper script
├── modules/                 # Git submodules
│   ├── JUCE/
│   └── RTNeural/
├── python/
│   ├── export_model.py      # Model conversion script
│   └── test_export_model.py # Export script tests
├── plugin/
│   ├── CMakeLists.txt
│   └── Source/
│       ├── PluginProcessor.cpp/h   # Audio processing, APVTS, state, meters
│       ├── PluginEditor.cpp/h      # Editor layout, attachments, drag-and-drop, resizing
│       ├── dsp/
│       │   ├── ModelInterface.h      # IModel interface and size presets
│       │   ├── ModelFactory.h/cpp    # Runtime model creation by size
│       │   ├── NeuralFIRModel.h/cpp  # RTNeural wrapper (base class)
│       │   ├── ModelSmall.h/cpp      # Small preset (128/32/2)
│       │   ├── ModelMedium.h/cpp     # Medium preset (256/64/2)
│       │   ├── ModelLarge.h/cpp      # Large preset (512/128/3)
│       │   └── RingBuffer.h/cpp      # Sample buffer
│       ├── ui/
│       │   ├── Theme.h               # Colour tokens, metrics, fonts
│       │   ├── LyrebirdLookAndFeel.h/cpp  # Custom JUCE LookAndFeel
│       │   ├── Knob.h/cpp            # Rotary slider with label and value text
│       │   ├── PowerButton.h/cpp     # Bypass toggle with ON/BYPASSED label
│       │   ├── LevelMeter.h/cpp      # Peak meter with hold and clip indicator
│       │   ├── MeterBallistics.h     # Attack/release/hold maths (no JUCE dependency)
│       │   └── ModelBar.h/cpp        # Prev/name/next/browse, status line
│       └── utils/
│           └── ModelLoader.h         # JSON utilities
├── tools/
│   └── ui_snapshot/
│       ├── CMakeLists.txt
│       └── main.cpp          # Renders editor states to PNG without a host
└── test/
    ├── CMakeLists.txt
    ├── test_ring_buffer.cpp
    ├── test_neural_model.cpp
    ├── test_meter_ballistics.cpp  # MeterBallistics unit tests
    ├── test_plugin_processor.cpp  # State round-trip, gain, missing-model tests
    ├── generate_test_model.py     # Generates test model fixtures
    └── fixtures/
        └── test_model.json
```

## Performance

The plugin uses RTNeural with the XSIMD backend for SIMD-optimized inference. Expected performance:

- **Target:** >10x real-time (process 1 second in <100ms)
- **Typical:** 50-100x real-time on modern CPUs

Profile with your specific hardware and model to verify.

## License

See parent project license.
