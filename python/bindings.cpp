// Makes the C++ game usable from Python, as a module called "ceometry".
// It only lists what Python is allowed to use; the rules stay in src/core/.
//
//   import ceometry
//   level = ceometry.Level("levels/first.level")
//   game = ceometry.Game(level)
//   game.step(True)      # one tick, holding jump
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>             // Turns a C++ list of numbers into a Python list
#include <pybind11/stl/filesystem.h>  // Lets Python pass a file path as text

#include <filesystem>

#include "Constants.hpp"
#include "Game.hpp"
#include "Level.hpp"
#include "Observation.hpp"
#include "Replay.hpp"

namespace py = pybind11;

// The name here must match the module's name in CMakeLists.txt.
// Each .def() adds one function that Python can call. A C++ exception, like a
// broken level file, turns into a Python RuntimeError by itself.
PYBIND11_MODULE(ceometry, module) {
    module.doc() = "The Ceometry Dash++ game rules, without a window.";
    // Constants
    module.attr("TICKS_PER_SECOND") = ticksPerSecond;
    module.attr("OBSERVATION_SIZE") = observationSize;

    // Make C++ enums usable in Python
    py::enum_<Status>(module, "Status")
        .value("PLAYING", Status::Playing)
        .value("DIED", Status::Died)
        .value("FINISHED", Status::Finished);

    py::enum_<PlayerMode>(module, "PlayerMode")
        .value("CUBE", PlayerMode::Cube)
        .value("SHIP", PlayerMode::Ship);

    // Level(path) loads the file, so Python doesn't need the block size or floor.
    py::class_<Level>(module, "Level")
        .def(py::init([](const std::filesystem::path& path) {
                 return Level::loadFromFile(path, blockSize, floorY);
             }),
             py::arg("path"))
        .def_property_readonly("starting_mode", &Level::getStartingMode);

    // A Game only borrows its level. keep_alive<1, 2> tells Python not to
    // delete the level (2) while the game using it (1) still exists.
    py::class_<Game>(module, "Game")
        // py::keep_alive: objects aren't deleted yet when nothing refers to it
        .def(py::init<const Level&>(), py::arg("level"), py::keep_alive<1, 2>()) 
        .def("reset", &Game::reset, "Start a new attempt.")
        .def("step", &Game::step, py::arg("jump_held"),
             "Advance one tick (1/240 s) and return the Status.") //
        // Read-only: Python can look at these but not change them.
        .def_property_readonly("status", [](const Game& game) {
            return game.getState().status;
        })
        .def_property_readonly("tick", [](const Game& game) {
            return game.getState().tick;
        })
        .def_property_readonly("scroll_x", [](const Game& game) {
            return game.getState().scrollX;
        })
        .def_property_readonly("player_y", [](const Game& game) {
            return game.getState().player.getY();
        })
        .def_property_readonly("mode", [](const Game& game) {
            return game.getState().player.getMode();
        })
        .def("observe", &observe,
             "What the AI sees: a list of OBSERVATION_SIZE numbers from -1 to 1.")
        .def_property_readonly("finish_x", &Game::getFinishX);

    py::class_<Replay>(module, "Replay")
        .def(py::init<>())
        .def_static("load", &Replay::loadFromFile, py::arg("path")) // Static function
        .def("save", &Replay::saveToFile, py::arg("path"))
        .def("record", &Replay::record, py::arg("jump_held"))
        .def("jump_held_at", &Replay::jumpHeldAt, py::arg("tick"))
        .def_property_readonly("tick_count", &Replay::getTickCount);
}
