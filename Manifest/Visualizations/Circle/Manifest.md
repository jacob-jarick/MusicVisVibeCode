# Circle Visualization - Technical Specification

## Overview
A circular spectrum visualization inspired by Milkdrop from Winamp. Features a rotating circle made from mirrored spectrum data with advanced feedback effects including fade, blur, and zoom-out.

## Visual Design

### Circle Geometry
- **Position**: Centered on screen
- **Spectrum Data**: 128 samples, taken from bins 0-254 (every second bin of the 256)
- **Mirroring**: Always mirrored (ABCCBA pattern) - similar to LineFader mirror mode. The 128 samples go once around the circle, then the same samples in reverse for a second lap, so the shape is mirrored. The closing segment of each lap repeats its last sample (the index is clamped, never read past the array), so both laps join at the seams
- **Smoothing**: Apply 3-sample rolling average to prevent sharp spikes
- **Rotation**: Continuous rotation at configurable speed (degrees per frame)

### Rendering Pipeline
1. Apply fade to the previous frame (everything except the background) by fade percentage
2. Apply blur by blur percentage
3. Apply centered zoom by zoom percentage (direction from `z`)
4. Advance the colour cycle and pick the circle color for this frame
5. Draw the new circle at the current rotation angle

### Effects Implementation
- Use DirectX Texture Feedback Loop (or most efficient alternative)
- Rotate the circle geometry, not the texture
- Background rendering independent from effects chain
- Blur: the feedback pass runs a 3x3 box blur over the sampled history and mixes it in by `m_blurRate / 100` per frame, so the softness accumulates frame over frame like the fade does. 0% is off (mix 0, the sample is used untouched).

### Color Gradients

- Uses the shared `gradients.json` (see `Manifest/Manifest.md`, Color Gradients).
- The circle is one solid color each time it is drawn (a colored outline with a white core line); it just changes as the cycle works through the colors.
- `G` cycles the colour source: `Rainbow` (default), then each gradient in `gradients.json` in file order, then back to `Rainbow`.
- `Rainbow` is the built-in HSV cycle: hue 0-360, saturation 0.8, value 1.0.
- Pace: the colour cycle advances `1/720` per frame (0.5 hue degrees per frame), so a full rotation takes 720 frames = 12 seconds at 60fps. Gradients from `gradients.json` use the same pace.
- Persisted as `circleGradient` (-1 = Rainbow, 0..N-1 = index into the gradients list). Default `-1`. An index that no longer exists after editing `gradients.json` falls back to `-1` when loading.

## Audio Data
- **Primary Source**: SpectrumNormalized[256] or SpectrumHighestSample[256]
- **Smoothing**: 3-sample rolling average
- **Peak Mode**: Toggle between inside and outside of circle

## Controls

### Main Controls
Inherits all main controls from parent application

### Visualization-Specific Controls
| Key | Action | Range | Increment | Default |
|-----|--------|-------|-----------|---------|
| `,` / `.` | Decrease/Increase fade % | 0-5% | 0.05% | 1% |
| `-` / `=` | Decrease/Increase zoom-out % | 0-5% | 0.05% | 1% |
| `;` / `'` | Decrease/Increase blur % | 0-10% | 0.05% | 1% |
| `k` / `l` | Decrease/Increase rotation speed | -1.5° to 1.5° | 0.1° | 0.1° |
| `m` | Cycle peaks: Inside -> Outside -> Both | N/A | N/A | Inside |
| `z` | Toggle zoom direction (In / Out) | N/A | N/A | In |
| `p` | Toggle fill mode (line / filled) | N/A | N/A | Line |
| `g` | Cycle colour source (Rainbow, then gradients in `gradients.json`) | N/A | N/A | Rainbow |

Note: 0 degrees = no rotation

## Info Screen Display
When info screen is active (key `F2`), display:
- Peaks mode: "Inside", "Outside" or "Both"
- Fade percentage: "Fade: X.XX%"
- Zoom percentage: "Zoom: X.XX%"
- Blur percentage: "Blur: X.XX%"
- Rotation speed: "Rotation: X.X°"
- Zoom direction: "In" or "Out"
- Fill mode: "On" or "Off"
- Colour source: `Rainbow` or the gradient name, as `Gradient: X`

## Configuration Persistence
All visualization-specific settings are saved to and loaded from the user config file as:
- `circleFadeRate` (float, 0.0-5.0, default 1.0)
- `circleZoomRate` (float, 0.0-5.0, default 1.0)
- `circleBlurRate` (float, 0.0-10.0, default 1.0)
- `circleRotationSpeed` (float, -1.5 to 1.5, default 0.1)
- `circlePeakMode` (int, 0 = Inside, 1 = Outside, 2 = Both, default 0)
- `circleZoomOut` (bool, default false = zoom in)
- `circleFillMode` (bool, default false = line only)
- `circleGradient` (int, -1 = Rainbow, 0..N-1 = index into the gradients list, default -1)

## Technical Requirements

### DirectX Implementation
- Support background rendering
- Implement efficient texture feedback loop
- Handle rotation via geometry transformation
- Colour cycle: HSV rainbow (`Rainbow`), or the selected gradient sampled through the shared `GradientLibrary`

### Performance Considerations
- Optimize blur and zoom operations
- Minimize texture copies
- Efficient spectrum data smoothing

### Integration
- Register in visualization factory
- Add to CLI --vis option as "circle"
- Include in disable menu system
- Follow existing visualization interface pattern

## Code Organization
- Header: `src/visualizations/CircleVis.h`
- Implementation: `src/visualizations/CircleVis.cpp`
- Inherits from base Visualization class
- Implements all required virtual methods
