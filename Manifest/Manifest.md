# Agent Manifest

This document serves as the primary specification for the AI agent to implement the MusicVisVibeCode project.

## Agent Notes
- Always rebuild on code updates.
- Always use CMake found here: `"C:\Program Files\CMake\bin;"`
- Always sync from updated `Readme.md` files to `Manifest.md` files in same directory.

## Project Overview
A music visualization application using C++, WASAPI for audio capture, and DirectX for rendering.

## Technology Stack
- **Language**: C++
- **Audio Capture**: Windows Audio Session API (WASAPI)
- **Graphics**: DirectX (Version 11 or 12 recommended)
- **Build System**: CMake (Recommended for VS Code integration)

## Architecture

### 1. Audio Analyzing Engine
**Responsibility**: Capture system audio, process FFT, and expose data to visualizations.
**Performance**: Sample audio at 60Hz.

**Data Structure**:
The engine must expose a struct/class with the following accessible data:

- `bool playing`: True while the most recent captured audio packet contained sound, False when WASAPI reports that packet as `AUDCLNT_BUFFERFLAGS_SILENT`. There is no hold timer: when nothing is playing, loopback capture stops delivering packets, so `playing` (and the spectrum) simply keep their last values. Visualizations that need "no audio" handling must detect stale data themselves (see OutRun).
- `float Spectrum[256]`: Current spectrum values — `sqrt(|FFT bin|)` from a 512-point Hann-windowed, DC-removed FFT. Not clamped; raw values can exceed 1.0 (the AGC multiplier is what brings the loudest bin to 1.0).
- `float History[60][256]`: Circular buffer of last 60 spectrum frames.
  - `History[0]` is the most recent.
  - `History[59]` is the oldest.
  - Implementation should use an index offset rather than shifting array values.
- `float Scale`: Normalization **multiplier** (not a ceiling): `Scale = 1.0 / peak`, where `peak` is the tracked AGC peak. Capped at 1.5 (see Scaling Logic below); no lower bound.
- `float SpectrumNormalized[256]`: `Spectrum` values normalized by `Scale`.
- `float HistoryNormalized[60][256]`: `History` values normalized by `Scale`.
- `float SpectrumHighestSample[256]`: For each frequency bin, the maximum value from the last 6 frames of `HistoryNormalized`.

**Scaling Logic (AGC)** — as implemented in `src/audio/AudioEngine.cpp` (`PerformFFT`):
- The engine tracks a **peak** (`peak = 1 / Scale`, recovered from `Scale` each frame) and exposes its reciprocal as `Scale`. Normalization is `SpectrumNormalized = clamp(Spectrum * Scale, 0, 1)`.
- **Expansion (Immediate)**: If the frame's maximum raw `Spectrum` value exceeds `peak`, `peak` snaps to that value immediately.
- **Contraction (Gradual)**: Otherwise `peak -= peak * 0.50 * deltaTime` — 50% per second, i.e. an exponential decay with a roughly 2 second time constant. `deltaTime` is measured between FFT frames.
- **Ceiling**: `peak` is clamped to a minimum of `0.667`, so `Scale <= 1.5`. There is no `MIN_SCALE` floor in the current code: for loud input `Scale` approaches 0.
- **Note**: `Scale` is a **multiplier** (`Raw * Scale`), not the "Ceiling / Max Value" with `Raw / Scale` normalization described in older notes. `tests/ScalingTest.cpp` models the same multiplier logic.

### 2. Visualization Interface
Visualizations should consume the data structure provided by the Audio Engine.

#### Visualization: Spectrum
See `Manifest/Visualizations/Spectrum/Manifest.md` for detailed specifications.

#### Backgrounds
- Select randomly 1 picture from `Backgrounds/` folder.
- Image should be smoothly zoomed to fill screen (cover mode), no black bars.
- Do not stretch; scale and crop as necessary.

## Controls (Global)
- `H`: Toggle Help Menu (Hides Info/Clock if shown).
- `I`: Toggle Info Overlay (Hides Help/Clock if shown).
- `C`: Toggle Clock (Hides Help/Info if shown).
- `N`: Toggle between Normalized and Raw values (todo remove).
- `F`: Toggle Fullscreen.
- `R`: Select Random Visualization.
- `B`: Change Background Randomly (ensure new image, do not toggle off).
- `[`: Previous Background (wrap around).
- `]`: Next Background (wrap around).
- `Left Arrow`: Previous Visualization.
- `Right Arrow`: Next Visualization.
- `1-0`: Select Visualization 1-10.
- `ESC`: Quit application.

## OSD (On-Screen Display)
- **Position**: Top Right.
- **Style**: Slightly tinted transparent box behind text for readability.
- **Help Menu**: Displays list of keyboard shortcuts.
- **Info Overlay**: Displays debug info (FPS, Decay Rate, Audio Scale, Playing Status, Current Vis Name).
- **Clock**: Digital style clock.
  - **Font**: Large (1/16 of screen height), bold Consolas.
  - **Text**: White at 70% opacity, so the visualization shows through the characters.
  - **Alignment**: Right aligned.
  - **Halo**: Soft blurred see-through black glow around each character. No background box.
  - **Format**:
    ```
    HH:MM:SS
    DD/MM/YYYY
    Day Of Week
    ```
  - **Note**: Clock has its own texture and shader, not shared with Info and Help OSD.
- **Behavior**: Help, Info, and Clock are mutually exclusive. The clock is hidden while Help, Info or the disable menu is open and returns when they close.

## Startup Behavior
- Always load a random background if available.

## Implementation Plan
1.  **Setup**: Initialize C++ project with CMake and dependencies.
2.  **Audio Engine**: Implement WASAPI capture and FFT processing.
3.  **Rendering**: Setup DirectX window and render loop.
4.  **Data Binding**: Connect Audio Engine data to Rendering engine.
5.  **Spectrum Vis**: Implement the specific rendering logic for the Spectrum visualization.
