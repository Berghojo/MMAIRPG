#pragma once
#include <string>
#include <vector>

#include "engine/core/rng.hpp"

namespace game {

/** Procedural fantasy names, e.g. "Morathdor". */
inline std::string randomName(mm::Rng& rng) {
    static const std::vector<std::string> start = {"Ka", "Mor", "El", "Thra", "Vy", "Ash", "Bri", "Dun", "Fen", "Gal",
                                                   "Ily", "Jor", "Lu", "Ny", "Ro", "Syl", "Tor", "Ul", "Wen", "Zar"};
    static const std::vector<std::string> mid = {"", "", "a", "e", "i", "o", "ra", "le", "na", "ri", "tho"};
    static const std::vector<std::string> end = {"th", "n", "ra", "wyn", "dor", "lis", "mir", "gar", "ia", "ek", "os", "ryn"};
    return rng.pick(start) + rng.pick(mid) + rng.pick(end);
}

inline const std::vector<std::string>& chatLines() {
    static const std::vector<std::string> lines = {
        "Hat jemand die Kristallhöhlen gesehen?", "LFG Ruinen im Norden!", "Vorsicht, Schleime im Wald.",
        "Gute Nacht zusammen :)", "Wer verkauft Fackeln?", "Die Lava im Gebirge ist echt heiß.", "gg", "Hallo!",
        "Folgt mir, ich kenne einen Weg.", "Hat jemand Heiltränke?",
    };
    return lines;
}

}  // namespace game
