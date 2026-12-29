#include "game/content/boss_intro.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>

using namespace mm;

namespace game {

namespace {
constexpr float FACE_SHARE = 0.38f, DEGREES = PI / 180.0f;
constexpr float TITLE_FROM = 0.34f, TITLE_TO = 0.94f, TITLE_FADE = 0.08f, BAR_SECONDS = 0.5f;

float eased(float from, float to, float share) {
    const float s = std::clamp(share, 0.0f, 1.0f);
    return from + (to - from) * s * s * (3.0f - 2.0f * s);
}

EntranceView around(Vec3 feet, float angle, float distance, float eyeHeight, float lookHeight, float field) {
    return {feet + Vec3{std::sin(angle) * distance, eyeHeight, std::cos(angle) * distance}, feet + Vec3{0, lookHeight, 0}, field};
}
}

BossTitle bossTitleOf(std::string_view fullName) {
    const size_t comma = fullName.find(", ");
    if (comma == std::string_view::npos) return {std::string(fullName), {}};
    BossTitle title{std::string(fullName.substr(0, comma)), std::string(fullName.substr(comma + 2))};
    title.rank[0] = char(std::toupper(static_cast<unsigned char>(title.rank[0])));
    return title;
}

EntranceView bossIntroView(float share, Vec3 feet, float yaw, float height) {
    if (share < FACE_SHARE) {
        const float s = share / FACE_SHARE;
        return around(feet, yaw + eased(34, 20, s) * DEGREES, height * eased(0.95f, 0.8f, s), height * eased(0.78f, 0.86f, s), height * 0.88f, 34);
    }
    const float s = (share - FACE_SHARE) / (1.0f - FACE_SHARE);
    return around(feet, yaw + eased(-38, -14, s) * DEGREES, height * eased(1.9f, 2.6f, s), height * eased(0.16f, 0.4f, s), height * eased(0.62f, 0.55f, s), 46);
}

float bossTitleShown(float share) {
    return std::clamp(std::min(share - TITLE_FROM, TITLE_TO - share) / TITLE_FADE, 0.0f, 1.0f);
}

float letterboxShare(float seconds, float left) { return std::clamp(std::min(seconds, left) / BAR_SECONDS, 0.0f, 1.0f); }

}
