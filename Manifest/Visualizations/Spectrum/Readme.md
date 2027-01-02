# Description

28 bar horizontal spectrum analyzer with decaying peaks.

48 Segements High per vu bar.

Segments use green,yellow,orange,red colour gradient like classic spectrum analyzers but fade grandual using a nice gradient.

round edges of vu segements, put a slight darker border on them to.

Horizontal gap of 1 segment between top of each bar and then one more segement for when peak hits max

default decay, 1 veritcal segment every 0.2 seconds

Segments should be semi transparent, 65% transparency (also decaying peaks should be 50% transparent).

# Data curation

Left and right channels are shown separately. Left channel on the left half of the screen, right channel on the right half.

14 bars for each side, covering low notes to high notes.

Use highest value from each bucket to set each vu bar.

# Controls

- `-` / `=`: reduce/ increase peak decay speed
- `g`: select gradient (start with built in gradient thats typical of LED VU meters (green, yellow, orange, red) then go through gradients in gradients.json)
- `s`: toggle stretch gradient across current base to current peak or base to max peak (current code)  

- `m`: rotate through stereo layouts (each side is read from left to right)
  - high to low, high to low
  - high to low, low to high (bass in the middle)
  - low to high, high to low (bass at the edges). This is the default

# Background

Default: Random Image

