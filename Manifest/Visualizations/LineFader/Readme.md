# about

Inspired by one of the milkdrop vis from winamp

# controls

- `,` / `.` : decrease/ increase fade per line. Each line is this much more transparent than the line below it. Min 2% per line, max 25% per line, increments of 1%. Default 10% per line (10 lines visible, the oldest 90% transparent)
- `-` / `=` : decrease/ increase scroll speed in units of pixels. min 1... max.. 50
- `m` : rotate through mirroring of spectrum
  - No mirror
  - Mirror with bass at edge of screen. left side = Spectrum, Right = Flipped spectrum. This would be the default
  - Alt Mirror with bass in centre, Left side = flipped spectrum, right side = Spectrum
- `g` : select gradient (start at plain white with no gradient then go through gradients in gradients.json)
- `s` : cycle gradient application style
  - Across Line
  - Solid Colour Cycle

# Design

Supports Backgound

info screen should show speed and if mirrored.

Use the spectrum (bins 0-223, the top 32 are dropped) to draw a smoothed (moving average, no sharp spikes, just do rolling average of 3)

Update will follow this pattern.

- take all existing lines, move up screen by set pixel amount
- fade all lines. The bottom line is solid, each line above it is one fade step more transparent until it has faded out
- Draw new line down bottom of screen.


# gradient application style

- Across Line : gradient applied across line from start to end
- Solid Colour Cycle : line is 1 solid colour, line changes to next step in the gradient, full rotation of gradient should complete in 5 seconds.