# Visualization: LineRacer

## Description

A 2D side-scrolling physics toy inspired by "Line Rider" and "Hill Climb Racing. 
The line riders hills should scroll from right to left.

A small buggy sitting usually in the middle of the screen slows down and speeds up to climb peaks. catching air (physics as applicable).

### 1. The Terrain

- The terrain is rolling manifestation of the song's percieved loudness. 
- The terrain sets the new line point (according to percieved loudness) on the far right edge of the screen.
- Once a point on the line is created, its height must never change. it simply scrolls to the left until off the screen.
- rolling hills + simple buggy, cycling day and night (full day cycle in ~3 min).

### 2. The Vehicle (The "Buggy")

- 2D arcadeish buggy.
- The vehicle is constantly affected by gravity.
* If the terrain drops faster than gravity pulls the car, the car catches "air."


* **AI Driver Behavior**:
* **Overshooting**: On downward slopes, the car gains speed and drifts toward the **right** side of the screen.
* **Lagging**: On steep upward climbs, the car loses momentum and drifts toward the **left** side of the screen. Car should show "straining / effort" use exhaust smoke to indicate and car front should lift slightly while back hunches like a car with shitty suspension being floored.
* car should accelerate or decelerate to keep roughly in the middle, the struggle is the charm.

### 3. Safety & Respawning

* **Left-Side Despawn**: If the terrain is too steep or the speed is too high and the car is pushed completely against the **left edge** of the screen, it must **despawn**.
* **Sky Respawn**: Upon despawning, the car immediately **respawns** at the horizontal center of the screen, dropping from the very top of the sky to land back on the terrain.

### 4. Aesthetics (Soft Pastel / Kawaii)

ideally we cycle through various palettes for a simple arcadish game asthetic.

## Controls

* `-` / `=`: Decrease/Increase the terrain scroll speed.
* `R`: Manually trigger a "Sky Respawn" (drops car from the center top).
* `spacebar`: DO A JUMP
