# about

Inspired by one of the milkdrop vis from winamp.

A circle made from a mirrored spectrum line analyser (see linefader for the line example).

Circle in the centre of the screen.

The spectrum is always mirrored (like the mirror option in linefader). To be clear, reference mirror mode for linefader. It looks like this: ABCCBA, with the bass at one seam and the treble at the opposite seam.

Circle will slowly rotate.

# controls

- `,` / `.` : decrease/ increase fade percentage. Min 0% (off), max 5%, increments of 0.05%, default 1%
- `-` / `=` : decrease/ increase zoom percentage. Min 0% (off), max 5%, increments of 0.05%, default 1%
- `;` / `'` : decrease/ increase blur percentage. Min 0% (off), max 10%, increments of 0.05%, default 1%
- `k` / `l` : decrease/ increase rotation amount in degrees per frame. Min -1.5, max 1.5, increments of 0.1, default 0.1 (0 degrees = stopped)
- `m` : cycle peaks between inside of circle, outside and both (default inside)
- `z` : toggle zoom out / zoom in (default zoom in)
- `p` : toggle "fill in line" and "line no fill" (default no fill)
- `g` : select colour source (start on Rainbow, then go through the gradients in gradients.json)

# Design

Supports Background

info screen should show

- peaks inside / outside / both
- fade percentage
- zoom percentage
- zoom direction (in / out)
- blur percentage
- rotation amount
- fill on / off
- colour source (Rainbow or the gradient name)

Use the spectrum bins 0-254, every second bin (128 samples), drawn smoothed (moving average, no sharp spikes, just do rolling average of 3). The 128 samples go once around the circle, then the same samples in reverse for a second lap on top of the circle, which gives the ABCCBA mirror.

Use a Texture Feedback Loop in DirectX for zoom & fade & blur (or most efficient alternative). Each frame the previous frame (everything except the background) is faded, blurred and zoomed by the three percentages.

Update will follow this pattern.

- take entire screen (excluding background), which is last frame's result
- fade by fade percentage
- blur by blur percentage
- zoom by zoom percentage (centered zoom, direction from `z`)
- pick the circle colour (next step of the colour cycle)
- draw new circle (rotation advanced from previous position if rotation is not 0)

# gradients / colour cycle

The line is a single solid colour each time it is drawn (one coloured outline with a white core line), it just changes as it works through the gradient.

- `g` cycles the colour source: Rainbow (default) then each gradient in gradients.json then back to Rainbow
- Current pace (rainbow): the hue moves 0.5 degrees per frame, so a full 360 degree rotation of the colour takes 720 frames = 12 seconds at 60fps
- Gradients from gradients.json use the same pace: a full rotation of the gradient also takes 720 frames = 12 seconds at 60fps
