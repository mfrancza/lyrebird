# Design: User interface refresh for the plugins

**Issue:** [#24](https://github.com/mfrancza/lyrebird/issues/24)

## Summary

The plugin editor is replaced with a flat, dark, resizable interface built
around three knobs (Input, Mix, Output), input and output level meters, and a
model bar that loads, browses and reports on models. The manual Model Size
selector goes away: the plugin reads the architecture from the model file and
picks the right implementation itself. Controls are bound to host parameters,
so automation and the UI stay in sync.

![Model loaded](user-interface-refresh/loaded.svg)

## Requirements as understood

Issue #24 asks, in full: *"Refresh the plugin user interface so it is more
aesthetic and easier to use."* The issue has no grooming comments. Scope was
settled with the maintainer during design (2026-12-03):

| Question | Answer |
|----------|--------|
| How far beyond restyling should this go? | All four: UX fixes to the existing controls, input/output gain, level meters, and a model browser. |
| Visual direction? | Flat modern dark: neutral dark panel, one accent colour, vector-drawn controls. |
| What happens to the host-visible Model Size parameter? | Remove it. |
| Design artifacts? | This document plus SVG mockups of the main states. |

"The plugins" is read as the two formats built from `vst/plugin`: the VST3
plugin and the Standalone app. They share one editor, so one design covers
both. The Raspberry Pi runner (`pi/`) is a headless service with no UI and is
not affected.

### Problems in the current editor

These come from reading `vst/plugin/Source/PluginEditor.cpp` and
`PluginProcessor.cpp` at `0ef64de`:

1. **Model Size must be set by hand before loading.** The model JSON already
   states `buffer_length`, `hidden_size` and `num_layers`, but the user has to
   pick the matching size in a combo box first; otherwise a modal alert reports
   a mismatch.
2. **Controls are not bound to parameters.** The knob and bypass toggle write
   to the parameters but never read them back, so host automation and preset
   recall do not move the controls. The `modelSize` parameter does nothing when
   the host changes it.
3. **Loading a model is bare.** The file chooser opens at an unspecified
   folder every time, there is no drag-and-drop, and the only way to compare
   models is to go through the file dialog again.
4. **A missing model fails silently.** If the saved model path no longer
   exists when a session is restored, nothing is loaded, nothing is shown, and
   the path is dropped from the state the next time the session is saved.
5. **The editor does not refresh after a session restore.** A model loaded by
   `setStateInformation` while the editor is open is not reflected in the UI.
6. **No level control or feedback.** Distortion and fuzz models respond very
   differently depending on input level, but there is no input trim, no output
   level, and no metering.
7. **Stock appearance, fixed size.** Default JUCE look and feel, a fixed
   300 × 400 window, and the mix shown as `0.00–1.00` rather than a percentage.

## Design

### Layout

The editor has a base size of **520 × 360** and four regions, top to bottom:

| Region | Contents |
|--------|----------|
| Header | Wordmark on the left; power (bypass) button with an `ON` / `BYPASSED` label on the right. |
| Model bar | Previous, model name (opens a list of the models in the same folder), Next, Browse. |
| Status line | One line of text under the model bar. Shows model details, guidance, a warning or an error depending on state. |
| Controls panel | IN meter, Input knob, Mix knob (larger), Output knob, OUT meter. |

A footer strip carries the plugin version and the resize grip.

The exact geometry is in the SVG mockups; their coordinates are the base
layout and can be read off directly.

### States

| State | Mockup | Behaviour |
|-------|--------|-----------|
| Loaded | [loaded.svg](user-interface-refresh/loaded.svg) | Name field shows the file name without extension. Status line shows size preset, window length and hidden layout, and the model's position in its folder (`2 of 5`). |
| Empty | [empty.svg](user-interface-refresh/empty.svg) | Name field reads "No model loaded". Status line tells the user to drop a file or click Browse. Previous, Next and the name menu are disabled. Knob arcs are dimmed because audio passes through unprocessed; the power button still shows the bypass setting. |
| Load error | [error.svg](user-interface-refresh/error.svg) | Status line turns red and gives the file name and reason. The previously loaded model keeps running and stays in the name field. The error clears on the next successful load or when dismissed. |
| Missing | [missing.svg](user-interface-refresh/missing.svg) | Shown when the session's model file cannot be found. Name field and status line turn amber, the status line names the folder that was searched, and a **Locate…** action opens the file chooser. Audio passes through unprocessed, so knob arcs are dimmed; the power button still shows the bypass setting. Previous, Next and the name menu are disabled; Browse and **Locate…** stay enabled. The saved path is kept until the user loads something else. |
| Bypassed | [bypassed.svg](user-interface-refresh/bypassed.svg) | Power button and knob arcs dim; label reads `BYPASSED`. All controls, including the model bar, stay usable. |
| Drag-over | [drag-over.svg](user-interface-refresh/drag-over.svg) | While a `.json` file is dragged over the window, a dashed overlay names the file that will be loaded. |

![Empty](user-interface-refresh/empty.svg)
![Load error](user-interface-refresh/error.svg)
![Missing model](user-interface-refresh/missing.svg)
![Bypassed](user-interface-refresh/bypassed.svg)
![Drag-over](user-interface-refresh/drag-over.svg)

### Visual language

Colours are defined once in `Source/ui/Theme.h` and used by name everywhere
else.

| Token | Value | Used for |
|-------|-------|----------|
| `background` | `#15171C` | Window background |
| `panel` | `#1E2229` | Controls panel |
| `control` | `#2A2F39` | Buttons, name field, knob bodies, meter wells |
| `border` | `#363C49` | Dividers, outlines, knob track |
| `text` | `#E9ECF1` | Primary text, knob pointers, peak-hold marks |
| `textSecondary` | `#98A0AE` | Labels, status line, meter scale, version |
| `textDisabled` | `#5F6775` | Disabled icons and inactive knob arcs only; never text that carries information |
| `accent` | `#35C9B5` | Knob value arcs, power button, meter fill, links |
| `warning` | `#F5A524` | Missing-model state, meter fill above −6 dBFS |
| `error` | `#F0616D` | Load errors, clip indicators |

Colour carries three meanings and nothing else: accent means active or
normal signal, amber means attention, red means failure or clipping.

All text meets a 4.5:1 contrast ratio against the surface it sits on.
`textSecondary` is 6.1:1 on `panel`; `textDisabled` is 2.8:1 and is therefore
reserved for disabled icons and inactive arcs.

Typography uses JUCE's default sans-serif typeface at four sizes: wordmark
15 px bold with wide tracking, model name 14 px medium, knob values 13–15 px,
labels 10–11 px (labels in upper case with wide tracking). Corner radii are
6 px on controls and 8 px on panels.

### Controls

| Control | Parameter | Range and display | Default |
|---------|-----------|-------------------|---------|
| Input knob | `inputGain` (new) | −24.0 to +24.0 dB, 0.1 dB steps | 0.0 dB |
| Mix knob | `dryWet` (existing ID, host name changed to "Mix") | 0–100 % | 100 % |
| Output knob | `outputGain` (new) | −24.0 to +24.0 dB, 0.1 dB steps | 0.0 dB |
| Power button | `bypass` (existing) | On / Bypassed | On |

- Knobs are drawn as a 270° arc. Mix fills from the start of the arc; the two
  gain knobs fill from the 12 o'clock (0 dB) position in either direction.
- Double-click resets a knob to its default. The mouse wheel adjusts it. The
  value text under each knob can be clicked and typed into.
- Every control has a tooltip.
- `bypass` is also returned from `getBypassParameter()` so the host's own
  bypass button drives the same parameter.
- The power button and its label show the `bypass` parameter and nothing
  else. They stay lit and read `ON` in the Empty and Missing states.
- Knob arcs show whether the effect is being heard. They take the dimmed,
  inactive appearance when bypassed, when no model is loaded, and when the
  model is missing. The knobs stay adjustable in all three.

### Signal flow, gain and metering

```
dry  = x
wet  = outputGain * model(inputGain * x)
y    = dry + bypassGain * mix * (wet - dry)
```

`bypassGain` is the existing click-free bypass ramp. Both gains are smoothed
over 20 ms. With no model loaded, or with the model missing, `y = x` as today.

- **IN meter** shows the peak of `inputGain * x`: the level reaching the
  model, which is the level the user needs to judge.
- **OUT meter** shows the peak of `y`: what the plugin hands back to the host.
- Each meter is a single bar showing the louder of the two channels, on a
  −60 to 0 dBFS scale, with a peak-hold mark and a clip indicator that latches
  at 0 dBFS and clears when clicked.
- Each meter has one `std::atomic<float>` holding the **maximum peak since
  the editor last read it**. Many audio blocks run between two 30 Hz reads, so
  the audio thread never overwrites the value with a quieter block: at the end
  of each block it stores `max(current, blockPeak)`. The editor reads with an
  atomic exchange to zero, so no block's peak, and no clip, is lost between
  reads. If an exchange lands between the audio thread's load and store, the
  peak just read is counted again in the next read, which is harmless; a peak
  is never dropped.
- The editor reads on a 30 Hz timer and applies the ballistics (instant
  attack, 24 dB/s release, 1.5 s peak hold). The timer runs only while the
  editor is showing.

### Model loading

- **Size is detected, not chosen.** `loadModel` reads the `config` block,
  maps `(buffer_length, hidden_size, num_layers)` to Small, Medium or Large,
  and builds that implementation. A file whose configuration matches none of
  the three is rejected with an error that states the configuration found.
- **One parse per load.** The JSON (about 2 MB for a Large model) is parsed
  once and both channel instances are built from the parsed document, rather
  than reading the file twice as today. This matters once Previous/Next make
  loading a frequent action.
- **The hand-off to the audio thread must be safe under rapid switching.**
  Today the message thread overwrites the staging slots while the audio thread
  may be swapping them. The staging slots get a lock that the audio thread only
  ever try-locks, skipping the swap for that block if it is contended.
- **Status is a single query.** The processor exposes a `ModelStatus` (state:
  Empty, Loaded or Missing; file; size; last error) and broadcasts a change
  whenever it changes, so the editor also updates when the host restores state
  while the window is open.
- **Reported latency follows the loaded model.** The value is recomputed and
  passed to `setLatencySamples` whenever the active size changes, not only in
  `prepareToPlay`.

### Model bar

- **Browse** opens a file chooser starting in the current model's folder; if
  there is none, in the last folder a model was loaded from (remembered across
  sessions and plugin instances in a per-user settings file); otherwise in the
  user's documents folder.
- **Drag-and-drop** of a single `.json` file onto any part of the window loads
  it.
- **Previous / Next** step through the `.json` files in the current model's
  folder (not sub-folders), in natural, case-insensitive order, wrapping at the
  ends. The folder is listed again each time, so files added while the plugin
  is open show up.
- **Clicking the name** opens a menu of the same files with the current one
  ticked.
- Previous, Next and the name menu are disabled in the Empty and Missing
  states, where there is no folder to list. Previous and Next are also disabled
  when the folder holds a single model.
- Files are listed by name without being opened. A file that is not a usable
  model produces the normal load error when selected, and the previous model
  keeps running.

### Parameters and saved state

- Parameters move to `juce::AudioProcessorValueTreeState`, and the editor uses
  its attachments. Parameter IDs `dryWet` and `bypass` are unchanged, so
  existing automation of those two keeps working.
- `modelSize` is removed. Automation lanes written for it in existing sessions
  become orphaned; it never had an audible effect on its own.
- State is saved as XML with a version attribute, holding the parameter tree,
  the model path and the editor scale.
- **Sessions saved by the current release still load.** The old format is a
  raw stream (`float` mix, `bool` bypass, `string` path, `int` size). If the
  data is not the new XML format it is read with the old layout, the trailing
  size is ignored, and new parameters take their defaults.

### Resizing

The window is resizable from the corner grip with the aspect ratio locked, from
0.75× (390 × 270) to 2× (1040 × 720). The editor lays out its content at the
base size and applies a single scale transform, so every state looks the same
at every size. The scale is saved with the plugin state.

### Code structure

```
vst/plugin/Source/
├── PluginProcessor.{h,cpp}        parameters, state, gain, meter taps, ModelStatus
├── PluginEditor.{h,cpp}           layout, attachments, drag-and-drop, resize
└── ui/
    ├── Theme.h                    colour tokens, metrics, fonts
    ├── LyrebirdLookAndFeel.{h,cpp}  buttons, menus, tooltips, text editors
    ├── Knob.{h,cpp}               rotary slider with label and value text
    ├── PowerButton.{h,cpp}
    ├── LevelMeter.{h,cpp}         meter component
    ├── MeterBallistics.h          attack/release/hold maths, no JUCE dependency
    └── ModelBar.{h,cpp}           previous / name / next / browse and status line
vst/tools/ui_snapshot/             renders the editor to PNG without a host
vst/test/                          adds test_meter_ballistics, test_plugin_processor
```

### Testing

- `MeterBallistics` is plain C++ and gets Catch2 tests alongside the existing
  DSP tests.
- A new JUCE-linked test target, `test_plugin_processor`, links the plugin's
  shared code and covers state round-trip, loading a legacy state blob, size
  detection, the missing-model state, and gain and meter values in
  `processBlock`.
- A small **snapshot tool** creates the processor and editor without a host,
  drives the editor into each state in the table above, and writes one PNG per
  state. CI uploads the PNGs as an artifact. This gives implementers and
  reviewers, human or agent, a way to compare the built UI to the mockups
  without opening a DAW.
- A manual checklist in a real host closes the work (see the validation task).

## Decisions

### 1. Native JUCE components with a custom LookAndFeel

**Decision:** Draw the UI with JUCE components and vector painting.

| Alternative | Why not |
|-------------|---------|
| WebView UI (JUCE 8) | Adds a browser runtime dependency on every platform (WebView2 on Windows, WebKitGTK on Linux), a JS build step, and re-enables `JUCE_WEB_BROWSER`, for a UI with four controls. |
| Bitmap skins (filmstrip knobs, background images) | Does not scale cleanly when the window is resized and adds an asset pipeline. |

### 2. Detect model size from the file and remove the selector and parameter

**Decision:** Size comes from the model file. The selector and the `modelSize`
parameter are removed (maintainer decision on the parameter).

| Alternative | Why not |
|-------------|---------|
| Keep the selector, restyled | Leaves the main usability problem in place. |
| Keep the parameter registered but hidden | Preserves the parameter list for old sessions, but leaves a host-visible control that does nothing. The maintainer chose the cleaner list. |

### 3. Output gain applies to the wet signal only

**Decision:** `outputGain` scales the model's output before the mix, like the
level knob on a pedal.

| Alternative | Why not |
|-------------|---------|
| Apply output gain after the mix | Mix at 0 % would no longer equal bypass, and the bypass ramp would have to cross-fade between two different levels. |

The consequence is that Output has no effect at 0 % mix; the Output knob dims
with the other arcs when the effect is inactive.

### 4. Meters show one bar per side, with ballistics in the UI

**Decision:** One IN and one OUT bar, each the maximum across channels; the
audio thread only publishes block peaks.

| Alternative | Why not |
|-------------|---------|
| Separate left and right bars | The plugin processes each channel with the same model and the same gains; a second bar adds width without telling the user anything new. |
| RMS or LUFS metering | The question the meter answers is "how hard am I driving the model, and am I clipping", which is a peak question. |
| Ballistics on the audio thread | Puts display logic in the real-time path for no benefit. |

### 5. The browser lists a folder; it is not a library

**Decision:** Previous/Next and the name menu operate on the `.json` files next
to the loaded model.

| Alternative | Why not |
|-------------|---------|
| A managed model library with a fixed location | Needs an install location, import flow and migration; users already keep models in folders. |
| Validate every file when listing | Means parsing megabytes of JSON per file each time the list is built. |
| Make model selection a host parameter | Automating a file load is not real-time safe and ties sessions to a folder's sort order. |

### 6. Scale by transform, with a locked aspect ratio

**Decision:** Lay out once at 520 × 360 and scale.

| Alternative | Why not |
|-------------|---------|
| Fully responsive layout | Much more layout and QA work for a UI that has one natural arrangement. |
| Fixed size | Too small on high-resolution displays and rules out a large view. |

### 7. Move to `AudioProcessorValueTreeState` and versioned XML state

**Decision:** As described under *Parameters and saved state*.

| Alternative | Why not |
|-------------|---------|
| Keep raw parameters and extend the binary stream | Each new field needs hand-written compatibility code, and the editor would need a hand-written listener for every control. |

### 8. No bundled typeface

**Decision:** Use JUCE's default sans-serif.

| Alternative | Why not |
|-------------|---------|
| Embed Inter (SIL OFL) as binary data | A consistent look across platforms, at the cost of a binary-data target, a new entry in `DEPENDENCIES.md`, and a larger binary. Easy to add later since fonts are obtained through `Theme.h`. |

## Out of scope

- **Model metadata** such as a display name, author, training sample rate or
  recommended input level. The export format carries only the architecture, so
  the UI shows the file name. A sample-rate mismatch warning depends on this.
  Tracked in issue #40.
- **Whether the reported latency is correct.** The plugin reports the buffer
  length as latency, but the model predicts the output sample at the same
  position as the newest input sample, which suggests the true latency is
  zero. This design keeps today's behaviour and only makes it follow the loaded
  model. Tracked in issue #41.
- **Loading models on a background thread.** Loads stay on the message thread.
- **Presets, A/B compare, undo.**
- **Light theme, user-selectable accent colour.**
- **Standalone app chrome** (the JUCE audio settings window and its input-mute
  banner).
- **Raspberry Pi runner and the Python package.**
- **Signing, packaging and distribution** (issues #25–#30).

## Task breakdown and dependencies

| Issue | Task | Depends on |
|-------|------|-----------|
| Issue #31 | Parameter layout and saved state: move to `AudioProcessorValueTreeState`, add `inputGain` and `outputGain`, remove `modelSize`, versioned XML state with legacy migration, host bypass parameter, `test_plugin_processor` target | — |
| Issue #32 | Model loading: detect size from the file, single parse, safe hand-off, `ModelStatus` with change notification, missing-model state, latency follows the model | Issue #31 |
| Issue #33 | Audio path: smoothed input and output gain, IN and OUT peak taps | Issue #31 |
| Issue #34 | Theme, LookAndFeel and widgets: `Theme.h`, `LyrebirdLookAndFeel`, `Knob`, `PowerButton`, `LevelMeter`, `MeterBallistics` with tests | — |
| Issue #35 | Headless UI snapshot tool and CI artifact | — |
| Issue #36 | Editor rebuild: layout, parameter-bound controls, meters, tooltips, resizing | Issues #31, #33, #34 |
| Issue #37 | Model bar: browse with remembered folder, drag-and-drop, Previous/Next and name menu, status line states | Issues #32, #36 |
| Issue #38 | End-to-end validation in a host, legacy-session check, `vst/README.md` update with screenshots | All of the above |

Issues #31, #34 and #35 can start immediately and in parallel. Issues #32
and #33 both follow issue #31 and touch different parts of
`PluginProcessor.cpp` (`loadModel` and `processBlock`), so they can also run in
parallel.

## Validation (Issue #38)

### Snapshot tool comparison

The CI `vst-ui-snapshots` job (`.github/workflows/pr-checks.yml`) builds the
snapshot tool and renders all UI states to PNG on every PR. The PNGs are
uploaded as an artifact named `ui-snapshots` and can be compared directly
against the SVG mockups in `docs/design/user-interface-refresh/`.

The snapshot tool covers eight states:

| File | Corresponds to |
|------|----------------|
| `no_model_loaded.png` | Empty mockup |
| `missing.png` | Missing mockup |
| `model_loaded.png` | Loaded mockup |
| `bypassed.png` | Bypassed mockup |
| `load_error.png` | Load error mockup |
| `drag_over.png` | Drag-over mockup |
| `scale_0_75x.png` | Loaded at 0.75× (390 × 270) |
| `scale_2x.png` | Loaded at 2× (1040 × 720) |

The two scale snapshots are not in the original six-state mockup table; they
provide additional coverage of the resize behaviour and are not deviations from
the design.

### Agreed deviations from the mockups

No functional deviations were agreed. The following minor implementation
details differ from what the SVG mockups imply but are consistent with the
design text:

- **Error dismiss button position.** The `×` dismiss button sits inside the
  status line row to the right of the error text. The error mockup does not
  show this button explicitly (the status bar is too narrow to annotate), but
  the design text states the error clears "when dismissed", which implies a
  dismiss control. No change required.

- **Knob arc for Output at 0 % Mix.** The design notes (Decision 3) that
  Output has no audible effect at 0 % Mix and that the Output knob arc dims
  with the other arcs when the effect is inactive. The implementation dims all
  three arcs together (bypass or no model), not specifically at Mix = 0.
  Dimming at Mix = 0 would require additional logic for limited benefit; the
  design text accepts this.

### DAW validation (requires human)

The following checks require a person with a host (DAW or Standalone app).
The `human-required` label was applied when the automated part was complete.

- Load Small, Medium and Large models without choosing a size.
- Previous/Next, name menu, drag-and-drop, Browse opening in the remembered folder.
- Automate Input, Mix, Output and bypass from the host and watch the controls follow; the host's own bypass button works.
- Meters respond; clip indicators latch and clear.
- Resize, save, reopen: size and all settings are restored.
- Open a session saved with the current release: mix, bypass and model are restored.
- Move a model file, reopen the session: Missing state appears, **Locate…** recovers it, and saving before locating does not lose the path.
- Rapid Previous/Next while audio plays: no crash, no stuck audio.
- Standalone app: same checks for layout and controls.
