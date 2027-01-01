# LineFader Visualization Manifest

## Overview
A scrolling spectrum visualization inspired by Milkdrop visualizations from Winamp. Lines of spectrum data scroll up the screen, fading as they age, creating a trailing history effect.

## Visual Design

### Data Source
- Uses bins 0-223 (the top 32 bins are not drawn)
- Applies smoothing via rolling average of 3 samples to avoid sharp spikes

### Rendering Behavior

**Per Frame Update:**
1. **Scroll**: Move all existing lines upward by a configurable pixel amount (scroll speed)
2. **Fade**: Gradually fade all existing lines, with oldest lines (highest on screen) being darkest
3. **Draw New Line**: Draw a fresh spectrum line at the bottom of the screen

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

## Controls (Visualization-Specific)

- `,` (Comma): Decrease fade rate by 0.05%
- `.` (Period): Increase fade rate by 0.05%
- `-` (Minus): Decrease scroll speed by 1 pixel
- `=` (Equals): Increase scroll speed by 1 pixel
- `M`: Cycle through mirroring modes (No Mirror → Bass at Edges → Bass in Center → repeat)
- `G`: Cycle gradient (Plain White → each gradient in `gradients.json` in file order → back to Plain White)

**Fade Rate Range**:
- Minimum: 0.05% per frame (slowest fade, longest trails)
- Maximum: 0.50% per frame (fastest fade, shortest trails)
- Default: 0.50% per frame
- Increment: 0.05%

**Scroll Speed Range**:
- Minimum: 1 pixel per frame
- Maximum: 50 pixels per frame
- Default: 5 pixels per frame

## Info Display Requirements

When Info Overlay is shown, display:
- Current scroll speed (in pixels)
- Current fade rate (as percentage)
- Current mirroring mode as the code prints it: `None`, `Bass at Edges` or `Bass in Center` (order 0 = None, 1 = Bass at Edges, 2 = Bass in Center)
- Current gradient name, or `Plain White` when no gradient is selected

## Technical Implementation Notes

### Smoothing Algorithm
Apply a rolling average of 3 samples:
```
smoothed[i] = (spectrum[i-1] + spectrum[i] + spectrum[i+1]) / 3
```
Handle edge cases (i=0 and i=255) appropriately.

### Line Scrolling
- Maintain a texture or buffer of previous lines
- Each frame, shift content upward by scroll speed
- Apply fading to existing content
- Draw new line at bottom

### Fading Strategy
- Linear or exponential fade based on line age
- Oldest lines should be nearly invisible
- Suggest fade rate that makes lines disappear before reaching top of screen at typical scroll speeds

### Performance Considerations
- Reuse buffers/textures where possible
- Consider using shader for efficient scrolling and fading operations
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
