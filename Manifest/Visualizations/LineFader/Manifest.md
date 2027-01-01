# LineFader Visualization Manifest

## Overview
A scrolling spectrum visualization inspired by Milkdrop visualizations from Winamp. Lines of spectrum data scroll up the screen, fading as they age, creating a trailing history effect.

## Visual Design

### Data Source
- Uses bins 0-223 (the top 32 bins are not drawn)
- Applies smoothing via rolling average of 3 samples to avoid sharp spikes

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

### Spectrum Mirroring Modes
Three mirroring modes, cycled via the 'M' key:

1. **No Mirror**: Single spectrum drawn across full width
2. **Mirror - Bass at Edges** (Default):
   - Left half: Normal spectrum (bass on left edge)
   - Right half: Flipped spectrum (bass on right edge)
   - Creates symmetry with bass at screen edges
3. **Alt Mirror - Bass in Center**:
   - Left half: Flipped spectrum (bass in center)
   - Right half: Normal spectrum (bass in center)
   - Creates symmetry with bass in screen center
- Persisted as `lfMirrorMode` (0 = None, 1 = Bass at Edges, 2 = Bass in Center). Default `1` (Bass at Edges) - both the class default and `Config::lfMirrorMode` / `Config::Reset`.

### Background Support
Yes - visualization supports background images as per global specification.

### Color Gradients

- Uses the shared `gradients.json` (see `Manifest/Manifest.md`, Color Gradients).
- `G` cycles the gradient: `Plain White` (no gradient) then each gradient in `gradients.json` in file order, then back to `Plain White`.
- `Plain White` draws the line as a solid white stroke (the light blue outline is gone).
- With a gradient selected, the line core takes the gradient color and the outer stroke takes a darker shade of the same color (55% brightness).
- Gradient position follows the bin index: `t = bin / 223`, so bass is at `t = 0`, and both halves of a mirrored line use the same colors.
- Persisted as `lfGradient` (-1 = Plain White, 0..N-1 = index into the gradients list). Default `-1`. An index that no longer exists after editing `gradients.json` falls back to `-1` when loading.

### Gradient Styles

- `S` cycles the style (persisted as `lfGradientStyle`, 0 = Across Line, 1 = Solid Colour Cycle). Default `0`.
- **Across Line**: the gradient runs along the line - `t = bin / 223`, so bass is at `t = 0`.
- **Solid Colour Cycle**: each line is one solid color, taken from the gradient when the line was drawn. A full rotation of the gradient takes 5 seconds (`phase += deltaTime / 5`), so the trail changes color as it goes.
- The style has no effect on `Plain White`.

## Controls (Visualization-Specific)

- `,` (Comma): Decrease fade step by 1% per line
- `.` (Period): Increase fade step by 1% per line
- `-` (Minus): Decrease scroll speed by 1 pixel
- `=` (Equals): Increase scroll speed by 1 pixel
- `M`: Cycle through mirroring modes (No Mirror → Bass at Edges → Bass in Center → repeat)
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
- Current mirroring mode as the code prints it: `None`, `Bass at Edges` or `Bass in Center` (order 0 = None, 1 = Bass at Edges, 2 = Bass in Center)
- Current gradient name, or `Plain White` when no gradient is selected
- Current gradient style as the code prints it: `Across Line` or `Solid Colour Cycle`

## Technical Implementation Notes

### Smoothing Algorithm
Apply a rolling average of 3 samples:
```
smoothed[i] = (spectrum[i-1] + spectrum[i] + spectrum[i+1]) / 3
```
Handle edge cases (i=0 and i=255) appropriately.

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
- About 5,350 vertices per line, so 10 lines is ~54k of the 300k buffer (50 lines ~268k)
- Render smoothed spectrum data for visual appeal

## Data Usage
- Primary data source: `SpectrumNormalized[256]`, or the raw `Spectrum[256]` when `useNormalized` is false
- There is no `N` key: `useNormalized` is read from the config file only
- `playing` is not used to pause updates today - the bottom line keeps being drawn, silence just gives a flat line

## Integration
- Must be registered in visualization list
- Must respond to all global controls
- Must display proper help text when 'H' is pressed
- Must work seamlessly with background system
