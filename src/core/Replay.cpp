#include "Replay.hpp"

#include <fstream>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>

#include "Constants.hpp"

// A replay file looks like this:
//
//   ceometry-replay v1    file type and format version
//   ticks 1500            length of the recording
//   230 15                first number is when the jump starts: starts at tick 230 , second number is for how many ticks: 15 ticks
//   480 3
//
// Only the presses are listed, which keeps the file short and easy to read.
// Every tick not covered by one of these lines means jump wasn't held.

namespace {

const std::string header = "ceometry-replay v1";

// One hour. Stops a broken file from asking for a huge amount of memory.
constexpr long long maxTicks = 60LL * 60 * ticksPerSecond;

}  // namespace

void Replay::record(bool jumpHeld) {
    inputs.push_back(jumpHeld);
}

void Replay::clear() {
    inputs.clear();
}

bool Replay::jumpHeldAt(std::size_t tick) const {
    return tick < inputs.size() && inputs[tick];
}

void Replay::saveToFile(const std::filesystem::path& path) const {
    // Don't write a file that loadFromFile() would refuse.
    if (inputs.size() > static_cast<std::size_t>(maxTicks)) {
        throw std::runtime_error("Replay is too long to save (over one hour)");
    }

    std::ofstream file(path);
    if (!file) {
        throw std::runtime_error("Cannot create replay file: " + path.string());
    }
    file.imbue(std::locale::classic());  // Write in plain digits, no commas (1500 not 1,500)

    file << header << '\n';
    file << "ticks " << inputs.size() << '\n';

    std::size_t tick = 0;
    while (tick < inputs.size()) {
        if (inputs[tick] == false) {
            ++tick;
            continue;
        }

        // Found the start of a press. Move forward until it ends.
        const std::size_t start = tick;
        while (tick < inputs.size() && inputs[tick]) {
            ++tick;
        }
        file << start << ' ' << tick - start << '\n';
    }

    // Close() writes out anything still in the buffer.
    // Check for errors before returning.
    file.close();
    if (!file) {
        throw std::runtime_error("Error writing replay file: " + path.string());
    }
}

Replay Replay::loadFromFile(const std::filesystem::path& path) {
    std::ifstream file(path);
    if (!file) {
        throw std::runtime_error("Cannot open replay file: " + path.string());
    }

    std::string line;
    int lineNumber = 0;

    const auto fail = [&](const std::string& message) {
        throw std::runtime_error(path.string() + ":" +
                                 std::to_string(lineNumber) + ": " + message);
    };

    // Read the next line. False at the end of the file.
    const auto nextLine = [&]() {
        ++lineNumber;
        if (!std::getline(file, line)) {
            return false;
        }
        // Files edited on Windows can have an extra \r at the end of each line.
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        return true;
    };

    // The first line must be the header, or this isn't a replay we can read.
    if (!nextLine() || line != header) {
        fail("Expected first line: " + header);
    }

    // The numbers are signed so that "-5" is caught as negative. Reading it
    // into an unsigned type would quietly turn it into a huge number.
    std::string word;
    std::string extra;
    long long tickCount = 0;

    // There must be a second line, which holds the tick count.
    if (!nextLine()) {
        fail("Expected: ticks count");
    }
    std::istringstream tickFields(line);
    tickFields.imbue(std::locale::classic());
    // The line must be the word "ticks" and then a number.
    if (!(tickFields >> word >> tickCount) || word != "ticks") {
        fail("Expected: ticks count");
    }
    // Nothing should be left on the line.
    if (tickFields >> extra) {
        fail("Unexpected extra field '" + extra + "'");
    }
    // The recording can't be a negative length or longer than an hour.
    if (tickCount < 0 || tickCount > maxTicks) {
        fail("Tick count must be between 0 and " + std::to_string(maxTicks));
    }

    // Start with jump never held, then fill in the presses.
    Replay replay;
    replay.inputs.assign(static_cast<std::size_t>(tickCount), false);

    long long previousEnd = 0;
    while (nextLine()) {
        // Looks at first character that isn't a space or a tab
        // If there is nothing that means there is no position, or npos
        if (line.find_first_not_of(" \t") == std::string::npos) {
            continue;  // Blank line
        }

        std::istringstream fields(line);
        fields.imbue(std::locale::classic());
        long long start = 0;
        long long length = 0;
        // The line must start with two numbers.
        if (!(fields >> start >> length)) {
            fail("Expected: start length");
        }
        // Nothing should be left on the line, so it's an error if this read works.
        if (fields >> extra) {
            fail("Unexpected extra field '" + extra + "'");
        }
        // Each jump must start after the one before it has ended.
        if (start < previousEnd) {
            fail("Jumps must be in order and can't overlap");
        }
        // Check if length is a positive number, if the jump is in recording tick range, 
        // and if the jump goes past the tickCount.
        // Written as a subtraction because start + length could overflow.
        if (length <= 0 || start >= tickCount || length > tickCount - start) {
            fail("Jump must be at least 1 tick long and fit inside the recording");
        }

        // Set ticks where input is held to true
        for (long long tick = start; tick < start + length; ++tick) {
            replay.inputs[static_cast<std::size_t>(tick)] = true;
        }
        previousEnd = start + length;
    }

    // Check for serious reading error
    if (file.bad()) {
        throw std::runtime_error("Error reading replay file: " + path.string());
    }
    return replay;
}
