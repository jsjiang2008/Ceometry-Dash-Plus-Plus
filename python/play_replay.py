"""Play a replay from Python, like ceometry-sim does in C++.

Run it from the project folder:
    PYTHONPATH=build python3 python/play_replay.py LEVEL REPLAY
"""

# For testing:             1                     2                               3
# PYTHONPATH=build python3 python/play_replay.py tests/data/skyline_sprint.level tests/data/skyline_sprint_win.replay

import sys

import ceometry


def main():
    # sys.argv also counts the script's own name, so two files makes 3
    if len(sys.argv) != 3:
        print("Usage: PYTHONPATH=build python3 python/play_replay.py LEVEL REPLAY")
        return 1

    level = ceometry.Level(sys.argv[1])
    replay = ceometry.Replay.load(sys.argv[2])
    game = ceometry.Game(level)

    while game.status == ceometry.Status.PLAYING and game.tick < replay.tick_count:
        game.step(replay.jump_held_at(game.tick))

    seconds = game.tick / ceometry.TICKS_PER_SECOND
    print(f"{game.status.name} at tick {game.tick} ({seconds:.2f} seconds)")

    # A saved attempt always ends on its very last tick
    if game.status == ceometry.Status.PLAYING or game.tick != replay.tick_count:
        print(f"This replay doesn't match the level: it is {replay.tick_count} ticks long")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
