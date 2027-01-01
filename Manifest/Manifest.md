# Agent Manifest

This document serves as the primary specification for the AI agent to implement the MusicVisVibeCode project.

## Agent Notes
- Always rebuild on code updates.
- Always invoke CMake by full path: `"C:\Program Files\CMake\bin\cmake.exe"` (v4.2.1 here). Never run a bare `cmake`: `C:\Strawberry\c\bin` comes first on this machine's PATH and contains Strawberry Perl's own, older CMake (3.29.2), so a bare `cmake` resolves to that one. Strawberry's `g++` and `mingw32-make` are the expected MinGW toolchain here (they are what `build/CMakeCache.txt` records) - only Strawberry's CMake is off limits.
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
**Performance**: One FFT per 512 captured samples (about 94 Hz at 48 kHz).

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

**Threading**: The capture thread updates `AudioData` under a mutex; `GetData()` returns a copy taken under that lock. `Initialize()` waits for the capture thread's WASAPI setup and returns false if it failed.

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

#### Visualization: LineRacer
Side-scrolling physics buggy on loudness hills (`lineracer` / `lr`, number key 6). See `Manifest/Visualizations/LineRacer/Manifest.md`.

#### Backgrounds
- Select randomly 1 picture from `Backgrounds/` folder.
- Image should be smoothly zoomed to fill screen (cover mode), no black bars.
- Do not stretch; scale and crop as necessary.
- The build copies `Backgrounds/` next to the executable (POST_BUILD step in `CMakeLists.txt`). The folder is looked up relative to the working directory, so run the exe from the repo root or from `build/`.

#### Color Gradients

A global `gradients.json` that any visualization can use, so colors can be tweaked without recompiling. LineFader and Circle use it (`G` cycles the gradient in both; LineFader keeps `Plain White` as its first entry, Circle keeps its built-in `Rainbow` cycle).

- **Default**: `gradients.json` in the app directory (next to the exe). The build copies the repo root file there (POST_BUILD step in `CMakeLists.txt`, same as `Backgrounds`). Lookup order: exe directory, then the working directory.
- **User copy**: `%USERPROFILE%\.musicvibecode\gradients.json`, next to `config.txt`. This is the file users edit - VS Code shows its color picker for the hex color codes.
- **Startup load** (once, at startup):
  1. Parse and validate the user copy.
  2. If the user copy is missing or invalid (broken JSON, missing `gradients`, empty list, missing or empty `name`, bad color code), print a blunt warning that says exactly what is wrong, then validate the app default and copy it over the user copy (overwriting the broken file) and load that.
  3. If the app default is also missing or invalid, print a blunt warning and use a single built-in gradient defined in code (`Default`, `#FFFFFF`, `#FFFFFF`). A bad file never crashes the app.
- **Format**:
  ```json
  {
    "gradients": [
      { "name": "Fire", "colors": ["#3D0000", "#B71C1C", "#FF5722"] }
    ]
  }
  ```
  - Each gradient has a `name` and a `colors` list. Colors must be `#RRGGBB` (case-insensitive); anything else fails validation. Unknown keys are ignored.
  - Colors blend linearly in RGB. If the last color is not the same as the first, the first color is appended when loading, so the gradient loops smoothly back to the start instead of snapping.

## Controls (Global)

Bindings as implemented in `Renderer::HandleInput` and shown in the in-game menus:

- `F1`: Toggle Help overlay. Opening it closes Info and the Disable menu (the clock hides itself while Help is open).
- `F2`: Toggle Info overlay. Opening it closes Help and the Disable menu.
- `F3`: Toggle Clock. Turning it on closes Help, Info and the Disable menu.
- `F4`: Toggle the Disable menu. It lists every visualization as `N: Name [ENABLED|DISABLED]`; number keys toggle enabled/disabled; `F4` again closes it. While it is open, Left/Right/F5 do nothing and the clock is hidden.
- `F5`: Select a random enabled visualization (does nothing while the Disable menu is open).
- `F6`: Toggle the Background on/off (never changes which image is loaded).
- `F7`: Previous Background (wraps around; turns the Background on).
- `F8`: Next Background (wraps around; turns the Background on).
- `F9`: Load a random background (always a new one; turns the Background on).
- `F11`: Toggle Fullscreen.
- `F12`: Screenshot of the current frame copied to the clipboard. Captures the back buffer exactly as rendered (background, visualization, clock/Help/Info/Disable menu) as a 32bpp bottom-up `CF_DIB` bitmap, so it pastes into Discord, Paint, Word, etc. No file is written.
- `CTRL+D`: Reset all settings to defaults (main config and every visualization). Closes Help, Info, the Disable menu and turns the Clock off.
- `Left Arrow`: Previous enabled visualization (wraps around).
- `Right Arrow`: Next enabled visualization (wraps around).
- `1`-`6`: Jump to visualization 1-6, only if it is enabled. With the Disable menu open, the same key toggles that visualization. Keys `0` and `7`-`9` have no binding (only 6 visualizations exist).
- `ESC`: Quit application.

`F10` has no binding and must do nothing: `Renderer::WindowProc` swallows `WM_SYSKEYDOWN` for `VK_F10` and any `WM_SYSCOMMAND` with `SC_KEYMENU`, because leaving them to `DefWindowProc` enters Windows' menu-activation modal loop - the loop stops returning to `Renderer::Run`, so the frame stops updating and the visualization looks paused until F10/ESC is pressed again. `CTRL+D` is the only chord: it needs `GetKeyState(VK_CONTROL)` to be down and is the only destructive action, so it is kept off a bare F-key.

There is no `N` key: normalized vs raw is not toggleable, `useNormalized` is read from the config file only.

## OSD (On-Screen Display)
- **Position**: Top Right.
- **Help Menu**: Displays the global keyboard shortcuts, then a blank line and `Current Vis (<Name>):` followed by the visualization's keys from `BaseVisualization::GetHelpText()`.
- **Info Overlay**: Displays the current visualization name, FPS, Audio Scale and Playing state, then the current visualization's settings and keys.
- **Help/Info Style**: The clock's look - bold Consolas, white text at 70% opacity with the soft blurred black halo, no background box. Drawn at 1:1 screen pixels, flush with the top right corner, through the clock's alpha shader.
  - **Font**: 75% of the clock font, i.e. 3/4 of 1/16 of screen height (about 1/21.3).
  - **Alignment**: The text block hangs from the top right corner but its lines are left aligned, so the key column lines up.
  - **Text fitting**: if the text would be taller or wider than the screen the font shrinks instead of clipping (down to 10px).
  - **Refresh**: the text texture is rebuilt when the text changes, rate limited to 10 Hz so the live Info values don't re-render every frame.
- **Disable menu**: still uses the tinted transparent box behind the text (48px Comic Sans MS, shrinking to fit the 1024px texture, floor 16px).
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
  - **Note**: the clock and the Help/Info overlays share the same glow texture routine and the real-alpha shader, but each keeps its own texture (the clock's rebuilds when the seconds change, the Help/Info one when its text changes).
- **Behavior**: Help, Info, and Clock are mutually exclusive. The clock is hidden while Help, Info or the disable menu is open and returns when they close.

## Startup Behavior
- Always load a random background if available.

## Implementation Plan
1.  **Setup**: Initialize C++ project with CMake and dependencies.
2.  **Audio Engine**: Implement WASAPI capture and FFT processing.
3.  **Rendering**: Setup DirectX window and render loop.
4.  **Data Binding**: Connect Audio Engine data to Rendering engine.
5.  **Spectrum Vis**: Implement the specific rendering logic for the Spectrum visualization.
