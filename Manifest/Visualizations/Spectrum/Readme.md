# Description

28 bar horizontal spectrum analyzer with falling peaks.

Each bar is 48 segments high.

Segments have rounded edges and a slightly darker border.

Segments are see-through (65%), and the falling peaks are too (50%).

Above each bar is a peak that falls slowly, with a gap of 1 segment below it. There is room at the top of the screen so the peak can still be seen when a bar is full.

By default a peak falls 1 segment every 0.2 seconds.

# Data curation

Left and right channels are shown separately. Left channel on the left half of the screen, right channel on the right half.

14 bars for each side, covering low notes to high notes.

Use highest value from each bucket to set each vu bar.

# Colours

The built in colours go from green to yellow, orange and red, like the lights on a volume meter. The colours blend smoothly.

Any gradient in gradients.json can be used instead, exactly as it is written in the file.

A gradient can fit the bars in two ways:

- full height (default): the gradient covers the whole height, so short bars only show the first colours
- each bar: the gradient is squeezed into each bar, so every bar shows all the colours

The falling peak uses the `peakColor` of the gradient from `gradients.json`. It is red for the built in colours, or if a gradient has no `peakColor`.

# Controls

- `-` / `=`: make the peaks fall slower / faster
- `g`: next gradient (starts on the built in colours, then goes through gradients.json)
- `s`: switch between full height and each bar
- `m`: rotate through stereo layouts (each side is read from left to right)
  - high to low, high to low
  - high to low, low to high (bass in the middle)
  - low to high, high to low (bass at the edges). This is the default

# Background

Default: Random Image

