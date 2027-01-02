# Agent Manifest

This document serves as the primary specification for the AI agent to implement the MusicVisVibeCode project.

## Agent Notes
- Always rebuild on code updates.
- Always invoke CMake by full path: `"C:\Program Files\CMake\bin\cmake.exe"` (v4.2.1 here). Never run a bare `cmake`: `C:\Strawberry\c\bin` comes first on this machine's PATH and contains Strawberry Perl's own, older CMake (3.29.2), so a bare `cmake` resolves to that one. Strawberry's `g++` and `mingw32-make` are the expected MinGW toolchain here (they are what `build/CMakeCache.txt` records) - only Strawberry's CMake is off limits.
- Always sync from updated `Readme.md` files to `Manifest.md` files in same directory.
- `Readme.md` files belong to the human: plain simple English, high level. Technical detail goes in `Manifest.md`.
- Test every build: run visualizations by name with `--vis <name> --timeout <sec>` (see `--help`) and check the app does not crash.

## Project Overview
A music visualization application using C++, WASAPI for audio capture, and DirectX for rendering.

## Technology Stack
- **Language**: C++17
- **Audio Capture**: Windows Audio Session API (WASAPI), loopback
- **Graphics**: DirectX 11
- **Build System**: CMake with MinGW

## Architecture

### 1. Audio Analyzing Engine
**Responsibility**: Capture system audio, process FFT, and expose data to visualizations.
Both channels are analyzed separately into log spaced buckets. There is no mono data.

- `bool playing`: True while sound is arriving. False when WASAPI reports a packet as `AUDCLNT_BUFFERFLAGS_SILENT`, and after 0.2s without sound (see Silence below).
- `float Scale`: the auto gain **multiplier** currently applied to `VolumeAdjusted` (`1 / peak`, at most 1.5). Shown on the Info overlay.
- `float Loudness`: how loud the sound is in dB, A-weighted, averaged over both channels, **without** auto gain. -120 when silent. For visualizations that need real loudness.
- `ChannelSpectrum Left, Right`: each holds 256 buckets from low to high, all 0-1:

| Field | Meaning |
| --- | --- |
| `VolumeAdjusted` | Auto gain applied: quiet songs are turned up |
| `AsHeard` | A-weighted (how ears hear each pitch), then auto gain |
| `TrebleLifted` | +3 dB per octave so music looks even, then auto gain |
| `VolumeAdjustedRecentPeak`, `AsHeardRecentPeak`, `TrebleLiftedRecentPeak` | Highest of the last 6 readings of the field above |

`AsHeard` and `TrebleLifted` exist side by side so they can be compared by eye and ear in LineFader (`W`). Once one is chosen, the other is removed. No history of past frames is kept; a visualization that needs one keeps its own.

**Analysis** (`src/audio/StereoAnalyzer.{h,cpp}`):
- FFT of 2048 samples per channel, a new result every quarter window (512 samples, about 94 Hz at 48 kHz). Above about 51 kHz the window doubles until bins are at most 25 Hz wide.
- DC removed, Hann window. Magnitudes are scaled to match a 512 point FFT, then square rooted.
- 256 buckets spaced logarithmically from 40 Hz to 18 kHz. A bucket takes the interpolated value at its centre frequency, or any higher bin that falls inside it. Buckets above half the sample rate are 0.
- Weighting is applied per bucket to the magnitude (before the square root). `TrebleLifted` is unity at 1 kHz.
- `Loudness` is `10 * log10` of the A-weighted power summed over all bins, averaged over the two channels.
- Downmix: front left is Left and front right is Right. Mono devices feed both. On surround devices the centre, LFE and rear centre go to both sides and the side / rear speakers to their own side, all at 0.707.
- Left and Right **share one gain** per field, so the balance between them survives. Each of the three fields has its own gain.

**Silence**: after 0.2s with no sound (loopback capture stops delivering packets when nothing plays) the engine sets `playing` to false, `Loudness` to -120 and zeroes `Left` and `Right`. Visualizations do not need their own stale data checks.

**Auto gain** (`TrackPeak` in `src/audio/StereoAnalyzer.h`):
- `peak = max(peak * e^(-0.10 * deltaTime), loudest value this frame, 0.667)` and the gain is `1 / peak`.
- **Louder**: the peak jumps up at once.
- **Quieter**: the peak drifts down by about 10% per second. Values are square roots, so the gain climbs about 1.7 dB per second: a passage 12 dB quieter takes about 7 seconds to reach full height.
- **Limit**: the peak never drops below `0.667`, so the gain never exceeds 1.5. There is no lower limit on the gain.
- `tests/StereoAnalyzerTest.cpp` checks the analysis, `tests/ScalingTest.cpp` models the auto gain.

**Threading**: The capture thread updates `AudioData` under a mutex; `GetData()` returns a copy taken under that lock. `Initialize()` waits for the capture thread's WASAPI setup and returns false if it failed.

**Not handled yet**: the engine stays on the output device it started with (switching to headphones needs a restart).

### 2. Visualization Interface
Visualizations consume the data provided by the Audio Engine. Each has its own spec in `Manifest/Visualizations/<name>/Manifest.md`:

| Number key | Name | CLI | Spec |
| --- | --- | --- | --- |
| 1 | LineFader | `linefader` / `lf` | `Visualizations/LineFader` |
| 2 | Spectrum | `spectrum` | `Visualizations/Spectrum` |
| 3 | Circle | `circle` | `Visualizations/Circle` |
| 4 | OutRun | `outrun` / `or` | `Visualizations/OutRun` |
| 5 | LineRacer | `lineracer` / `lr` | `Visualizations/LineRacer` |

The original 16 bar Spectrum was removed; the 28 bar Spectrum2 took its name. Configs from before then are converted on load.

All visualization options are saved to the user's config file.

#### Backgrounds
- The config remembers the image (by file name) and whether the background is on.
- At startup the saved image is loaded. If none is saved, a random one is picked and the background turned on. If the saved file is gone, a random one is picked and the on / off state is kept.
- The visualization draws over the background.
- Image should be smoothly zoomed to fill screen (cover mode), no black bars.
- Do not stretch; scale and crop as necessary.
- The build copies `Backgrounds/` next to the executable (POST_BUILD step in `CMakeLists.txt`). The folder is looked up relative to the working directory, so run the exe from the repo root or from `build/`.

#### Color Gradients

A global `gradients.json` that any visualization can use, so colors can be tweaked without recompiling.  LineFader, Spectrum and Circle use it (`G` cycles the gradient in all three; LineFader keeps `Plain White` as its first entry, Spectrum its built-in `LED Meter`, and Circle its built-in `Rainbow` cycle).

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
      { "name": "Fire", "peakColor": "#FFF3B0", "colors": ["#3D0000", "#B71C1C", "#FF5722"] },
      { "name": "Plasma", "loop": false, "colors": ["#0D0887", "#CC4778", "#F0F921"] }
    ]
  }
  ```
  - Each gradient has a `name` and a `colors` list. Colors must be `#RRGGBB` (case-insensitive); anything else fails validation. Unknown keys are ignored.
  - `peakColor` (optional, `#RRGGBB`): the color of Spectrum's falling peak with this gradient. Without it the peak is red.
  - `loop` (optional, `true` / `false`, default `true`): whether the gradient returns to its first color. It only affects drawing a gradient **across** something (a Spectrum bar, a LineFader line):
    - `true`: if the last color is not the same as the first, the first color is added to the end, so both ends match.
    - `false`: it runs from the first color to the last, exactly as written.
  - Colors that **cycle over time** (LineFader Solid Colour Cycle, Circle) always blend from the last color back to the first, whatever `loop` says, so they never snap.
  - A wrong type or bad color code in `peakColor` or `loop` fails validation like any other bad value.
  - Colors blend linearly in RGB.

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
- `1`-`5`: Jump to visualization 1-5, only if it is enabled. With the Disable menu open, the same key toggles that visualization. Keys `0` and `6`-`9` have no binding (only 5 visualizations exist).
- `ESC`: Quit application.

`F10` has no binding and must do nothing: `Renderer::WindowProc` swallows `WM_SYSKEYDOWN` for `VK_F10` and any `WM_SYSCOMMAND` with `SC_KEYMENU`, because leaving them to `DefWindowProc` enters Windows' menu-activation modal loop - the loop stops returning to `Renderer::Run`, so the frame stops updating and the visualization looks paused until F10/ESC is pressed again. `CTRL+D` is the only chord: it needs `GetKeyState(VK_CONTROL)` to be down and is the only destructive action, so it is kept off a bare F-key.


## OSD (On-Screen Display)
- **Position**: Top Right.
- **Help Menu**: Displays the global keyboard shortcuts, then a blank line and `Current Vis (<Name>):` followed by the visualization's keys from `BaseVisualization::GetHelpText()`.
- **Info Overlay**: Displays the current visualization name and index (e.g. `LineFader (2/6)`), FPS, Audio Scale and Playing state, then the current visualization's settings and keys.
- **Menu Style** (Help, Info and Disable menu): The clock's look - bold Consolas, white text at 80% opacity with the soft blurred black halo, no background box. Drawn at 1:1 screen pixels, flush with the top right corner, through the clock's alpha shader.
  - **Font**: 75% of the clock font, i.e. 3/4 of 1/16 of screen height (about 1/21.3).
  - **Alignment**: The text block hangs from the top right corner but its lines are left aligned, so the key column lines up.
  - **Text fitting**: if the text would be taller or wider than the screen the font shrinks instead of clipping (down to 10px).
  - **Refresh**: the text texture is rebuilt when the text changes, rate limited to 10 Hz so the live Info values don't re-render every frame.
- **Clock**: Digital style clock.
  - **Font**: Large (1/16 of screen height), bold Consolas.
  - **Text**: White at 60% opacity, so the visualization shows through the characters.
  - **Alignment**: Right aligned.
  - **Halo**: Soft blurred see-through black glow around each character. No background box.
  - **Format**:
    ```
    HH:MM:SS
    DD/MM/YYYY
    Day Of Week
    ```
  - **Note**: the clock and the menu overlays share the same glow texture routine and the real-alpha shader, but each keeps its own texture (the clock's rebuilds when the seconds change, the menu one when its text changes).
- **Behavior**: Help, Info, and Clock are mutually exclusive. The clock is hidden while Help, Info or the disable menu is open and returns when they close.

## Display
Single resizable window, starting on the first available display.
