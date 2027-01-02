# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

MusicVisVibeCode is a real-time music visualization application built with C++, using WASAPI for audio capture and DirectX 11 for rendering. The project is designed for "vibe coding" with AI agents - see `Manifest/` directory for detailed specifications.

## Build System

This project uses CMake with MinGW on Windows.

**CRITICAL**: Always invoke CMake by its full path, `C:\Program Files\CMake\bin\cmake.exe` (v4.2.1). Never run a bare `cmake`: `C:\Strawberry\c\bin` comes before `C:\Program Files\CMake\bin` on this machine's PATH and contains Strawberry Perl's own, older CMake (3.29.2), so a bare `cmake` picks that one up. Strawberry's `g++` and `mingw32-make` are the MinGW toolchain this project builds with (recorded in `build/CMakeCache.txt`) - only Strawberry's CMake is banned.

### Build Commands

```bash
# Kill existing process if running (prevents file lock errors)
taskkill /F /IM MusicVisVibeCode.exe 2>/dev/null || true

# Clean build (recommended after code changes)
rm -rf build && mkdir build && cd build
"C:\Program Files\CMake\bin\cmake.exe" -G "MinGW Makefiles" ..
mingw32-make

# Incremental build (faster when only source files changed)
cd build
mingw32-make

# Sync executable to root (for GitHub publishing)
cp ./build/MusicVisVibeCode.exe ./MusicVisVibeCode.exe
```

**Always rebuild after code updates** - the Manifest files explicitly require this.

**Note**: Use `taskkill` before rebuilding to ensure the executable isn't locked by a running process.

**Backgrounds**: the build copies `Backgrounds/` next to the executable (POST_BUILD step in `CMakeLists.txt`). The app scans for `Backgrounds` relative to its working directory, so the bundled images are found when the exe is run from the repo root or from `build/`.

### Testing

Test builds using CLI arguments to verify the executable doesn't crash:

```bash
# Test specific visualization with timeout
./MusicVisVibeCode.exe --vis <name> --timeout 5

# Test with snapshot for visual debugging (saves snapshot.png after 2 seconds)
./MusicVisVibeCode.exe --vis outrun --snapshot 2 --timeout 5

# Available visualizations
./MusicVisVibeCode.exe --vis spectrum --timeout 5
./MusicVisVibeCode.exe --vis linefader --timeout 5
./MusicVisVibeCode.exe --vis spectrum2 --timeout 5
./MusicVisVibeCode.exe --vis circle --timeout 5
./MusicVisVibeCode.exe --vis outrun --timeout 5
./MusicVisVibeCode.exe --vis lineracer --timeout 5

# Get help
./MusicVisVibeCode.exe --help
```

**IMPORTANT**: When testing new visualizations, use the visualization NAME (e.g., "linefader") not its number. Always include the `--timeout` option.

Audio analysis has standalone tests (run from the repo root, each prints its results):

```bash
g++ -std=c++17 tests/StereoAnalyzerTest.cpp src/audio/StereoAnalyzer.cpp -o StereoAnalyzerTest.exe
g++ -std=c++17 tests/ScalingTest.cpp -o ScalingTest.exe
```

**Snapshot Feature**: Use `--snapshot <seconds>` to automatically save a PNG screenshot after N seconds. This is useful for debugging visual updates without manually taking screenshots. The snapshot time should be shorter than the timeout value.

## Architecture

### Three-Layer Architecture

1. **Audio Engine** (`src/audio/AudioEngine.{h,cpp}`)
   - Captures system audio via WASAPI
   - Performs FFT analysis at 60Hz
   - Exposes `AudioData` struct with spectrum data
   - Runs on separate thread

2. **Renderer** (`src/rendering/Renderer.{h,cpp}`)
   - DirectX 11 window management and render loop
   - Background image loading (GDI+)
   - OSD rendering (help, info, clock)
   - Input handling and visualization switching
   - Config persistence

3. **Visualizations** (`src/visualizations/`)
   - Inherit from `BaseVisualization`
   - Self-contained rendering logic
   - Per-visualization settings and controls
   - Each has corresponding spec in `Manifest/Visualizations/<name>/`

### AudioData Structure

The `AudioData` struct is the contract between audio engine and visualizations:

- `bool playing` - True while sound is arriving. False on a silent packet, and after 0.2s with no sound, when the engine also zeroes every spectrum array (visualizations need no stale data checks of their own)
- `float Spectrum[256]` - Raw spectrum values, `sqrt(|FFT bin|)` - NOT clamped to 0-1
- `float History[60][256]` - Circular buffer of last 60 frames
- `float Scale` - Normalization **multiplier** (not a ceiling): `Scale = 1.0 / peak`
- `float SpectrumNormalized[256]` - `Spectrum * Scale` clamped to 1.0
- `float HistoryNormalized[60][256]` - `SpectrumNormalized` written into the circular buffer
- `float SpectrumHighestSample[256]` - Max of last 6 frames per bin
- `ChannelSpectrum Left, Right` - Stereo data: 256 log spaced buckets (40 Hz - 18 kHz), all 0-1, as `VolumeAdjusted`, `AsHeard` (A-weighted) and `TrebleLifted`, each with a `...RecentPeak`

