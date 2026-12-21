Build command:
```
cmake -S . -B build
cmake --build build --target ceometry-dash -j 2
```

Run:
```
./build/ceometry-dash
```

Build & run:
```
cmake --build build --target ceometry-dash -j 2
./build/ceometry-dash
```

Commit history documents the progress that I made to build this.
# Ceometry Dash++

A C++20 and SDL3 platformer prototype. Hold Space or Up to jump; press R to
restart the current attempt. Press H to show or hide the red hitbox outlines.

Reach the green flag to complete the level. It is placed twelve grid cells
past the final object. A completion banner pauses gameplay; R starts a new
attempt. The first level uses singles, doubles, and broad one-cell steps.

## Build and run

```bash
cmake -S . -B build
cmake --build build --target ceometry-dash -j 2
./build/ceometry-dash
```

The default level is `levels/first.level` beside the executable. CMake copies
the project's `levels/` directory there whenever you build the game, so the
default works even when launched from another working directory.

To load a particular file, pass its path:

```bash
./build/ceometry-dash levels/first.level
```

Relative paths are relative to your terminal's working directory. With an
explicit source-file path, you can edit the level and relaunch immediately;
no rebuild is needed. R resets the attempt using the already-loaded objects;
it does not reread the file.

## Ship practice level

`levels/ship_test.level` is a short flight course with a wide corridor, four
alternating floor and ceiling pillars, and two floor spikes. Leave room to
brake: holding Space or Up accelerates upward, and releasing accelerates
downward, so the ship takes time to reverse direction.

The file begins with `start ship`, so it starts in ship mode. Run:

```bash
cmake --build build --target ceometry-dash -j 2
./build/ceometry-dash levels/ship_test.level
```

The course takes about eleven seconds. Climb over the floor pillars and
descend below the ceiling pillars. Hitting a pillar's side or a spike plays
the death animation and restarts the attempt. The floor and block tops are
safe landing surfaces, and in ship mode the roof and block undersides are
safe too: the ship stops and slides along them. A cube still dies if it
jumps into the underside of a block. Press R to restart
manually; both restart paths restore the level's starting mode.

Reach the green flag to finish. This course uses the current prototype ship
physics and square graphic.

## Portal test level

```bash
cmake --build build --target ceometry-dash -j 2
./build/ceometry-dash levels/portal_test.level
```

This clear test area has a cube gate, a ship gate, and another cube gate.
Green gates select cube mode; blue gates select ship mode. Touching a gate
changes movement mode while preserving position and vertical momentum.
The mode label at the top left shows which controls are active.

Each gate activates once per attempt and turns gray after use. R and death
reset every gate and restore the level's starting mode. The gates are not solid and
do not cause damage. Overlapping gates activate in file order if touched
in the same physics step. The finish flag also accounts for portal positions.

## Skyline Sprint level

```bash
cmake --build build --target ceometry-dash -j 2
./build/ceometry-dash levels/skyline_sprint.level
```

An original level of about 38 seconds that uses both modes. A cube warm-up
with steps and platforms leads into a ship section: fly over floor pillars,
under ceiling pillars, through a doorway, and over floor spikes. A
full-height cube portal then returns to cube mode for a harder finish: jump
straight onto two-cell-tall towers and clear triple spikes.

## Level file format

Each nonempty line describes one object:

```text
type column row width height
```

- `type` is `block`, `spike`, `portal_cube`, or `portal_ship`.
- All four numbers are in grid cells; one cell is currently 40 pixels.
- `column` is the left edge, measured rightward from the level's origin.
- `row` is the bottom edge, measured upward from the floor. Row 0 rests on it.
- Width and height must be positive. Coordinates must be nonnegative.
- Decimal values such as `37.5` are allowed.
- Blank lines and `#` comments, including comments after an object, are allowed.

One optional line sets the mode every attempt starts in:

```text
start ship    # or: start cube
```

Without a `start` line the level starts in cube mode. A second `start` line,
or a mode other than `cube` or `ship`, is an error.

For example:

```text
# A two-cell-tall block and a spike resting on top of it.
block 10 0 1 2
spike 10 2 1 1

# Three adjacent spikes on the floor.
spike 20 0 1 1
spike 21 0 1 1
spike 22 0 1 1

# A ship portal, then a cube portal; each is one cell wide and three tall.
portal_ship 40 0 1 3
portal_cube 100 0 1 3
```

The loader converts these to pixels with:

```text
x = column * blockSize
y = floorY - (row + height) * blockSize
widthPixels = width * blockSize
heightPixels = height * blockSize
```

An invalid line stops loading and reports the file name, line number, and
reason in the terminal. The format describes the starting mode, blocks, spikes, and mode portals;
player physics, floor height, and scrolling speed remain configured in C++.

`include/Level.hpp` owns vectors of blocks, spikes, and portals, and `src/core/Level.cpp`
reads the file. Vectors allow different levels to have different object counts.
