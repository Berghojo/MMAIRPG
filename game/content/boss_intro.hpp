#pragma once
#include <string>
#include <string_view>

#include "engine/core/vecmath.hpp"
#include "game/content/titan_entrance.hpp"

namespace game {

struct BossTitle {
    std::string name, rank;
};

BossTitle bossTitleOf(std::string_view fullName);
EntranceView bossIntroView(float share, mm::Vec3 feet, float yaw, float height);
float bossTitleShown(float share);
float letterboxShare(float seconds, float left);

}
