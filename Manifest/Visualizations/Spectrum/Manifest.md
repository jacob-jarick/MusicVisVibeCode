# Spectrum Visualization Manifest

Derived from [Readme.md](Readme.md). Name: `spectrum`, index 1 (number key 2). This was called Spectrum2 while an earlier 16 bar Spectrum existed.

## Overview
A high-resolution 28-bar horizontal spectrum analyzer with smooth gradients, rounded segments with borders, and decaying peaks.

## Visual Design

### Layout
- **Bars**: 28 vertical bars
- **Segments per Bar**: 48 segments (high resolution)
- **Bar Spacing**: 1 segment horizontal gap between bars
- **Rows**: the screen is 50 segment rows tall: 48 for the bar, one for the gap and one for the peak indicator, so the indicator is still on screen above a full bar
- **Peak Gap**: 1 empty row between the bar top and the peak indicator

### Segment Styling
- **Colors**: chosen with `G` and `S`, see Color Gradients below
- **Transparency**: 65% transparent (alpha = 0.35)
- **Shape**: Rounded edges for polished appearance
- **Border**: Slight darker border around each segment for definition

### Color Gradients
- `G` cycles: `LED Meter` (built in, default) then each gradient in the shared `gradients.json` in file order, then back to `LED Meter`.
- **LED Meter**: green (segments 1-12), fading to yellow (13-24), orange (25-36) and red (37-48).
- **File gradients** are used whole, exactly as written, first color at the bottom. With `"loop": false` the last color is at the top; otherwise the gradient ends on its first color (see `Manifest/Manifest.md`, Color Gradients).
- `S` switches what the gradient stretches over:
  - `Full Height` (default): the gradient covers all 48 segments, so a short bar only shows the bottom colors.
  - `Each Bar`: the gradient covers just the lit segments, so every bar shows all the colors. A bar with one segment shows the first color.
- The peak indicator is not part of the gradient.
- Persisted as `spectrumGradient` (-1 = LED Meter, 0..N-1 = index into the gradients list; an index that no longer exists falls back to -1) and `spectrumStretchToBar` (default false).

### Peak Indicators
- **Color**: the selected gradient's `peakColor`. Red for `LED Meter` and for a gradient without a `peakColor`
- **Transparency**: 50% transparent (alpha = 0.5)
- **Decay Rate**: Default 1 vertical segment every 0.2 seconds (5 segments/second)
- **Behavior**: Persist at maximum reached level and gradually decay

### Background Support
- **Default**: Random image from Backgrounds folder
- **Behavior**: The shared background rules apply (see `Manifest/Manifest.md`, Backgrounds)

## Data Curation

### Frequency Range
- Stereo data: `Left.VolumeAdjusted` and `Right.VolumeAdjusted`, 256 log spaced buckets from 40 Hz to 18 kHz (see `Manifest/Manifest.md`, Stereo data)
- The top end is set by that range, so no buckets are trimmed

### Bucket Distribution
- 14 bars per channel, each covering about 18 of the 256 buckets
- Each bar displays the maximum value from its buckets
- Left half of the screen is the left channel, right half the right channel

## Controls (Visualization-Specific)

### Decay Speed
- `-` (Minus): Decrease peak decay speed (step 0.5, floor 0.1 segments/second)
- `=` (Equals): Increase peak decay speed (step 0.5, ceiling 20 segments/second)

### Gradient
- `G`: Cycle gradient
- `S`: Switch gradient stretch (Full Height / Each Bar)

### Stereo Layouts
`M` cycles (read each half from left to right). There is no mono or mirrored mode:

| Layout | Left half | Right half |
| --- | --- | --- |
| `High to Low \| High to Low` | treble to bass | treble to bass |
| `High to Low \| Low to High` | treble to bass | bass to treble (bass in the middle) |
| `Low to High \| High to Low` (default) | bass to treble | treble to bass (bass at the edges) |

- No extra gap between the halves.
- Persisted as `spectrumStereoLayout` (0, 1, 2 in the order above). Default `2`. The decay speed is persisted as `spectrumDecayRate`.

## Info Display Requirements

When Info Overlay is shown, display:
- Current decay rate (segments per second)
- Current stereo layout, as named in the table above
- Current gradient: `LED Meter` or the gradient name
- Current stretch: `Full Height` or `Each Bar`

## Technical Implementation Notes

### Rendering Strategy
- Use DirectX 11 for efficient rendering
- Render segments as rounded rectangles with borders
- Apply color gradients smoothly across segment ranges
- Use alpha blending for transparency effects

### Data Processing
- Use `Left.VolumeAdjusted[256]` and `Right.VolumeAdjusted[256]` for input data
- Apply bucketing: 256 buckets → 14 bars per channel
- Scale normalized values to 48 segments (multiply by 48)
- Track peak values per bar with time-based decay

### Performance Considerations
- Batch all segment quads for single draw call
- Reuse vertex buffer with D3D11_MAP_WRITE_DISCARD
- Minimize state changes during rendering

## Integration
- Must be registered in visualization list as index 1
- Must respond to all global controls
- Must work seamlessly with background system
- Help text must display both global and vis-specific controls
