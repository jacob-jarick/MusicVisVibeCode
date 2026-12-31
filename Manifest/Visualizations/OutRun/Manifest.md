# OutRun - Agent Manifest

Derived from [Readme.md](Readme.md). Name: `outrun` / `or`, index 4 (number key 5).

## Controls
| Key | Action |
| --- | --- |
| `V` | Toggle day / night |
| `-` / `=` | Scroll speed down / up (50-250%, step 10) |
| `S` | Change spectrum log scaling amount from none to max in increments of 20% (cycles; default and max 100%) |
| `Up` / `Down` | Raise / lower the camera (height 1.0 to 3.5, step 0.1, default 1.5) |
| `Q` / `A` | Tilt the camera to look up / down (-20 to +20 degrees, step 2, default 0) |

Sample window per ridge line is `25 / speed` seconds: 0.5s at 50%, 0.25s at 100%, 0.1s at 250%.

## Terrain
- **Spectrum**: bins 0-223 split into 24 roughly logarithmic buckets, peak value per bucket, mild treble boost.
- **Layout**: flat road in the middle, hills mirrored on both sides. Treble next to the road, bass on the outer edge. Columns beyond the bass edge are scenery that repeats the buckets.
- **Motion**: always away from the viewer. The front ridge at the bottom of the screen is live; after each sample window it is committed and travels to the horizon.
- **Committed rows never change.** Rocky variation is seeded per row, so a ridge keeps its shape.
- **Silence**: no new audio for 0.2s gives flat rows (loopback capture stops sending data when nothing plays).

## Camera
- Tilt is a real rotation: the horizon, sky, sun / moon and stars move with it.
- The newest ridge stays at the bottom of the screen at any height or tilt.
- A higher camera draws further, so the terrain still reaches towards the horizon.
- Height and tilt are saved; `X` resets them.

## Height scaling
1. Audio engine: square root of FFT magnitude, then auto gain (loudest bin = 1.0).
2. Level to height: `level ^ 1.6`, so quiet ground stays low.
3. Height compression: mix of linear and `knee * ln(1 + h / knee)`, so tall peaks are pulled down and low ground barely changes. `S` sets the strength: 0% is linear, 100% is a 50/50 mix (`MAX_LOG_BLEND`, `LOG_KNEE` in `OutRunVis.h`).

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
