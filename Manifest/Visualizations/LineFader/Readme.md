# about

Inspired by one of the milkdrop vis from winamp

# controls

- `,` / `.` : decrease/ increase fade per line. Each line is this much more transparent than the line below it. Min 2% per line, max 25% per line, increments of 1%. Default 10% per line (10 lines visible, the oldest 90% transparent)
- `-` / `=` : decrease/ increase scroll speed in units of pixels. min 1... max.. 50
- `m` : rotate through stereo layouts (each side is read from left to right)
  - high to low, high to low
  - high to low, low to high (bass in the middle)
  - low to high, high to low (bass at the edges). This is the default
- `w` : rotate through how low and high notes are balanced
  - volume adjusted (default), no balancing
  - as heard, the way our ears hear it, with much less bass
  - treble lifted, high notes lifted so the picture looks more even
- `g` : select gradient (start at plain white with no gradient then go through gradients in gradients.json)
- `s` : cycle gradient application style
  - Across Line
  - Solid Colour Cycle

# Design

Supports Backgound

info screen should show speed, stereo layout and balance.

Left channel is drawn on the left half of the screen, right channel on the right half, joined in the middle with no gap.

Draw the spectrum smoothed (moving average, no sharp spikes, just do rolling average of 3)

Update will follow this pattern.

- take all existing lines, move up screen by set pixel amount
- fade all lines. The bottom line is solid, each line above it is one fade step more transparent until it has faded out
- Draw new line down bottom of screen.


# gradient application style

- Across Line : gradient applied across each side of the line from low notes to high notes
- Solid Colour Cycle : line is 1 solid colour, line changes to next step in the gradient, full rotation of gradient should complete in 5 seconds.