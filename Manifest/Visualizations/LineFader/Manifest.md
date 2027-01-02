# LineFader Visualization Manifest

## Overview
A scrolling spectrum visualization inspired by Milkdrop visualizations from Winamp. Lines of spectrum data scroll up the screen, fading as they age, creating a trailing history effect.

## Visual Design

### Data Source
- Stereo data: `Left` and `Right`, 256 log spaced buckets each (see `Manifest/Manifest.md`, Stereo data)
- Applies smoothing via rolling average of 3 samples to avoid sharp spikes

### Weighting
`W` cycles which field is drawn, so they can be compared on the same song:

| Mode | Field | What it does |
| --- | --- | --- |
| `Volume Adjusted` (default) | `VolumeAdjusted` | no frequency weighting |
| `As Heard` | `AsHeard` | A-weighted: much less bass |
| `Treble Lifted` | `TrebleLifted` | +3 dB per octave: evens the picture out |

- Persisted as `lfWeighting` (0, 1, 2 in the order above). Default `0`.
- Temporary comparison: once a weighting is chosen the other one is removed.

### Rendering Behavior

**Per Frame Update:**
1. **Scroll**: Every line moves up by the scroll speed in pixels (line *k* sits `k * scrollSpeed` pixels above the bottom)
2. **Fade**: Each line is more see-through the older it is: line 1 is opaque, line 2 is one fade step more transparent, and so on until the line is fully transparent
3. **Draw New Line**: Draw a fresh spectrum line at the bottom of the screen

### Trail and Fade

- The trail keeps the last 50 spectrum lines in a buffer (no off-screen textures) and redraws them every frame, oldest first so the newest line is on top.
- Line *k* (0 = newest) is drawn `k * scrollSpeed` pixels above the bottom, so scrolling is a true move up by a set pixel amount.
- Line *k* is drawn with alpha `1 - k * fadeStep`: each line is one step more transparent than the line below it. Faded lines become transparent (the background shows through) and keep their color instead of getting darker.
- Default `fadeStep = 0.10` (10% per line): lines are 100%, 90% ... 10% opaque, so 10 lines are visible and the oldest is 90% transparent.
- Persisted as `lfFadeStep` (0.02 - 0.25). Default `0.10`.

### Stereo Layouts
The left half of the screen is always the left channel and the right half the right channel. There is no mono or mirrored mode. `M` cycles (read each half from left to right):

| Layout | Left half | Right half |
| --- | --- | --- |
| `High to Low \| High to Low` | treble to bass | treble to bass |
| `High to Low \| Low to High` | treble to bass | bass to treble (bass in the middle) |
| `Low to High \| High to Low` (default) | bass to treble | treble to bass (bass at the edges) |

- No gap between the halves: the two ends are joined so it reads as one line.
- Persisted as `lfStereoLayout` (0, 1, 2 in the order above). Default `2`.
- Decided in discussion; `Readme.md` still describes mirroring. This spec wins until the Readme is updated.

### Background Support
Yes - visualization supports background images as per global specification.

### Color Gradients

- Uses the shared `gradients.json` (see `Manifest/Manifest.md`, Color Gradients).
- `G` cycles the gradient: `Plain White` (no gradient) then each gradient in `gradients.json` in file order, then back to `Plain White`.
- `Plain White` draws the line as a solid white stroke (the light blue outline is gone).
- With a gradient selected, the line core takes the gradient color and the outer stroke takes a darker shade of the same color (55% brightness).
- Gradient position follows the bucket index: `t = bucket / 255`, so bass is at `t = 0`, and both channels use the same colors.
- Persisted as `lfGradient` (-1 = Plain White, 0..N-1 = index into the gradients list). Default `-1`. An index that no longer exists after editing `gradients.json` falls back to `-1` when loading.

### Gradient Styles

- `S` cycles the style (persisted as `lfGradientStyle`, 0 = Across Line, 1 = Solid Colour Cycle). Default `0`.
- **Across Line**: the gradient runs along the line - `t = bucket / 255`, so bass is at `t = 0`.
- **Solid Colour Cycle**: each line is one solid color, taken from the gradient when the line was drawn. A full rotation of the gradient takes 5 seconds (`phase += deltaTime / 5`), so the trail changes color as it goes.
- The style has no effect on `Plain White`.

## Controls (Visualization-Specific)

- `,` (Comma): Decrease fade step by 1% per line
- `.` (Period): Increase fade step by 1% per line
- `-` (Minus): Decrease scroll speed by 1 pixel
- `=` (Equals): Increase scroll speed by 1 pixel
- `M`: Cycle stereo layouts
- `W`: Cycle weighting (Volume Adjusted → As Heard → Treble Lifted → repeat)
- `G`: Cycle gradient (Plain White → each gradient in `gradients.json` in file order → back to Plain White)
- `S`: Cycle gradient style (Across Line → Solid Colour Cycle → repeat)

**Fade Step Range**:
- Minimum: 2% per line (longest trail, 50 lines)
- Maximum: 25% per line (shortest trail, 4 lines)
- Default: 10% per line (10 lines visible, oldest 90% transparent)
- Increment: 1%

**Scroll Speed Range**:
- Minimum: 1 pixel per frame
- Maximum: 50 pixels per frame
- Default: 5 pixels per frame

## Info Display Requirements

When Info Overlay is shown, display:
- Current scroll speed (in pixels)
- Current fade step as percentage per line (e.g. `10% per line`)
- Current stereo layout, as named in the table above
- Current weighting: `Volume Adjusted`, `As Heard` or `Treble Lifted`
- Current gradient name, or `Plain White` when no gradient is selected
- Current gradient style as the code prints it: `Across Line` or `Solid Colour Cycle`

## Technical Implementation Notes

### Smoothing Algorithm
Apply a rolling average of 3 samples:
```
smoothed[i] = (spectrum[i-1] + spectrum[i] + spectrum[i+1]) / 3
```
Handle edge cases (i=0 and i=255) appropriately. Each channel is smoothed on its own.

### Line Scrolling
- Keep the last 50 smoothed spectrum lines in a buffer (`std::deque<Line>`, newest first)
- Each frame push the new line and drop anything past 50
- Line *k* (0 = newest) is drawn `k * scrollSpeed` pixels above the bottom

### Fading Strategy
- Linear fade by line age: `alpha = 1 - k * fadeStep`
- Drawn with normal alpha blending, so lines become see-through instead of darker
- Lines are skipped once their alpha reaches 0

### Performance Considerations
- One dynamic vertex buffer, reused every frame (no per-frame allocations)
- About 6,130 vertices per line, so 10 lines is ~61k of the 400k buffer (50 lines ~307k)
- Render smoothed spectrum data for visual appeal

## Data Usage
- Primary data source: `Left` / `Right`, field chosen by `W`
- The stereo data has no raw form, so `useNormalized` does not apply
- `playing` is not used to pause updates - the bottom line keeps being drawn, silence just gives a flat line

## Integration
- Must be registered in visualization list
- Must respond to all global controls
- Must display proper help text when 'H' is pressed
- Must work seamlessly with background system
