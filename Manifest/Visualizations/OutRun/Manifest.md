# OutRun - Agent Manifest

Derived from [Readme.md](Readme.md). Name: `outrun` / `or`, index 4 (number key 5).

Stereo hills and the removal of the `S` and `Z` controls were decided in discussion. `Readme.md` still describes them and a mirrored spectrum; this spec wins until the Readme is updated.

## Controls
| Key | Action |
| --- | --- |
| `V` | Toggle day / night |
| `-` / `=` | Scroll speed down / up (50-250%, step 10) |
| `Up` / `Down` | Raise / lower the camera (height 1.0 to 3.5, step 0.1, default 1.5) |
| `Q` / `A` | Tilt the camera to look up / down (-20 to +20 degrees, step 2, default 0) |

Sample window per ridge line is `25 / speed` seconds: 0.5s at 50%, 0.25s at 100%, 0.1s at 250%.

## Terrain
- **Spectrum**: stereo data, `VolumeAdjustedRecentPeak` of `Left` and `Right` (see `Manifest/Manifest.md`, Stereo data). The 256 log spaced buckets of each channel are grouped into 24 columns, highest value per column. There is no other frequency gain or taper.
- **Layout**: flat road in the middle. The hills on the left are the left channel, the hills on the right are the right channel. Treble next to the road, bass on the outer edge: reading across the screen, `Low to High | road | High to Low`. This layout is fixed. Columns beyond the bass edge are scenery that repeats the same channel's buckets.
- **Rocks**: both sides use the same rocky variation, so any difference between them comes from the music.
- **Motion**: always away from the viewer. The front ridge at the bottom of the screen is live; after each sample window it is committed and travels to the horizon.
- **Committed rows never change.** Rocky variation is seeded per row, so a ridge keeps its shape.
- **Silence**: `playing` false gives flat rows (the engine reports silence after 0.2s without sound).

## Camera
- Tilt is a real rotation: the horizon, sky, sun / moon and stars move with it.
- The newest ridge stays at the bottom of the screen at any height or tilt.
- A higher camera draws further, so the terrain still reaches towards the horizon.
- Height and tilt are saved (`orCamHeight`, `orCamTilt`). `CTRL+D` is the global reset-all-settings key: it resets everything, not just the camera.

## Height scaling
1. Audio engine: square root of FFT magnitude, then auto gain shared by both channels (loudest bucket = 1.0).
2. Level to height: `level ^ 1.6 * MAX_HEIGHT * rock`, so quiet ground stays low.

## Rendering
- CPU perspective projection; painter's algorithm (rows far to near, columns outside in). No depth buffer.
- Solid dark faces hide whatever is behind them; wireframe drawn over them.
- Lines are feathered for anti-aliasing. Newest lines are brighter and thicker; far lines fade out.
- The 20 nearest rows get an interpolated grid line between them so cells stay roughly square.

## Sky
| | Day | Night |
| --- | --- | --- |
| Sky | Purple haze | Deep navy to purple |
| Orb | Orange striped sun | Striped moon, blue fading to purple |
| Glow | Warm pink | Soft blue |
| Grid | Yellow | Fluorescent blue |
| Stars | None | Slow drift and twinkle |

The orb is circular, with its bottom 20% below the horizon.

Day colours are deliberately yellow and orange (approved on screen), although the Readme asks for a blue grid; blue is used at night.
