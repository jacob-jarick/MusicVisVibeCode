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
| `Z` | Cycle spectrum balancing: `None` -> `Tilt` -> `Perceived Loudness` (default `Tilt`) |

Sample window per ridge line is `25 / speed` seconds: 0.5s at 50%, 0.25s at 100%, 0.1s at 250%.

## Terrain
- **Spectrum**: bin 0 is DC (the engine removes DC before the FFT, so it is always near zero) and is discarded; bins 1-223 are split into 24 roughly logarithmic buckets, peak value per bucket. The frequency gain comes from the `Z` balancing mode below (default: mild treble boost).
- **Layout**: flat road in the middle, hills mirrored on both sides. Treble next to the road, bass on the outer edge. Columns beyond the bass edge are scenery that repeats the buckets.
- **Motion**: always away from the viewer. The front ridge at the bottom of the screen is live; after each sample window it is committed and travels to the horizon.
- **Committed rows never change.** Rocky variation is seeded per row, so a ridge keeps its shape.
- **Silence**: `playing` false gives flat rows (the engine reports silence after 0.2s without sound).

## Spectrum balancing (`Z`)

`Z` cycles which frequencies the hills favour. The gain only scales OutRun's own per-bucket sample; the `AudioData` spectrum from the engine is never modified. Default is `Tilt`, and the mode is saved with the other OutRun settings.

| Mode | Per-bucket gain | Valley taper |
| --- | --- | --- |
| `None` | 1.0, no lift | off |
| `Tilt` (default) | `1 + 0.8 * i / (NUM_BUCKETS - 1)`: 1.0 on the bass bucket up to 1.8 on the top bucket (about +10 dB) | on |
| `Perceived Loudness` | `clamp(sqrt(f_i / f_bass), 1, GAIN_CAP)`: about +6 dB per octave, `GAIN_CAP = 8` (+36 dB) | on |

The gains multiply square rooted values, so in real loudness each is twice the dB figure the multiplier suggests.

- `i` is the bucket index (0 = bass, outer edge), `f_i` is the centre frequency of bucket `i` and `f_bass` the centre of bucket 0 (at 48 kHz bucket 0 is the single 94 Hz bin). Only the ratio matters, so bin centres can be used directly and the sample rate cancels.
- `Perceived Loudness` is the winamp style correction: it cancels the natural downward slope of music so a normal track reads roughly even instead of all-bass, then the valley taper keeps the bass as the tallest ridge. The gain saturates at `GAIN_CAP` from about 6 kHz up, where the top buckets are mostly empty anyway.
- The valley taper is the existing profile envelope: `0.15` at the road edge rising to `1.0` at the bass edge (smoothstep across the 24 hill columns). `None` switches off both the gain and the taper.
- The gain is applied before the `0..1` clamp, so the envelope stays the ceiling on a column's height. The height mapping is the same in every mode: `pow(level, 1.6) * MAX_HEIGHT * envelope * rock`, with the `S` height compression on top.
- Info overlay: `Balance: <mode>`. Help text: `Z: Cycle Spectrum Balance`.
- Config key: `orSpectrumBalance` (0 = None, 1 = Tilt, 2 = Perceived Loudness).

## Camera
- Tilt is a real rotation: the horizon, sky, sun / moon and stars move with it.
- The newest ridge stays at the bottom of the screen at any height or tilt.
- A higher camera draws further, so the terrain still reaches towards the horizon.
- Height and tilt are saved (`orCamHeight`, `orCamTilt`). `CTRL+D` is the global reset-all-settings key: it resets everything, not just the camera.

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
