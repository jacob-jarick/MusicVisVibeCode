# MusicVisVibeCode - Flattened Project Document

> **What this file is**: a single flattened roll-up of every markdown document in this repository, written so the whole project can be pasted into one web chat (Gemini, ChatGPT, Claude, etc.) as context.
>
> **What this file is not**: it is not a source of truth and it is not part of the `Manifest/` system. The authoritative documents are the originals listed below. Nothing under `Manifest/` was modified to produce this file.
>
> **Sources flattened** (all `.md` files in the repo at time of writing):
>
> | File | Role | Size |
> | --- | --- | --- |
> | `Readme.md` (root) | Human overview + rules about Readme vs Manifest | 1.1 KB |
> | `CLAUDE.md` (root) | Agent onboarding: build, test, architecture, resources | 9.3 KB |
> | `Manifest/Readme.md` | Human notes for the whole project (source of the global spec) | 8.1 KB |
> | `Manifest/Manifest.md` | Agent-derived global technical specification | 12.5 KB |
> | `Manifest/Visualizations/LineFader/Readme.md` | Human notes, LineFader | 1.9 KB |
> | `Manifest/Visualizations/LineFader/Manifest.md` | Agent spec, LineFader | 7.0 KB |
> | `Manifest/Visualizations/Spectrum/Readme.md` | Human notes, Spectrum | 1.7 KB |
> | `Manifest/Visualizations/Spectrum/Manifest.md` | Agent spec, Spectrum | 5.0 KB |
> | `Manifest/Visualizations/Circle/Readme.md` | Human notes, Circle | 3.2 KB |
> | `Manifest/Visualizations/Circle/Manifest.md` | Agent spec, Circle | 6.1 KB |
> | `Manifest/Visualizations/OutRun/Readme.md` | Human notes, OutRun | 2.2 KB |
> | `Manifest/Visualizations/OutRun/Manifest.md` | Agent spec, OutRun | 3.0 KB |
> | `Manifest/Visualizations/LineRacer/Readme.md` | Human notes, LineRacer | 2.1 KB |
> | `Manifest/Visualizations/LineRacer/Manifest.md` | Agent spec, LineRacer | 3.6 KB |
>
> No source code was read to produce this document. Everything below comes from the markdown only.

---

## Table of contents

