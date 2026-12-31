# Ceometry Dash++

[![CI](https://github.com/jsjiang2008/Ceometry-Dash-Plus-Plus/actions/workflows/ci.yml/badge.svg)](https://github.com/jsjiang2008/Ceometry-Dash-Plus-Plus/actions/workflows/ci.yml)

A rhythm-platformer inspired by Geometry Dash, written in C++20 with SDL3.
The game rules are kept separate from rendering so the same code can later
run headless, thousands of copies at a time on the GPU with CUDA, to train a
PyTorch agent to play it.

![Gameplay](assets/demo.gif)

## Features

- **Two game modes:** a cube that jumps, and a ship that flies with momentum.
  Portals switch between them mid-level.
- **Fixed-timestep physics** at 240 ticks per second, independent of frame
  rate, with VSync (and a 60 FPS fallback cap).
- **Text-based levels:** blocks, spikes and portals are described in plain
  files, so levels can be edited without recompiling.
- **Tests and CI:** GoogleTest tests cover player physics, level loading,
  collisions, whole attempts and real recorded runs, and GitHub Actions builds and tests every push.
- **No graphics in the game rules:** the core library is plain C++ with no SDL,
  so tests (and later a simulator and Python bindings) run without a window.

## Controls

| Key | Action |
|---|---|
| Space or Up | Jump (cube) / fly up (ship). Hold to keep jumping. |
| R | Restart the attempt |
| H | Show or hide hitboxes. Green is a block (safe to land on, but hitting the side kills you); red is a spike (any touch kills you). |
| S | Save a replay of the last attempt that ended (by dying or finishing) to `replays/` |

Reach the green flag at the end of the level to win. Touching a spike, or
the side of a block, restarts the attempt.

## Build and run

Requires CMake 3.21+ and a C++20 compiler. SDL3, GoogleTest and pybind11 are
downloaded automatically during the first configure. On Linux, SDL needs X11 or
Wayland development headers and the Python module needs Python's, e.g.
`sudo apt install libx11-dev libxext-dev python3-dev`. If you only want the game,
add `-DCEOMETRY_PYTHON=OFF` after the first command to skip the Python module.

```bash
cmake -S . -B build                                    # add -DCEOMETRY_PYTHON=OFF to skip Python
cmake --build build -j 4
./build/ceometry-dash                                  # plays levels/first.level
./build/ceometry-dash levels/skyline_sprint.level      # or pick a level
```

Both programs have a `--help` option that prints how to run them:

```bash
./build/ceometry-dash --help
./build/ceometry-sim --help
```

Builds default to Release (optimized). Run the tests with:

```bash
ctest --test-dir build --output-on-failure
```

### Using it from Python

The build also makes a Python module called `ceometry`. `PYTHONPATH=build` tells
Python where to find it:

```bash
PYTHONPATH=build python3 python/play_replay.py tests/data/skyline_sprint.level tests/data/skyline_sprint_win.replay
# Console output:
# FINISHED at tick 8880 (37.00 seconds)
```

In your own code, it looks like this:

```python
import ceometry

level = ceometry.Level("levels/first.level")
game = ceometry.Game(level)
while game.status == ceometry.Status.PLAYING:
    game.step(False)                # one tick, without holding jump
print(game.status, game.tick)       # Status.DIED 360
```

### Levels

| File | What it is |
|---|---|
| `levels/first.level` | Short cube level: single and double spikes, steps |
| `levels/ship_test.level` | Ship practice: floor and ceiling pillars |
| `levels/portal_test.level` | Cube → ship → cube portal test area |
| `levels/skyline_sprint.level` | About 37 seconds, both modes, ends with two-tall towers and triple spikes |

## Architecture

```
                      ┌──► ceometry-dash    SDL window, a human plays
ceometry_core  ───────┼──► ceometry-tests   GoogleTest, no window
(game rules, no SDL)  ├──► ceometry-sim     plays replays, no window
                      └──► Python module    runs the rules from Python, for RL training
```

- `include/`, `src/core/`: the game rules (`Game`, `GameState`,
  `Player`, `Level`, `Replay`, `Observation`, collisions). Built as the `ceometry_core` static library.
- `src/app/main.cpp`: the SDL game: window, input, game loop.
- `src/app/sim.cpp`: `ceometry-sim`, which plays a replay without a window.
- `src/render/`: `Renderer`, which draws the game and never changes it.
- `python/`: the pybind11 bindings, and a script that plays a replay.
- `tests/`: GoogleTest tests, run with CTest.
- `levels/`: level files, copied next to the executable on every build.
- `.github/workflows/ci.yml`: builds and tests on every push and pull request.

## What the AI sees

`observe()` turns the game into a fixed list of 68 numbers, all from -1 to 1:

- **Player (4):** height, vertical speed, on the ground or not, cube or ship
- **Each of the next 8 objects (8 each):** type (block, spike, cube portal or ship
  portal), where it starts and ends, how high it is and how tall it is

The full order and scaling are explained in `include/Observation.hpp`. From
Python, call `game.observe()`.

## Level format

Each line describes one object, in grid cells (one cell is 40 pixels):

```text
type column row width height
```

- `type` is `block`, `spike`, `portal_cube` or `portal_ship`.
- `column` is the left edge, counted from the start of the level.
- `row` is the bottom edge, counted up from the floor (row 0 sits on it).
- Width and height must be positive, coordinates nonnegative. Decimals such
  as `37.5` are allowed.
- Blank lines and `#` comments are ignored.
- An optional `start ship` (or `start cube`) line sets the starting mode.
  The default is cube.

```text
start cube

# A two-tall block with a spike on top
block 10 0 1 2
spike 10 2 1 1

# Triple spikes
spike 20 0 1 1
spike 21 0 1 1
spike 22 0 1 1

# Ship portal, then back to cube
portal_ship 40 0 1 3
portal_cube 100 0 1 3
```

The finish flag is placed automatically 8 cells after the last object.
A mistake in a level file stops loading and prints the file name, line
number and reason.

## Replay format

A replay is a text file that lists when jump was held during one attempt.
Time is counted in physics ticks (240 per second):

```text
ceometry-replay v1
ticks 1500
230 15
480 3
```

- The first line is the file type and format version.
- `ticks` is the length of the attempt.
- Each line after that is one jump press: the tick it started on, then how many
  ticks it was held. `230 15` means held from tick 230, for 15 ticks.

Positions aren't stored, because the same inputs on the same level always give
the same run. The file doesn't name its level, so play it back on the level it
was recorded on.

### Playing a replay with `ceometry-sim`

`ceometry-sim` plays a replay without opening a window and prints how it ended.
It's built together with the game. To use it:

1. Play the game and press S after an attempt ends. The replay is saved in
   `replays/`.
2. Run `ceometry-sim` with the level first, then the replay:

   ```bash
   ./build/ceometry-sim path/to/level-name.level path/to/replay-number.replay
   ```

Here's an example:

```bash
./build/ceometry-sim levels/first.level replays/first-1.replay
# Console output: 
# Died at tick 683 (2.84583 seconds)
```

Add `--bench` to also measure how fast the game rules run. It plays the replay
over and over for about 2 seconds, on one CPU thread:

```bash
./build/ceometry-sim --bench tests/data/skyline_sprint.level tests/data/skyline_sprint_win.replay
# Console output (Intel i7-11800H laptop):
# Finished at tick 8880 (37 seconds)
# Speed: 15.9291 million ticks per second (66371x real time, one thread)
```

## Roadmap

- [x] **Phase 0: playable prototype:** cube and ship, portals, level files
- [x] **Phase 1: engineering basics:** tests, CI, game rules separated from SDL
- [x] **Phase 2: headless simulation:** deterministic `step(state, action)`,
      replay files, a `ceometry-sim` runner
- [ ] **Phase 3: Python environment:** pybind11 bindings with a Gym-style API
- [ ] **Phase 4: first agent:** PPO in PyTorch on the CPU
- [ ] **Phase 5: CUDA:** thousands of games stepped in parallel on the GPU,
      checked against the CPU version and benchmarked
- [ ] **Phase 6: training at scale** on the GPU
- [ ] **Phase 7: backend:** REST API, database, Docker and a deployed demo

The commit history documents each step along the way.