**Key Detail**: `History` is a circular buffer using `historyIndex` offset - values are NOT shifted.

**Mono vs stereo**: LineFader, Spectrum2 and OutRun read `Left` / `Right`; the others read the mono fields. Visualizations move to stereo one at a time, then the mono fields go. Stereo analysis lives in `src/audio/StereoAnalyzer.{h,cpp}` (2048 sample FFT, no WASAPI dependency).

**AGC (Automatic Gain Control)** (`TrackPeak` in `StereoAnalyzer.h`):
- `peak = max(peak * e^(-0.10 * dt), frame max, 0.667)`, gain = `1 / peak`
- The peak jumps up at once and drifts down about 10% a second; the gain never exceeds 1.5
- Left and Right share one gain per field so their balance survives

**Threading**: the capture thread updates `AudioData` under a mutex; `GetData()` returns a mutex-protected copy (snapshot). `Initialize()` waits for the capture thread's WASAPI setup and returns false if it fails.

### Config System

`Config` class (`src/Config.{h,cpp}`) persists settings to `~/.musicvibecode/config.txt`:
- Main application state (fullscreen, background, current vis)
- Per-visualization settings
- Enabled/disabled visualizations
- Auto-saves when dirty after delay

## Adding New Visualizations

1. Create directory in `Manifest/Visualizations/<name>/` with `Readme.md` and `Manifest.md`
2. Implement `src/visualizations/<Name>Vis.{h,cpp}` inheriting from `BaseVisualization`
3. Add to `Renderer.h` enum and `m_visualizations` array
4. Update `main.cpp` CLI parser with visualization name/aliases
5. Register in `Renderer.cpp` initialization
6. Add config fields to `Config.h` if needed
7. Test with `--vis <name> --timeout 5`

## Manifest System

The `Manifest/` directory contains specification files used to guide AI agents:

- `Manifest/Readme.md` - Human-written high-level notes
- `Manifest/Manifest.md` - Agent-derived detailed specifications
- `Manifest/Visualizations/<name>/Readme.md` - Per-vis human notes
- `Manifest/Visualizations/<name>/Manifest.md` - Per-vis agent specs

**Agent Workflow**: Read `Readme.md` files → Sync changes to `Manifest.md` files → Implement code.

## Key Controls

Global (defined in `Manifest/Manifest.md`):
- `F1` - Toggle help overlay
- `F2` - Toggle info overlay (vis name, FPS, scale, playing + vis settings)
- `F3` - Toggle clock
- `F4` - Toggle disable menu (number keys toggle a vis on/off, `F4` closes)
- `F5` - Random enabled visualization
- `F6` - Toggle background on/off
- `F7` / `F8` - Previous/next background
- `F9` - Random background (from `Backgrounds/`)
- `F11` - Toggle fullscreen
- `F12` - Screenshot of the current frame copied to the clipboard
- `CTRL+D` - Reset all settings to defaults
- `Left` / `Right` - Previous/next enabled visualization
- `1-6` - Select visualization 1-6 (only if enabled)
- `ESC` - Quit

`F10` is unbound and swallowed (`WM_SYSKEYDOWN`/`VK_F10` and `WM_SYSCOMMAND`/`SC_KEYMENU` are dropped in `Renderer::WindowProc`) so it never reaches `DefWindowProc`: Windows' menu-activation modal loop blocks the render loop and makes the vis look paused. Main controls are all F-keys plus a single `CTRL+D` chord, so they never collide with the letter/punctuation visualization keys.

Each visualization can define additional controls shown in help overlay.

## DirectX Resources

The renderer manages shared DirectX resources:
- `m_device`, `m_context` - D3D11 device and context
- `m_vertexShader`, `m_pixelShader` - Shared shaders
- `m_inputLayout` - Vertex input layout
- `m_vertexBuffer` - Dynamic vertex buffer (updated per-frame by visualizations)

Visualizations receive these resources in their `Update()` method and write vertices to the shared buffer.

## Background Images

- Loaded from `Backgrounds/` directory (copied next to the exe by the build; resolved relative to the working directory)
- Scaled to cover screen (cropped, not stretched)
- The saved image (by file name) and the on/off state are restored on startup; a random one is picked if none is saved or the file is gone
- Managed by `Renderer` using GDI+ for image loading

## OSD (On-Screen Display)

Three mutually exclusive overlays (Help, Info, Clock), plus the disable menu:
- Positioned top-right
- All share one look: text with a soft black halo, no box. Menus are 80% opaque, the clock 60% with a larger font
- The clock has its own texture and is hidden while another overlay is open

## Important Notes

- Always prefix Bash commands with quotes for paths containing spaces
- The executable is in both root and `build/` after compilation
- Use visualization names (not numbers) in CLI and code references
- Circular buffers use index offsets, not array shifting
- Config auto-saves but can be manually triggered