1. [Purpose of the project](#1-purpose-of-the-project)
2. [Documentation system (Readme vs Manifest)](#2-documentation-system-readme-vs-manifest)
3. [Technology stack](#3-technology-stack)
4. [Repository layout](#4-repository-layout)
5. [Architecture overview](#5-architecture-overview)
6. [AudioData: the engine/visualization contract](#6-audiodata-the-enginevisualization-contract)
7. [Auto gain (scaling)](#7-auto-gain-scaling)
8. [Global controls](#8-global-controls)
9. [OSD (on-screen display)](#9-osd-on-screen-display)
10. [Config persistence](#10-config-persistence)
11. [Backgrounds](#11-backgrounds)
12. [Color gradients (`gradients.json`)](#12-color-gradients-gradientsjson)
13. [Display / windowing](#13-display--windowing)
14. [Visualizations](#14-visualizations)
    - [14.1 LineFader](#141-linefader)
    - [14.2 Spectrum](#142-spectrum)
    - [14.3 Circle](#143-circle)
    - [14.4 OutRun](#144-outrun)
    - [14.5 LineRacer](#145-lineracer)
    - [14.6 Comparison table](#146-comparison-table)
15. [Build workflow](#15-build-workflow)
16. [Testing workflow](#16-testing-workflow)
17. [Adding a new visualization](#17-adding-a-new-visualization)
18. [Cross-document notes, gaps and inconsistencies](#18-cross-document-notes-gaps-and-inconsistencies)

---

## 1. Purpose of the project

- MusicVisVibeCode is a **real-time music visualization application** in C++: it captures the system's audio output, analyses it, and draws one of five visualizations over an optional background image.
- It is a deliberately **"vibe coded"** project. The author does real development elsewhere; this repo exists for recreation and as a **subjective benchmark for testing agentic coding**.
- Stated goal (root `Readme.md`): *"`./Readme.md` and contents of `./Manifest` should allow for full recreation of the project as a subjective benchmark test for models."*
- The repository is therefore treated as **prompt material as much as it is source code**: the human writes plain-English notes, an agent expands them into technical specs, and the code is generated from those specs.

## 2. Documentation system (Readme vs Manifest)

The repo has an explicit, human-enforced documentation contract.

| File type | Owner | Style | Contents |
| --- | --- | --- | --- |
| `Readme.md` | Human | Plain simple English, high level | Notes, direction, overviews |
| `Manifest.md` | Agent (derived) | Technical | Exact specs, ranges, defaults, config keys, integration steps |

Rules stated in the docs:

1. **`./Manifest` is human-controlled.** Agents must **never** update anything under `Manifest/` without explicit permission from the human.
2. The reason given is to prevent **agent drift** - described as *"a backrooms nightmare (replica fading / copy of a copy degradation)"*: specs rewritten by agents decay over successive passes.
3. A `Manifest.md` is **derived from the `Readme.md` in the same directory**.
4. If a `Manifest.md` is out of sync with its `Readme.md`, or needs correction, **confirm with the user and update the Manifest first, before any coding**.
5. Agents should start by reading `./Manifest/Readme.md` and `./Manifest/Manifest.md`.
6. Agent workflow: read `Readme.md` files → sync changes into the matching `Manifest.md` files → implement code.
7. The same rule book is repeated in `CLAUDE.md`, which is the onboarding file for Claude Code and contains the concrete build/test commands and architecture notes.

## 3. Technology stack

| Layer | Choice |
| --- | --- |
| Language | C++17 |
| Audio capture | Windows Audio Session API (WASAPI), **loopback** (sniffs what is currently playing) |
| Graphics | DirectX 11 (plus GDI+ for background image loading) |
| Build system | CMake with the MinGW toolchain |
| Target | Windows desktop, single resizable window |

## 4. Repository layout

Documented folders and files (from `Manifest/Readme.md` and `CLAUDE.md`):

```
/                       repo root (also holds a copy of the built exe)
├── Readme.md           human overview (this level of doc)
├── CLAUDE.md           agent onboarding: build, test, architecture
├── gradients.json      colour gradients shared by visualizations (copied next to exe by the build)
├── Backgrounds/        background images
├── Manifest/           human-controlled spec folder - "agent prompts"
│   ├── Readme.md       human notes for the whole project
│   ├── Manifest.md     agent-derived global specification
│   └── Visualizations/
│       ├── LineFader/{Readme.md, Manifest.md}
│       ├── Spectrum/{Readme.md, Manifest.md}
│       ├── Circle/{Readme.md, Manifest.md}
│       ├── OutRun/{Readme.md, Manifest.md}
│       └── LineRacer/{Readme.md, Manifest.md}
├── src/                agent-generated code
│   ├── audio/          AudioEngine, StereoAnalyzer
│   ├── rendering/      Renderer, shaders, OSD, background
│   ├── visualizations/ BaseVisualization + one file pair per vis
│   └── Config.{h,cpp}  config persistence
├── tests/              standalone console tests (StereoAnalyzerTest, ScalingTest)
└── build/              CMake build output; the exe is copied here
```

Notes:

- `OutRun/Readme.md` references an example image `sun.jpg` in its own Manifest folder as art direction for the sun/moon.
- `Manifest/Readme.md` describes itself as *"purely Jacob's notes"*.
- `src/` is explicitly labelled *"actual code generated by agent"*.

## 5. Architecture overview

The docs describe **three layers**, plus a shared `Config` class.

### 5.1 Audio analyzing engine

- Captures system audio with WASAPI loopback.
- Runs on its **own thread**, started first ("parent process / co-process").
- Samples roughly **94 times a second** (one FFT per 512 samples at 48 kHz).
- Exposes an intentionally **tiny set of structs** for visualizers to consume (see §6).
- Was originally specified with a simple console for debug info.

Analysis detail (`src/audio/StereoAnalyzer.{h,cpp}`, no WASAPI dependency):

- **FFT of 2048 samples per channel**, recomputed every quarter window (512 samples ≈ 94 Hz at 48 kHz). Above about 51 kHz sample rate the window doubles until bins are ≤ 25 Hz wide.
- DC removed, Hann window. Magnitudes are scaled to match a 512-point FFT, then **square rooted**.
- **256 buckets spaced logarithmically from 40 Hz to 18 kHz.** A bucket takes the interpolated value at its centre frequency, or any higher bin falling inside it. Buckets above half the sample rate are 0.
- Frequency weighting is applied **per bucket to the magnitude, before the square root**.
- `Loudness` = `10 * log10` of A-weighted power summed over all bins, averaged across the two channels.
- **Downmix**: front left → Left, front right → Right. Mono devices feed both. On surround devices centre, LFE and rear-centre go to both sides; side/rear speakers go to their own side; all at 0.707.
- **Threading**: the capture thread updates `AudioData` under a mutex; `GetData()` returns a copy taken under that lock. `Initialize()` waits for the capture thread's WASAPI setup and returns false if it fails.
- **Not handled yet**: the engine stays on the output device it started with - switching to headphones requires a restart.

### 5.2 Renderer / visualization engine

- DirectX 11 window management and the render loop (`Renderer::Run`, `Renderer::WindowProc`, `Renderer::HandleInput`).
- Owns the shared DirectX resources (`m_device`, `m_context`, `m_vertexShader`, `m_pixelShader`, `m_inputLayout`, and one dynamic `m_vertexBuffer` that visualizations write into each frame).
- Background image loading through GDI+.
- OSD rendering (Help, Info, Clock, Disable menu).
- Input handling, visualization switching, disable-menu state.
- Config persistence.
- Launched with CLI switches used constantly in development: `--vis <name>`, `--timeout <seconds>`, `--snapshot <seconds>`, `--help`.

### 5.3 Visualizations

- Each inherits from `BaseVisualization` (called the "base Visualization class" in some specs).
- Self-contained rendering logic, its own settings and controls, its own help text (`BaseVisualization::GetHelpText()`).
- Each has a matching folder under `Manifest/Visualizations/<name>/`.
- Visualizations receive the renderer's DirectX resources in their `Update()` method and write vertices into the shared dynamic vertex buffer.
- The Help overlay appends each visualization's help text under a `Current Vis (<Name>):` heading, so vis controls document themselves.

## 6. AudioData: the engine/visualization contract

There is **no mono data and no frame history** - a visualization that needs history keeps its own.

| Field | Meaning |
| --- | --- |
| `bool playing` | True while sound is arriving. False on a WASAPI silent packet, and after 0.2 s with no sound |
| `float Scale` | Auto-gain **multiplier** currently applied to `VolumeAdjusted` (`1 / peak`, at most 1.5). Shown on the Info overlay |
| `float Loudness` | Loudness in dB, A-weighted, averaged over both channels, **without** auto gain. `-120` when silent |
| `ChannelSpectrum Left`, `ChannelSpectrum Right` | 256 log-spaced buckets each, all 0-1 |

Each `ChannelSpectrum` carries three parallel weightings, each with a matching recent-peak:

| Field | Meaning |
| --- | --- |
| `VolumeAdjusted` | Auto gain applied; quiet songs are turned up |
| `AsHeard` | A-weighted (how ears hear each pitch), then auto gain |
| `TrebleLifted` | +3 dB per octave so music looks even, then auto gain (unity at 1 kHz) |
| `VolumeAdjustedRecentPeak`, `AsHeardRecentPeak`, `TrebleLiftedRecentPeak` | Highest of the last **6** readings of the field above |

- `AsHeard` and `TrebleLifted` exist **side by side only for comparison** in LineFader (`W`). Once the human picks one, the other is removed.
- **Left and Right share one gain per field**, so the stereo balance survives. Each of the three fields has its own gain.
- **Silence handling** (important contract): after 0.2 s with no sound (loopback stops delivering packets when nothing plays) the engine sets `playing = false`, `Loudness = -120`, and **zeroes `Left` and `Right`**. Visualizations therefore need **no stale-data checks of their own**.

## 7. Auto gain (scaling)

Implemented by `TrackPeak` in `src/audio/StereoAnalyzer.h`.

Human-facing description (from `Manifest/Readme.md`):

- Quiet songs are turned up automatically.
- A louder sound turns the level down **at once**.
- After that it creeps back up slowly - "a much quieter part takes about 7 seconds".
- There is a limit to how far near-silence is turned up.
- Left and right are adjusted together so the balance is kept.

Exact behaviour:

```
peak = max(peak * e^(-0.10 * deltaTime), loudest value this frame, 0.667)
gain = 1 / peak
```

- **Louder**: the peak jumps up immediately.
- **Quieter**: the peak drifts down about **10 % per second**. Because values are square roots, the gain climbs about **1.7 dB per second**, so a passage 12 dB quieter takes about **7 s** to reach full height.
- **Limit**: the peak never drops below `0.667`, so gain never exceeds `1.5`. There is no lower limit on the gain.
- Checked by `tests/StereoAnalyzerTest.cpp` (analysis) and `tests/ScalingTest.cpp` (auto gain).

## 8. Global controls

Main controls are all F-keys plus a single `CTRL+D` chord, so they never collide with the letter/punctuation keys used by visualizations. Visualizations add their own keys and **must never conflict** with these.

| Key | Action |
| --- | --- |
| `F1` | Toggle Help overlay. Opening it closes Info and the Disable menu; the clock hides itself while Help is open |
| `F2` | Toggle Info overlay (vis name + index, FPS, Scale, playing state, then the vis's settings and keys). Opening it closes Help and the Disable menu |
| `F3` | Toggle Clock. Turning it on closes Help, Info and the Disable menu |
| `F4` | Toggle the Disable menu. Lists every visualization as `N: Name [ENABLED\|DISABLED]`; pressing a number toggles that visualization; `F4` again closes it. While open, Left/Right/F5 do nothing and the clock is hidden |
| `F5` | Select a random **enabled** visualization (does nothing while the Disable menu is open) |
| `F6` | Toggle the Background on/off (never changes which image is loaded) |
| `F7` | Previous Background (wraps around directory listing; turns the Background on) |
| `F8` | Next Background (wraps around; turns the Background on) |
| `F9` | Load a random Background, always a different one (never goes to black; turns the Background on) |
| `F10` | **Unbound, and must do nothing** - see note below |
| `F11` | Toggle Fullscreen |
| `F12` | Screenshot of the current frame copied to the clipboard: the back buffer exactly as rendered (background, visualization, clock/Help/Info/Disable menu) as a 32bpp bottom-up `CF_DIB` bitmap, so it pastes into Discord, Paint, Word, etc. **No file is written** |
| `CTRL+D` | Reset all settings to defaults (main config and every visualization). Closes Help, Info, the Disable menu and turns the Clock off |
| `Left Arrow` | Previous enabled visualization (wraps around; does nothing while the Disable menu is open) |
| `Right Arrow` | Next enabled visualization (wraps around; does nothing while the Disable menu is open) |
| `1`-`5` | Jump to visualization 1-5, only if it is enabled. With the Disable menu open the same key toggles that vis. `0` and `6`-`9` have no binding (only 5 visualizations exist) |
| `ESC` | Quit the application |

**The F10 story** (documented in both `Manifest/Manifest.md` and `CLAUDE.md`): `F10` must do nothing. `Renderer::WindowProc` swallows `WM_SYSKEYDOWN` for `VK_F10` and any `WM_SYSCOMMAND` with `SC_KEYMENU`, because leaving them to `DefWindowProc` enters Windows' menu-activation **modal loop**. That loop stops returning to `Renderer::Run`, so frames stop updating and the visualization looks paused until F10/ESC is pressed again. `CTRL+D` is the only chord (requires `GetKeyState(VK_CONTROL)`) because it is the only destructive action and is kept off a bare F-key.

**Help overlay format** (from `Manifest/Readme.md`):

```
Main:
Fx - example binding

Current Vis:
x - example binding
```

## 9. OSD (on-screen display)

- **Position**: top right of the screen. Three mutually exclusive overlays (Help, Info, Clock) plus the Disable menu, which also lives in the same style.
- **Shared look ("menu style")**: bold Consolas, white text at **80 %** opacity, with a soft blurred see-through black halo ("outer glow"), **no background box**. Drawn at 1:1 screen pixels through the clock's alpha shader.
  - **Font**: 75 % of the clock font, i.e. 3/4 of 1/16 of screen height (≈ 1/21.3 of screen height).
  - **Alignment**: the text block hangs from the top-right corner but its lines are **left aligned**, so the key column lines up.
  - **Text fitting**: if the text would be taller or wider than the screen the font shrinks instead of clipping (down to 10 px).
  - **Refresh**: the text texture is rebuilt when the text changes, **rate limited to 10 Hz** so live Info values don't re-render every frame.
  - The clock hides itself while another overlay is open and returns when they close.
- **Clock**: large digital clock, its own texture.
  - **Font**: 1/16 of screen height, bold Consolas.
  - **Text**: white at **60 %** opacity, so the visualization shows through the characters.
  - **Alignment**: right aligned.
  - **Format**:
    ```
    HH:MM:SS
    DD/MM/YYYY
    Day Of Week
    ```
  - The clock and the menu overlays share the same glow-texture routine and real-alpha shader, but each keeps its own texture (the clock's rebuilds when the seconds change, the menu one when its text changes).
- **Help menu** content: the global shortcuts, then a blank line and `Current Vis (<Name>):` followed by the visualization's keys from `BaseVisualization::GetHelpText()`.
- **Info overlay** content: current visualization name and index, FPS, Audio Scale, playing state, then the current visualization's settings and keys.

## 10. Config persistence

- A `Config` class (`src/Config.{h,cpp}`) persists settings to `~/.musicvibecode/config.txt` (`%USERPROFILE%\.musicvibecode\`).
- Stores **all** main and visualization settings:
  - main application state (fullscreen, background image + on/off, current visualization)
  - per-visualization settings (see each vis section for key names)
  - the enabled/disabled state of each visualization
- **Auto-saves** when dirty after a delay ("every N seconds, if config has changed"), and can be triggered manually.
- `gradients.json` lives in the same `%USERPROFILE%\.musicvibecode\` folder for users to edit.

## 11. Backgrounds

- `Backgrounds/` is a collection of images used as visualization backgrounds.
- The config remembers **the image (by file name)** and **whether the background is on**.
- Startup behaviour:
  - If a background image is saved, it is loaded.
  - If none is saved, a random one is picked and the background is turned on.
  - If the saved file has gone missing, a random one is picked and the on/off state is kept.
- The visualization draws **over** the background.
- The image is **smoothly zoomed to fill the screen (cover mode)** - no black bars top/bottom or left/right. **Do not stretch**; scale and crop as needed.
- The build copies `Backgrounds/` next to the executable via a `POST_BUILD` step in `CMakeLists.txt`. The folder is looked up **relative to the working directory**, so run the exe from the repo root or from `build/`.
- Not every visualization uses it: LineRacer, for example, replaces its sky with the background image when the background is on.

## 12. Color gradients (`gradients.json`)

A global JSON file so colors can be tweaked **without recompiling** - hex color codes give VS Code's color picker.

- **Used by**: LineFader, Spectrum and Circle. Each of the three cycles with `G`, starting on its own built-in entry: LineFader `Plain White`, Spectrum `LED Meter`, Circle `Rainbow`.
- **Default copy**: `gradients.json` in the app directory (next to the exe). The build copies the repo-root file there (same `POST_BUILD` step as `Backgrounds`). Lookup order: exe directory, then working directory.
- **User copy**: `%USERPROFILE%\.musicvibecode\gradients.json`, next to `config.txt`. This is the file users edit.
- **Startup load** (once, at startup):
  1. Parse and validate the user copy.
  2. If the user copy is missing or invalid (broken JSON, missing `gradients`, empty list, missing or empty `name`, bad color code), print a **blunt warning saying exactly what is wrong**, then validate the app default and **copy it over the broken user file**, and load that.
  3. If the app default is also missing or invalid, print a blunt warning and use a single built-in gradient defined in code (`Default`, `#FFFFFF`, `#FFFFFF`). **A bad file never crashes the app.**
- **Format**:

```json
{
  "gradients": [
    { "name": "Fire", "colors": ["#3D0000", "#B71C1C", "#FF5722"] }
  ]
}
```

  - Each gradient has a `name` and a `colors` list. Colors must be `#RRGGBB` (case-insensitive); anything else fails validation. Unknown keys are ignored.
  - Colors blend linearly in RGB. **If the last color is not the same as the first, the first color is appended at load**, so gradients loop smoothly back to the start instead of snapping.
  - Example names mentioned in the docs: Rainbow, Aurora Borealis, Fire, Sunset.
- **Shared reader**: the visualizations sample gradients through a shared `GradientLibrary`.
- A visualization persists the **index** into the gradient list (`-1` = its built-in option). If a later edit to `gradients.json` removes that index, it falls back to `-1` when loading.

## 13. Display / windowing

- Single **resizable** window, starting on the **first available display**.
- Fullscreen is toggled with `F11`.
- OSD is drawn at 1:1 screen pixels, flush to the top-right corner.

## 14. Visualizations

Five visualizations exist, in this fixed order (index / number key / CLI name):

| # | Key | Name | CLI | Spec folder |
| --- | --- | --- | --- | --- |
| 0 | `1` | LineFader | `linefader` / `lf` | `Manifest/Visualizations/LineFader` |
| 1 | `2` | Spectrum | `spectrum` | `Manifest/Visualizations/Spectrum` |
| 2 | `3` | Circle | `circle` | `Manifest/Visualizations/Circle` |
| 3 | `4` | OutRun | `outrun` / `or` | `Manifest/Visualizations/OutRun` |
| 4 | `5` | LineRacer | `lineracer` / `lr` | `Manifest/Visualizations/LineRacer` |

- An earlier **16-bar Spectrum was removed**; the 28-bar "Spectrum2" took its name, and configs from before then are converted on load.
- All visualization options are saved to the user's config file.
- Each visualization can be disabled from the `F4` disable menu, which removes it from rotation and from `1`-`5` selection.

### 14.1 LineFader

*Inspired by a Milkdrop visualisation from Winamp.* Scrolling spectrum history: lines of spectrum data scroll up the screen, fading as they age, creating a trailing history effect.

- **Data**: `Left` / `Right`, 256 log-spaced buckets; **3-sample rolling average** smoothing per channel.
- **Weighting (`W`)**: cycles which field is drawn, so they can be compared on the same song.

  | Mode | Field | Effect |
  | --- | --- | --- |
  | `Volume Adjusted` (default) | `VolumeAdjusted` | no frequency weighting |
  | `As Heard` | `AsHeard` | A-weighted: much less bass |
  | `Treble Lifted` | `TrebleLifted` | +3 dB per octave: evens the picture out |

- **Per-frame update order**: (1) scroll every line up by the scroll speed in pixels, (2) fade each line one step more per age, (3) draw a fresh line at the bottom.
- **Trail**: keeps the last **50** spectrum lines in a `std::deque<Line>` (no off-screen textures) and redraws them every frame, **oldest first** so the newest line is on top.
  - Line *k* (0 = newest) is drawn `k * scrollSpeed` pixels above the bottom.
  - Line *k* has alpha `1 - k * fadeStep`; faded lines become **transparent** (background shows through) and keep their colour rather than darkening. Lines are skipped once alpha reaches 0.
  - Default `fadeStep = 0.10`: lines are 100 %, 90 % … 10 % opaque, so **10 lines are visible** and the oldest is 90 % transparent.
- **Stereo layouts (`M`)**: left half of the screen is always the left channel, right half the right channel; no mono or mirrored mode. Each half is read left to right.
  - `High to Low | High to Low`
  - `High to Low | Low to High` (bass in the middle)
  - `Low to High | High to Low` (**default**, bass at the edges)
  - No gap between the halves - the two ends are joined so it reads as one line.
- **Background**: supported (global rules).
- **Gradients (`G`)**: `Plain White` (no gradient, solid white stroke) then each gradient in `gradients.json` in file order. With a gradient, the line **core** takes the gradient colour and the outer stroke a darker shade of the same colour (55 % brightness). Position follows the bucket index, `t = bucket / 255`, so bass is at `t = 0`; both channels use the same colours.
- **Gradient styles (`S`)**: `Across Line` (default, gradient runs along the line, bass at `t = 0`) or `Solid Colour Cycle` (each line is one solid colour, sampled from the gradient when it was drawn; a full rotation takes **5 s**, `phase += deltaTime / 5`). The style has no effect on `Plain White`.

Controls:

| Key | Action | Range | Increment | Default |
| --- | --- | --- | --- | --- |
| `,` / `.` | Decrease / increase fade step per line | 2 % - 25 % per line | 1 % | 10 % (10 lines visible) |
| `-` / `=` | Decrease / increase scroll speed | 1 - 50 px per frame | 1 px | 5 px |
| `M` | Cycle stereo layout | 3 layouts | - | `Low to High \| High to Low` |
| `W` | Cycle weighting | 3 modes | - | `Volume Adjusted` |
| `G` | Cycle gradient | Plain White + gradients | - | Plain White |
| `S` | Cycle gradient style | 2 styles | - | `Across Line` |

Persisted keys: `lfFadeStep`, `lfStereoLayout` (0/1/2, default 2), `lfWeighting` (0/1/2, default 0), `lfGradient` (-1 = Plain White, default -1), `lfGradientStyle` (0 = Across Line, 1 = Solid Colour Cycle, default 0), plus the scroll speed (see §18).

Info overlay shows: scroll speed in pixels, fade step as `X% per line`, stereo layout name, weighting name, gradient name or `Plain White`, gradient style name.

Implementation notes from the spec: one dynamic vertex buffer reused every frame (no per-frame allocations); about **6,130 vertices per line**, so 10 lines ≈ 61 k of a 400 k buffer and 50 lines ≈ 307 k. `playing` is **not** used to pause updates - the bottom line keeps being drawn and silence just gives a flat line. The data has no raw form; every field is already volume adjusted.

### 14.2 Spectrum

A high-resolution **28-bar horizontal spectrum analyzer** with smooth gradients, rounded segments with borders, and decaying peaks. (This is the 28-bar version that replaced the original 16-bar Spectrum.)

- **Layout**: 28 vertical bars, **48 segments** per bar, 1-segment horizontal gap between bars. The screen is **50 segment rows** tall: 48 for the bar, one for the peak gap, one for the peak indicator, so the peak is still on screen above a full bar.
- **Segments**: rounded edges, slightly darker border, **65 % transparent** (alpha 0.35).
- **Peaks**: always **red** regardless of gradient, **50 % transparent** (alpha 0.5), one empty row between the bar top and the peak. Peaks persist at the highest level reached and decay gradually. **Default: 1 segment every 0.2 s = 5 segments/second.**
- **Data**: `Left.VolumeAdjusted` and `Right.VolumeAdjusted`, 256 log-spaced buckets (40 Hz - 18 kHz). **14 bars per channel**, each covering about **18 of the 256 buckets**, and each bar shows the **maximum** value of its buckets. Left half of the screen is the left channel, right half the right channel. Values are scaled to 48 segments.
- **Gradients (`G`)**: `LED Meter` (built in, default) then each gradient in `gradients.json` in file order.
  - `LED Meter`: green (segments 1-12), fading to yellow (13-24), orange (25-36), red (37-48).
  - File gradients are used whole, exactly as written, first colour at the bottom.
- **Gradient stretch (`S`)**: `Full Height` (default - the gradient covers all 48 segments, so a short bar only shows the bottom colours) or `Each Bar` (the gradient covers just the lit segments, so every bar shows all the colours; a 1-segment bar shows the first colour). The peak indicator is not part of the gradient.
- **Stereo layouts (`M`)**: same three layouts as LineFader, no mono/mirrored mode; `Low to High | High to Low` is the default; no extra gap between the halves.
- **Background**: default is a random image from `Backgrounds/`.

Controls:

| Key | Action | Range | Increment | Default |
| --- | --- | --- | --- | --- |
| `-` / `=` | Decrease / increase peak decay speed | floor 0.1, ceiling 20 segments/second | 0.5 | 5 segments/second (1 per 0.2 s) |
| `G` | Cycle gradient | LED Meter + gradients | - | LED Meter |
| `S` | Switch gradient stretch | Full Height / Each Bar | - | Full Height |
| `M` | Cycle stereo layout | 3 layouts | - | `Low to High \| High to Low` |

Persisted keys: `spectrumDecayRate`, `spectrumStereoLayout` (0/1/2, default 2), `spectrumGradient` (-1 = LED Meter, default -1), `spectrumStretchToBar` (default false).

Info overlay shows: decay rate in segments per second, stereo layout name, current gradient name or `LED Meter`, current stretch (`Full Height` / `Each Bar`).

Implementation notes from the spec: batch all segment quads into a **single draw call**; reuse the vertex buffer with `D3D11_MAP_WRITE_DISCARD`; minimise state changes; track per-bar peaks with time-based decay. Registered as index 1.

### 14.3 Circle

*Inspired by a Milkdrop visualisation from Winamp.* A **true circle** (not stretched) at the centre of the screen, made from a stereo spectrum line analyzer (the circular cousin of LineFader).

- **Geometry**: centred; horizontal positions are divided by the aspect ratio so it stays a true circle at any window shape. Base radius **0.3**, peaks up to **0.4**, in half screen heights.
- **Split ring**: one closed line - the **left channel is the left half**, the **right channel the right half**, both with **bass at the bottom and treble at the top**, joined at both seams.
- **Data**: all 256 buckets of `Left.VolumeAdjusted` and `Right.VolumeAdjusted`, per-channel **3-sample rolling average** to remove sharp spikes.
- **Rotation**: continuous, configurable in degrees per frame; `0` = stopped. The **geometry** rotates, not the texture.
- **Feedback pipeline** (in this exact order, using a DirectX **texture feedback loop**, or the most efficient alternative):
  1. Take the previous frame - **everything except the background**.
  2. Apply **fade** by the fade percentage.
  3. Apply **blur** by the blur percentage - a 3x3 box blur over the sampled history mixed in by `m_blurRate / 100` per frame, so softness accumulates frame over frame like the fade. 0 % = off.
  4. Apply **centred zoom** by the zoom percentage (direction from `z`).
  5. Advance the colour cycle and pick the circle colour for this frame.
  6. Draw the new circle at the current rotation angle.
- **Peak mode (`m`)**: inside the circle, outside, or both (default inside).
- **Fill mode (`p`)**: "fill in line" vs "line no fill" (default no fill).
- **Colour source (`g`)**: `Rainbow` (default) then each gradient in `gradients.json` in file order, then back to `Rainbow`. The line is one **solid colour** each time it is drawn (a coloured outline with a white core line) and simply changes as the cycle works through the gradient. `Rainbow` is the built-in HSV cycle: hue 0-360, saturation 0.8, value 1.0.
- **Colour cycle pace (`[` / `]`)**: `phase += deltaTime / circleGradientCycle`; one full pass (a full hue turn, or one lap of a gradient) takes `circleGradientCycle` seconds, default **5.0** (same 5 s cycle as LineFader's Solid Colour Cycle). The cycle runs on real seconds, so it keeps the same speed at any frame rate.
- **Background**: supported; background rendering is independent of the effects chain (the feedback loop never contains the background).

Controls:

| Key | Action | Range | Increment | Default |
| --- | --- | --- | --- | --- |
| `,` / `.` | Decrease / increase fade % | 0 - 5 % | 0.05 % | 1 % |
| `-` / `=` | Decrease / increase zoom % | 0 - 5 % | 0.05 % | 1 % |
| `;` / `'` | Decrease / increase blur % | 0 - 10 % | 0.05 % | 1 % |
| `k` / `l` | Decrease / increase rotation | -1.5° to 1.5° per frame | 0.1° | 0.1° |
| `[` / `]` | Decrease / increase colour cycle time (shorter = faster) | 0.2 - 5.0 s | 0.2 s | 5.0 s |
| `m` | Cycle peaks: Inside → Outside → Both | - | - | Inside |
| `z` | Toggle zoom direction In / Out | - | - | In |
| `p` | Toggle fill mode line / filled | - | - | Line |
| `g` | Cycle colour source | Rainbow + gradients | - | Rainbow |

Persisted keys: `circleFadeRate` (0-5, default 1.0), `circleZoomRate` (0-5, default 1.0), `circleBlurRate` (0-10, default 1.0), `circleRotationSpeed` (-1.5 to 1.5, default 0.1), `circlePeakMode` (0 Inside / 1 Outside / 2 Both, default 0), `circleZoomOut` (bool, default false = zoom in), `circleFillMode` (bool, default false = line only), `circleGradient` (-1 = Rainbow, default -1), `circleGradientCycle` (0.2-5.0, default 5.0; out-of-range values clamped on load).

Info overlay shows: peaks mode, fade %, zoom %, blur %, rotation speed, zoom direction, fill on/off, colour source (Rainbow or gradient name), colour cycle time.

Performance notes from the spec: optimise blur and zoom, minimise texture copies, smooth the spectrum efficiently. Code lives in `src/visualizations/CircleVis.{h,cpp}`.

### 14.4 OutRun

A vapourwave scene with a toggleable night/day sky. Name `outrun` / `or`, index 3 (number key 4).

- **Data**: stereo spectrum using **`VolumeAdjustedRecentPeak`** of `Left` and `Right`. The 256 log-spaced buckets of each channel are grouped into **24 columns**, taking the highest value per column. No other frequency gain or taper.
- **Layout**: a flat road in the middle. Hills on the left are the left channel, hills on the right the right channel. **Treble next to the road, bass on the outer edge** - reading across the screen the layout is `Low to High | road | High to Low`. This layout is **fixed** (no `M` key). Columns beyond the bass edge are scenery that repeats the same channel's buckets.
- **Rocks**: both sides use the same rocky variation, so any difference between them comes from the music.
- **Motion**: always away from the viewer. The front ridge at the bottom of the screen is live; after each sample window it is **committed** and travels to the horizon. **Committed rows never change** - rocky variation is seeded per row so a ridge keeps its shape.
- **Sample window**: `25 / speed` seconds - 0.5 s at 50 %, 0.25 s at 100 %, 0.1 s at 250 %.
- **Silence**: `playing` false gives flat rows (the engine reports silence after 0.2 s without sound).
- **Height scaling**: (1) the audio engine gives the square root of FFT magnitude, then auto gain shared by both channels (loudest bucket = 1.0); (2) level to height is `level ^ 1.6 * MAX_HEIGHT * rock`, so quiet ground stays low.
- **Camera**: tilt is a **real rotation** - horizon, sky, sun/moon and stars move with it. The newest ridge stays at the bottom of the screen at any height or tilt. A higher camera draws further, so terrain still reaches toward the horizon.
- **Rendering**: CPU perspective projection, painter's algorithm (rows far to near, columns outside in), **no depth buffer**. Solid dark faces hide what is behind them, with wireframe drawn over them. Lines are feathered for anti-aliasing; newest lines are brighter and thicker and far lines fade out. The 20 nearest rows get an interpolated grid line between them so cells stay roughly square.

Sky:

| | Day | Night |
| --- | --- | --- |
| Sky | Purple haze | Deep navy to purple |
| Orb | Orange striped sun | Striped moon, blue fading to purple |
| Glow | Warm pink | Soft blue |
| Grid | Yellow | Fluorescent blue |
| Stars | None | Slow drift and twinkle |

The orb is circular with its bottom 20 % below the horizon, and has a glow around it and the horizon line. The hills are a 3D evenly spaced grid, **yellow by day and fluorescent blue at night**.

Controls:

| Key | Action | Range | Increment | Default |
| --- | --- | --- | --- | --- |
| `V` | Toggle day / night | - | - | day |
| `-` / `=` | Scroll speed down / up | 50 % - 250 % | 10 % | 100 % |
| `Up` / `Down` | Raise / lower the camera | height 1.0 - 3.5 | 0.1 | 1.5 |
| `Q` / `A` | Tilt camera to look up / down | -20° to +20° | 2° | 0° |

Persisted keys: `orCamHeight`, `orCamTilt` (the scroll speed is saved too but the doc does not name its key - see §18). `CTRL+D` is the global reset-all-settings key: it resets everything, not just the camera.

### 14.5 LineRacer

A **2D side-scrolling physics toy** inspired by "Line Rider" and "Hill Climb Racing": hills made from the song's loudness scroll right to left, and a small AI-driven buggy tries to stay in the middle of the screen. Name `lineracer` / `lr`, index 4 (number key 5).

- **Simplicity first**: flat colour shapes only, no sprites or textures. Aesthetics come later.
- **Units**: distances are in **screen heights** (`1.0` = window height, `y = 0` at the bottom), so physics does not depend on resolution.
- **Terrain**: a line of points spaced `0.01` apart. At 100 % speed it scrolls left at `0.3` per second. A new point is created just past the right edge and **its height never changes** - it only scrolls left until off screen.
  - **Perceived loudness**: the engine's `Loudness` (A-weighted dB, both channels, no auto gain).
  - **Relative height**: loudness is placed inside the range of the last **10 seconds** (at least 12 dB wide); the middle of that range is the middle height, so hills appear at any volume.
  - Height runs from **0.12 (quiet) to 0.55 (loud)**, with **two stages of smoothing** so hills roll instead of spiking. Downhill is smoothed half as much, which gives drop-offs to jump from.
  - **Slopes are limited**: falls `1.6` per unit of distance; rises `0.55 + 0.9 * scroll speed`, so faster scrolling allows steeper climbs.
  - **Silence** (`playing` false, which the engine sets after 0.2 s without sound, or below -40 dB): the ground goes flat at `0.12` and the buggy keeps cruising.
- **Buggy**: always under gravity; physics in fixed **1/240 s** steps.
  - **AI driver**: aims to hold the horizontal centre. Engine and brake strength are limited, so it drifts **right on downhills** and **lags left on steep climbs**.
  - **Catching air**: when the ground falls away faster than gravity pulls, and the gap exceeds what the suspension can reach, it leaves the ground.
  - **Rotation**: on the ground it follows the slope; in the air it keeps the spin it left with, while the driver weakly tries to level out to match the ground below.
  - **Crash**: landing more than **60°** off the slope of the ground is a crash and the buggy respawns. It can flip. Dropping from the sky never counts as a crash.
  - **Effort**: at full throttle on a climb the nose lifts, the back squats and the exhaust puffs smoke (the readme's "car with shitty suspension being floored").
- **Respawn** happens **rarely** - only brutal climbs, high scroll speed or a bad landing:
  - pushed against the **left edge** → despawn and respawn
  - completely off the **right edge** → despawn and respawn
  - `R`, or a crash
  - The buggy reappears at the horizontal centre, above the top of the screen, and falls back onto the terrain. A crash or despawn leaves a puff of smoke.
- **Day / night**: a full day takes **3 minutes**; the visualization starts in the morning. Sun by day, moon and stars by night.
- **Palettes**: three soft pastel palettes, each with day and night colours; the next palette fades in around midnight (one per day).
- **Background images**: with `F6` on (the default) the shared background image is drawn behind the terrain - no sky, sun, moon or stars, and the image is darkened at night so the cycle still shows. With `F6` off you get the pastel sky. The choice is remembered.

Controls:

| Key | Action | Range | Increment | Default |
| --- | --- | --- | --- | --- |
| `-` / `=` | Terrain scroll speed down / up | 50 % - 250 % | 10 % | 100 % |
| `R` | Sky respawn: drop the buggy from the top centre | - | - | - |
| `Space` | Jump, only when the wheels are on the ground | - | - | - |

Persisted keys: **only** the scroll speed, `lrSpeed`. `CTRL+D` resets it.

### 14.6 Comparison table

| | LineFader | Spectrum | Circle | OutRun | LineRacer |
| --- | --- | --- | --- | --- | --- |
| Index / key | 0 / `1` | 1 / `2` | 2 / `3` | 3 / `4` | 4 / `5` |
| CLI | `linefader`, `lf` | `spectrum` | `circle` | `outrun`, `or` | `lineracer`, `lr` |
| Audio field | any of the three, chosen with `W` | `VolumeAdjusted` | `VolumeAdjusted` | `VolumeAdjustedRecentPeak` | `Loudness` (dB) |
| Resolution | 256 buckets/channel | 256 → 14 bars/channel | 256 buckets/channel | 256 → 24 columns/channel | derived from loudness |
| Smoothing | 3-sample rolling average | none (per-bar max) | 3-sample rolling average | per-row seeded rock | two-stage smoothing |
| Uses background | yes | yes (random default) | yes (outside the feedback loop) | n/a - own sky | yes, replaces the sky; on by default |
| Uses `gradients.json` | yes (`G`, `S`) | yes (`G`, `S`) | yes (`G`, `[` `]`) | no | no |
| Stereo layout key | `M` (3 layouts) | `M` (3 layouts) | split ring, fixed | fixed, treble at road | n/a (Loudness) |
| Own persisted keys | 6 | 4 | 9 | 2 named (+ speed) | 1 |

## 15. Build workflow

Stated in `CLAUDE.md` (root) and `Manifest/Manifest.md`; the human-facing version is in `Manifest/Readme.md`.

- Built with **CMake + MinGW** on Windows.
- **Critical rule**: always invoke CMake by its **full path**, `"C:\Program Files\CMake\bin\cmake.exe"` (v4.2.1 on this machine). Never run a bare `cmake`, because `C:\Strawberry\c\bin` comes earlier on `PATH` and holds Strawberry Perl's own older CMake (3.29.2), so a bare `cmake` resolves to that one and the build goes wrong.
- Strawberry's `g++` and `mingw32-make` are the expected MinGW toolchain (they are what `build/CMakeCache.txt` records) - only Strawberry's **CMake** is off limits.
- **Always rebuild after code updates** (explicitly required by the Manifest files).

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

- `CMakeLists.txt` has a `POST_BUILD` step that copies `Backgrounds/` (and `gradients.json`) next to the executable, because the app resolves both relative to the **working directory** / exe directory.
- The executable ends up in both the repo root and `build/`.
- Quote paths containing spaces in shell commands.

## 16. Testing workflow

- Every build is tested by running a specific visualization from the CLI and checking the app does **not crash** (2-5 seconds of runtime is the informal bar).
- `--vis` takes the visualization **name**, never the number.
- Always pass `--timeout`.

```bash
# Test specific visualization with timeout
./MusicVisVibeCode.exe --vis <name> --timeout 5

# Test with snapshot for visual debugging (saves snapshot.png after 2 seconds)
./MusicVisVibeCode.exe --vis outrun --snapshot 2 --timeout 5

# Available visualizations
./MusicVisVibeCode.exe --vis linefader --timeout 5
./MusicVisVibeCode.exe --vis spectrum --timeout 5
./MusicVisVibeCode.exe --vis circle --timeout 5
./MusicVisVibeCode.exe --vis outrun --timeout 5
./MusicVisVibeCode.exe --vis lineracer --timeout 5

# Get help
./MusicVisVibeCode.exe --help
```

- **Snapshot feature**: `--snapshot <seconds>` automatically saves a PNG screenshot after N seconds - useful for debugging visual updates without manual screenshots. The snapshot time should be shorter than the timeout value.
- Audio analysis has **standalone tests** (run from the repo root, each prints its results):

```bash
g++ -std=c++17 tests/StereoAnalyzerTest.cpp src/audio/StereoAnalyzer.cpp -o StereoAnalyzerTest.exe
g++ -std=c++17 tests/ScalingTest.cpp -o ScalingTest.exe
```

## 17. Adding a new visualization

Checklist assembled from `Manifest/Readme.md` and `CLAUDE.md`:

1. Create `Manifest/Visualizations/<name>/Readme.md` (human notes first).
2. Generate the matching `Manifest.md` from it.
3. Implement `src/visualizations/<Name>Vis.{h,cpp}` inheriting from `BaseVisualization`.
4. Add it to the `Renderer.h` enum and the `m_visualizations` array, and register it in `Renderer.cpp` initialisation.
5. Add the name/aliases to the `main.cpp` CLI parser (`--vis`).
6. Make sure the visualization appears in the **disable menu** (`F4`).
7. Add config fields to `Config.h` for its settings - **all** vis options must be saved to the user's config file.
8. Give it help text so the Help overlay shows its keys, and Info-overlay lines for its settings.
9. Rebuild, then test with `--vis <name> --timeout 5`.

## 18. Cross-document notes, gaps and inconsistencies

Things a reader (or a model reconstructing this project) should know about the docs themselves. These are **observations made while flattening**, not corrections - nothing in the originals was changed.

### Rules that are emphasised repeatedly (so, treat as hard constraints)

- Never write to `Manifest/` without explicit human permission; the human owns `Readme.md`, agents derive `Manifest.md`.
- Sync `Manifest.md` from its `Readme.md` **before** coding, and confirm with the user first.
- Always call CMake by full path; never a bare `cmake`.
- Always rebuild after code changes.
- Always test a build with `--vis <name> --timeout <sec>` using the vis **name**.
- Visualizations must not claim a key that collides with a global control.
- All visualization options must be persisted to the config file.

### Apparent inconsistencies between documents

1. **Stale help key.** `LineFader/Manifest.md` ends with *"Must display proper help text when 'H' is pressed"*. The global help key is `F1`; `H` is not bound anywhere in the global table. This looks like a leftover from an older binding scheme. (`Spectrum/Manifest.md` has replaced the same line with "Help text must display both global and vis-specific controls".)
2. **Index display example.** `Manifest/Manifest.md` shows the Info overlay example as `LineFader (2/6)`, but only **five** visualizations exist and LineFader is index 0 (number key `1`). The counts in that example don't match the table in the same document.
3. **LineFader/OutRun scroll-speed config keys are nameless.** LineFader's spec names five persisted keys but never names the scroll-speed key; OutRun names `orCamHeight` / `orCamTilt` and says the scroll speed is persisted, without naming it. LineRacer by contrast names `lrSpeed`, and Spectrum names `spectrumDecayRate`.
4. **Background fallback wording differs slightly.** `Manifest/Readme.md` says that if the config has no background or the file is not found, pick a random one. `Manifest/Manifest.md` is more precise: a missing file picks a random image but **keeps** the saved on/off state. Treat the Manifest as the refined version.
5. **"Zoom" naming.** Circle uses `-`/`=` for what the readme calls "zoom percentage" and the manifest calls "zoom-out %" / `circleZoomRate`; the `z` key toggles direction (in/out), with `circleZoomOut` persisted separately. Same key, three names.
6. **Base class name.** `CLAUDE.md` and the Circle spec call it `BaseVisualization`; older specs say "base Visualization class". `CLAUDE.md` is the more concrete source.
7. **Spectrum naming history.** Spectrum was formerly "Spectrum2"; the old 16-bar version was deleted and its name reused. Old configs are converted on load.

### Gaps (things no markdown file specifies)

- The exact **file names/roles inside `src/rendering/`** beyond `Renderer.{h,cpp}`; shaders and OSD code are described only by behaviour.
- The **names of the main config keys** (fullscreen, background image, background on/off, current vis) - only the per-visualization keys are named.
- The `AudioData` **field order/layout**, and whether `ChannelSpectrum` is a struct of arrays or an array of structs.
- The exact **enum/array layout** in `Renderer.h` (implied: an enum of visualizations and a `m_visualizations` array in index order).
- How the **disable menu** stores its enabled/disabled list in the config file.
- Exact **key bindings for `0` and `6`-`9`**: stated to be unbound because only five visualizations exist.
- `CMakeLists.txt` contents (only its `POST_BUILD` copy step is documented).

### Useful numbers to keep straight

| Quantity | Value |
| --- | --- |
| FFT window | 2048 samples per channel, new result every 512 samples |
| Analysis rate | ≈ 94 Hz at 48 kHz |
| Buckets per channel | 256, log-spaced, 40 Hz - 18 kHz |
| Recent-peak window | last 6 readings per field |
| Auto gain | `peak = max(peak * e^(-0.10*dt), frameMax, 0.667)`, gain `1/peak` ≤ 1.5 |
| Silence timeout | 0.2 s → `playing = false`, `Loudness = -120`, spectrum zeroed |
| Clock font | 1/16 of screen height, bold Consolas, white at 60 % |
| Menu font | 75 % of the clock font (≈ 1/21.3 of screen height), white at 80 % |
| Menu texture refresh | rate-limited to 10 Hz |
| LineFader trail | 50 lines buffered, default 10 % fade step (10 visible), 5 px/frame scroll |
| Spectrum | 28 bars × 48 segments, 50 segment rows, 14 bars per channel, peak decay 5 seg/s default |
| Circle | radius 0.3 base / 0.4 peak, fade 1 %, zoom 1 %, blur 1 %, rotation 0.1°/frame, cycle 5 s |
| OutRun | 24 columns per channel, sample window `25 / speed` s, camera height 1.5, tilt 0° |
| LineRacer | points every 0.01, scroll 0.3/s at 100 %, height 0.12-0.55, physics 1/240 s, day = 3 min, crash at 60° |
| Gradient cycle (gradients that cycle in time) | 5 s per full lap (LineFader Solid Colour Cycle, Circle default) |

---

*End of flattened document. Regenerate or extend by editing the source markdown files (`Readme.md`, `CLAUDE.md`, and everything under `Manifest/`), then repeating the flatten.*
