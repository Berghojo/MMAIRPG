#include "game/sim/move_forms.hpp"

#include <array>
#include <string>

namespace game {

namespace {
const std::array<const char*, size_t(DodgeMove::Count)> DODGE_NAMES{"sprung", "rutschen", "drehung", "rolle", "satz", "blitzschritt", "stoss"};
const std::array<const char*, size_t(FlightMove::Count)> FLIGHT_NAMES{"schub", "gleiten", "schweben", "spirale", "surfen", "sturm"};
}

const char* dodgeMoveName(DodgeMove move) { return DODGE_NAMES[size_t(move)]; }

bool parseDodgeMove(const std::string& name, DodgeMove& out) {
    for (size_t m = 0; m < DODGE_NAMES.size(); ++m)
        if (name == DODGE_NAMES[m]) return out = DodgeMove(m), true;
    return false;
}

const char* flightMoveName(FlightMove move) { return FLIGHT_NAMES[size_t(move)]; }

bool parseFlightMove(const std::string& name, FlightMove& out) {
    for (size_t m = 0; m < FLIGHT_NAMES.size(); ++m)
        if (name == FLIGHT_NAMES[m]) return out = FlightMove(m), true;
    return false;
}

}
