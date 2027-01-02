# LineRacer - Agent Manifest

Derived from [Readme.md](Readme.md). Name: `lineracer` / `lr`, index 5 (number key 6).

A 2D side-scrolling physics toy: hills made from the song's loudness scroll right to left, and a small AI driven buggy tries to stay in the middle of the screen. Simplicity first: flat colour shapes only, no sprites or textures. Aesthetics come later.

## Controls
| Key | Action |
| --- | --- |
| `-` / `=` | Terrain scroll speed down / up (50-250%, step 10, default 100%) |
| `R` | Sky respawn: drop the buggy from the top centre |
| `Space` | Jump, only when the wheels are on the ground |

Only the scroll speed is saved (`lrSpeed`). `CTRL+D` resets it.

## Units
Distances are in screen heights (`1.0` = window height, `y = 0` at the bottom), so the physics does not depend on resolution.

## Terrain
- A line of points spaced `0.01` apart. At 100% speed it scrolls left at `0.3` per second.
- A new point is created just past the right edge. **Its height never changes**, it only scrolls left until off screen.
- **Perceived loudness**: A-weighted energy of the raw spectrum (all new `History` frames since the last render), in dB. Bin frequency assumes 48 kHz. `AudioData` is never modified.
- **Relative height**: the loudness is placed inside the range of the last 10 seconds (at least 12 dB wide). The middle of the range is the middle height, so hills appear at any volume.
- Height runs from `0.12` (quiet) to `0.55` (loud), with two stages of smoothing so hills roll instead of spiking. Downhill is smoothed half as much, which gives drop-offs to jump from.
- Slopes are limited. Falls: `1.6` per unit of distance. Rises: `0.55 + 0.9 * scroll speed`, so faster scrolling allows steeper climbs.
- **Silence** (`playing` false, which the engine sets after 0.2s without sound, or below -40 dB): the ground goes flat at `0.12` and the buggy keeps cruising.

## Buggy
- Always under gravity. Physics runs in fixed 1/240s steps.
- **AI driver**: aims to hold the horizontal centre. Engine and brake strength are limited, so it drifts right on downhills and lags left on steep climbs.
- **Catching air**: when the ground falls away faster than gravity pulls the buggy, and the gap would be more than the suspension can reach, it leaves the ground.
- **Rotation**: on the ground it follows the slope. In the air it keeps the spin it left the ground with, while the driver weakly tries to level out to match the ground below.
- **Crash**: landing more than 60 degrees off the slope of the ground is a crash, and the buggy respawns. It can flip. Dropping from the sky never counts as a crash.
- **Effort**: when climbing at full throttle the nose lifts, the back squats and the exhaust puffs smoke.

## Respawn
Respawns happen **rarely**: only brutal climbs, high scroll speed or a bad landing.
- Pushed against the **left edge**: despawn and respawn.
- Completely off the **right edge**: despawn and respawn.
- `R`, or a crash.

The buggy reappears at the horizontal centre, above the top of the screen, and falls back onto the terrain. A crash or despawn leaves a puff of smoke.

## Day / night and palettes
- A full day takes 3 minutes. The visualization starts in the morning.
- Sun by day, moon and stars by night.
- Three soft pastel palettes, each with day and night colours. The next palette fades in around midnight (one per day).

## Background images
- `F6` on: the shared background image is drawn behind the terrain. No sky, sun, moon or stars; the image is darkened at night so the cycle still shows.
- `F6` off: the pastel sky.

The background is on by default, so press `F6` to see the sky. The choice is remembered.
