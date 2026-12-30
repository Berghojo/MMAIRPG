#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "game/content/asset_paths.hpp"
#include "game/content/enemy_defs.hpp"
#include "game/content/foe_attacks.hpp"
#include "game/content/titan_effects.hpp"
#include "tests/test.hpp"

using namespace mm;

namespace {
constexpr float FRAME = 1.0f / 60.0f;
const Vec3 CHEST{0, 1.4f, 0};

game::HandTrail swung(float metresPerSecond) {
    game::HandTrail trail;
    for (int k = 0; k < 20; ++k) {
        const float turned = metresPerSecond * float(k) * FRAME;
        trail.note(float(k) * FRAME, CHEST, {CHEST + Vec3{0.7f * std::sin(turned), 0, 0.7f * std::cos(turned)}, CHEST + Vec3{-0.4f, -0.4f, 0}});
    }
    return trail;
}

game::MissileLook burning() {
    game::MissileLook look;
    look.glows = true, look.tone = {1, 0.4f, 0.1f}, look.light = {1, 0.9f, 0.6f};
    return look;
}

std::vector<EffectShape> shapesOf(const std::vector<game::EffectLayer>& layers, const game::TitanLook& look, const game::StrikeArea& area, float age) {
    std::vector<EffectShape> shapes;
    for (const game::EffectLayer& layer : layers) {
        std::vector<game::StrikeSpot> spots;
        const int items = game::itemsOf(layer, area);
        for (int i = 0; i < items; ++i) spots.push_back(game::spotOf(layer, area, i, items));
        game::LayerMoment now;
        now.age = age;
        game::appendLayer(layer, look, spots.data(), items, game::unitOf(layer, area), now, shapes);
    }
    return shapes;
}
}  // namespace

TEST("Gegnerangriffe: jede Faehigkeit hat ein eigenes Bild, das wieder vergeht") {
    const game::EnemyCatalog& catalog = game::enemyCatalog();
    for (size_t index = 0; index < catalog.factions.size(); ++index) {
        std::vector<std::string> problems;
        const game::TitanLook look = game::loadFoeLook(game::resolveAssetDir("effects/enemies"), catalog.factions[index].id, problems);
        CHECK(problems.empty());
        for (const game::EnemyDef& enemy : catalog.enemies) {
            if (enemy.faction != int(index)) continue;
            for (const game::EnemyAbility& ability : enemy.abilities) {
                const game::StrikeLook* strike = look.find(ability.id);
                if (!strike) std::printf("  ohne Bild: %s\n", ability.id.c_str());
                CHECK(strike != nullptr);
                if (!strike) continue;
                game::StrikeArea area;
                area.radius = 3;
                CHECK(!strike->gather.empty());
                CHECK(!shapesOf(strike->impact, look, area, 0.12f).empty());
                CHECK(shapesOf(strike->impact, look, area, game::lastingSeconds(strike->impact) + 0.1f).empty());
            }
        }
    }
}

TEST("Gegnerangriffe: eine schnelle Hand zieht einen Hieb, eine ruhige nicht") {
    CHECK(swung(9.0f).stroke({1, 0, 0}, {1, 1, 1}).has_value());
    CHECK(!swung(0.1f).stroke({1, 0, 0}, {1, 1, 1}).has_value());
    CHECK(!game::HandTrail().stroke({1, 0, 0}, {1, 1, 1}).has_value());
    CHECK(swung(9.0f).leadingHand().x > -0.39f);
}

TEST("Gegnerangriffe: nach einer Pause beginnt die Spur der Hand von vorn") {
    game::HandTrail trail = swung(9.0f);
    trail.note(5.0f, CHEST, {CHEST, CHEST});
    CHECK(!trail.stroke({1, 0, 0}, {1, 1, 1}).has_value());
}

TEST("Gegnerangriffe: ein verschwundenes Geschoss gilt als eingeschlagen, ein fliegendes nicht") {
    game::MissileWatch watch;
    game::FlyingMissile one{7, 0, {0, 1, 0}, {20, 0, 0}, 1}, two{7, 0, {0, 1, 5}, {20, 0, 0}, 1};
    CHECK(watch.struck({one, two}, FRAME).empty());
    one.at += one.velocity * FRAME, two.at += two.velocity * FRAME;
    CHECK(watch.struck({two, one}, FRAME).empty());
    one.at += one.velocity * FRAME;
    const std::vector<game::FlyingMissile> struck = watch.struck({one}, FRAME);
    CHECK_EQ(struck.size(), size_t(1));
    CHECK_NEAR(struck.front().at.z, 5.0f, 1e-4f);
    watch.forget();
    CHECK(watch.struck({}, FRAME).empty());
}

TEST("Gegnerangriffe: der Schweif waechst mit dem Weg und reicht nie vor den Abschuss zurueck") {
    std::vector<EffectShape> fresh, flown;
    appendMissileTail({1, 0, {0, 1, 0}, {30, 0, 0}, 0.1f}, burning(), fresh);
    CHECK(fresh.empty());
    appendMissileTail({1, 0, {0, 1, 0}, {30, 0, 0}, 1.0f}, burning(), flown);
    CHECK(!flown.empty());
    CHECK_NEAR(flown.front().pos.x, -1.0f, 1e-3f);
    CHECK_NEAR(flown.front().height, 1.0f, 1e-3f);
}

TEST("Gegnerangriffe: eine geworfene Bombe beginnt in der Hand und endet am Ziel") {
    const Vec3 hand{1, 2, 3}, target{9, 0, -4};
    CHECK_NEAR(length(game::lobPoint(hand, target, 0) - hand), 0.0f, 1e-4f);
    CHECK_NEAR(length(game::lobPoint(hand, target, 1) - target), 0.0f, 1e-4f);
    CHECK(game::lobPoint(hand, target, 0.5f).y > 1.5f);
}

TEST("Gegnerangriffe: Einschlag und Staub eines Ansturms vergehen von selbst") {
    std::vector<game::PassingShape> shapes;
    appendMissileBurst({1, 0, {0, 1, 0}, {30, 0, 0}, 4}, burning(), shapes);
    appendRushDust({0, 0, 0}, {9, 0, 0}, 1, 3, shapes);
    CHECK_EQ(shapes.size(), size_t(3));
    const float before = shownNow(shapes.back()).size;
    game::advancePassing(shapes, 0.3f);
    CHECK(shownNow(shapes.back()).size > before);
    CHECK(shownNow(shapes.back()).age < 1.0f);
    game::advancePassing(shapes, 2.0f);
    CHECK(shapes.empty());
}

TEST("Gegnerangriffe: eine Lache aus Feuer glueht, jede Lache bleibt in ihrem Kreis") {
    for (const Element element : {Element::Fire, Element::Nature, Element::Shadow}) {
        game::MissileLook look = burning();
        look.element = element;
        for (int k = 0; k < 40; ++k) {
            std::vector<EffectShape> shapes;
            game::appendPoolSurface({4, 0, 4}, 2.5f, 1, float(k) * 0.31f, look, shapes);
            const bool glows = std::any_of(shapes.begin(), shapes.end(), [](const EffectShape& shape) { return shape.kind == EffectKind::Magma; });
            CHECK_EQ(glows, element == Element::Fire);
            for (const EffectShape& shape : shapes) CHECK(length(Vec2{shape.pos.x - 4, shape.pos.z - 4}) <= 2.5f);
        }
    }
}
