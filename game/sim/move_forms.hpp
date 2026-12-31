#pragma once
#include <cstdint>
#include <string>

#include "game/sim/ability.hpp"

namespace game {

enum class DodgeMove : uint8_t { Dash, Slide, Spin, Roll, Vault, Blink, Shove, Count };
enum class FlightMove : uint8_t { Jet, Glide, Hover, Spiral, Surf, Rush, Count };
const char* dodgeMoveName(DodgeMove move);
bool parseDodgeMove(const std::string& name, DodgeMove& out);
const char* flightMoveName(FlightMove move);
bool parseFlightMove(const std::string& name, FlightMove& out);

struct DodgeForm {
    std::string name, text;
    DodgeMove move = DodgeMove::Dash;
    float distance = 3.6f, burst = 0.2f, energy = 30;
    AbilityId carrier = AbilityId::None;
};

struct FlightForm {
    std::string name, text;
    FlightMove move = FlightMove::Jet;
    float speed = 11.5f, climb = 1, drain = 1, turn = 1;
};

struct MoveForm {
    DodgeForm dodge;
    FlightForm flight;
};

}  // namespace game
