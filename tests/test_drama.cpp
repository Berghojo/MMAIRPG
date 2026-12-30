#include <algorithm>
#include <cmath>

#include "game/content/battle_drama.hpp"
#include "game/content/clear_view.hpp"
#include "game/content/blink_view.hpp"
#include "game/content/shoulder_view.hpp"
#include "game/content/element_effects.hpp"
#include "game/content/elemental_surge.hpp"
#include "game/sim/save_game.hpp"
#include "tests/test.hpp"

using namespace mm;
using namespace game;

namespace {

constexpr float FRAME = 1.0f / 60.0f;

CombatEvent blow(int attacker, int target, float damage, bool critical) {
    CombatEvent e{CombatEvent::Hit, attacker, target, damage, {}};
    e.critical = critical;
    return e;
}

Vec3 brushPoint(const EffectShape& stroke, float along) {
    const Vec3 heading{std::sin(stroke.yaw), 0, std::cos(stroke.yaw)};
    const Vec3 forward = normalize(heading - stroke.up * dot(heading, stroke.up)), side = cross(stroke.up, forward);
    const float angle = stroke.height + (along - 0.5f) * stroke.span;
    return forward * std::cos(angle) + side * std::sin(angle);
}

}  // namespace

TEST("Elementarlinse: wer ein Element fuehrt, traegt es, Gefallene und Ruhende nicht") {
    Actor hero;
    CHECK(!surgeOf(hero));
    hero.fx.surgeTime = 2;
    CHECK(surgeOf(hero).has_value());
    CHECK(surgeOf(hero)->element == Element::Storm);
    hero.fx.surgeTime = 0, hero.fx.glideTime = 2;
    CHECK(surgeOf(hero)->element == Element::Frost);
    hero.hp = 0;
    CHECK(!surgeOf(hero));
}

TEST("Elementarlinse: sie waechst langsam, weicht einem anderen Element und liegt jedes Mal anders") {
    ElementalLens lens;
    const ElementSurge ice{Element::Frost, 0.6f}, storm{Element::Storm, 0.6f};
    lens.advance(FRAME, ice);
    const float firstSeed = lens.glass().seed;
    CHECK(lens.glass().share > 0 && lens.glass().share < 0.1f);
    for (int k = 0; k < 120; ++k) lens.advance(FRAME, ice);
    CHECK_NEAR(lens.glass().share, 0.6f, 1e-4f);
    lens.advance(FRAME, storm);
    CHECK(lens.glass().element == Element::Frost);
    for (int k = 0; k < 120; ++k) lens.advance(FRAME, storm);
    CHECK(lens.glass().element == Element::Storm);
    CHECK(lens.glass().seed != firstSeed);
    for (int k = 0; k < 120; ++k) lens.advance(FRAME, std::nullopt);
    CHECK_NEAR(lens.glass().share, 0.0f, 1e-6f);
}

TEST("Elementarlinse: jedes Element zeigt sich am Koerper und bleibt unter dem Gesicht") {
    constexpr float FACE = 1.55f;
    for (const char* name : {"blitz", "feuer", "natur", "schatten", "eis", "dampf", "beben", "heilig", "blut", "licht", "technik", "wind", "wasser"}) {
        const auto element = elementNamed(name);
        CHECK(element.has_value());
        if (!element) continue;
        for (float time = 0; time < 3; time += 0.21f) {
            std::vector<EffectShape> shapes;
            appendElementalAura({*element, 1, 0.3f}, time, {}, shapes);
            CHECK(!shapes.empty());
            for (const EffectShape& shape : shapes) CHECK(shape.pos.y < FACE);
        }
    }
    CHECK(!elementNamed("pudding"));
    std::vector<EffectShape> calm;
    appendElementalAura({Element::Fire, 0, 0}, 1, {}, calm);
    CHECK(calm.empty());
}

TEST("Kampfwucht: nur die eigenen Taten uebersteigern das Bild") {
    Actor hero;
    hero.id = 1;
    CHECK(!dramaCueOf(blow(2, 3, 80, true), hero));
    CHECK(!dramaCueOf(blow(3, 1, 80, true), hero));
    CHECK(!dramaCueOf(blow(1, 3, 5, false), hero));
    CHECK(dramaCueOf(blow(1, 3, 5, true), hero) == DramaCue::Critical);
    CHECK(dramaCueOf(blow(1, 3, 40, false), hero) == DramaCue::Heavy);
    CombatEvent dodge{CombatEvent::PerfectDodge, 3, 1, 0, {}};
    CHECK(dramaCueOf(dodge, hero) == DramaCue::Evade);
    dodge.target = 2;
    CHECK(!dramaCueOf(dodge, hero));
}

TEST("Kampfwucht: betonte Treffer folgen nicht dicht aufeinander und zeichnen nichts ins Bild") {
    BattleDrama drama;
    int accented = 0;
    for (int frame = 0; frame < 600; ++frame) {
        accented += drama.strike(DramaCue::Critical) ? 1 : 0;
        drama.advance(FRAME, 0, {});
        CHECK(!drama.picture().any());
    }
    CHECK(accented >= 11 && accented <= 13);
}

TEST("Kampfwucht: ruhig betont nichts und verwischt weniger, aus zeigt nichts") {
    BattleDrama loud, calm, off;
    calm.choose(DramaLevel::Calm);
    off.choose(DramaLevel::Off);
    CHECK(loud.strike(DramaCue::Parry));
    CHECK(!calm.strike(DramaCue::Parry));
    CHECK(!off.strike(DramaCue::Parry));
    loud.advance(FRAME, 1, {});
    calm.advance(FRAME, 1, {});
    off.advance(FRAME, 1, {});
    CHECK(calm.picture().blur > 0);
    CHECK(calm.picture().blur < loud.picture().blur * 0.5f);
    CHECK(!off.picture().any());
}

TEST("Kampfsicht: im Gedraenge weicht die Kamera zurueck, Effekte vor dem Helden werden durchsichtig") {
    CHECK_EQ(roomForTheCrowd(2), 0.0f);
    CHECK(roomForTheCrowd(12) > 1.0f && roomForTheCrowd(12) == roomForTheCrowd(30));
    const Vec3 eye{0, 1.1f, -4}, hero{0, 0, 0};
    CHECK(effectShareBefore({0, 1.1f, -2}, eye, hero) < 0.4f);
    CHECK_EQ(effectShareBefore({3, 1.1f, -2}, eye, hero), 1.0f);
    CHECK_EQ(effectShareBefore({0, 1.1f, 0}, eye, hero), 1.0f);
    CHECK_EQ(effectShareBefore({0, 1.1f, 5}, eye, hero), 1.0f);
    CHECK_EQ(effectShareBefore({0, 1.1f, -6}, eye, hero), 1.0f);
}

TEST("Kampfwucht: die Unschaerfe am Rand vergeht nach dem Sprint") {
    BattleDrama drama;
    for (int frame = 0; frame < 30; ++frame) drama.advance(FRAME, 1, {});
    CHECK(drama.picture().blur > 0.5f);
    for (int frame = 0; frame < 60; ++frame) drama.advance(FRAME, 0, {});
    CHECK(!drama.picture().any());
}

TEST("Kampfwucht: der Pinselstrich folgt der Waffenspitze in jeder Richtung") {
    const Vec3 pivot{3, 1.2f, -4};
    const std::array<Vec3, 4> axes{Vec3{0, 1, 0}, Vec3{0, -1, 0}, Vec3{1, 0, 0}, normalize(Vec3{0.4f, 0.8f, -0.3f})};
    for (const Vec3& axis : axes) {
        const Vec3 start = normalize(cross(axis, Vec3{0.31f, 0.2f, 0.9f}));
        SwingPath path;
        path.pivot = pivot;
        for (int i = 0; i < 3; ++i) path.tip[size_t(i)] = pivot + Mat4::rotate(Quat::axisAngle(axis, float(i) * 0.7f)).transformDir(start) * 1.8f;
        const auto stroke = brushStroke(path, {1, 1, 1});
        CHECK(stroke.has_value());
        if (!stroke) continue;
        CHECK(length(brushPoint(*stroke, 0.5f) - normalize(path.tip[1] - pivot)) < 0.02f);
        const float share = 1.4f / stroke->span;
        CHECK(length(brushPoint(*stroke, 0.5f - share * 0.5f) - normalize(path.tip[0] - pivot)) < 0.02f);
        CHECK(length(brushPoint(*stroke, 0.5f + share * 0.5f) - normalize(path.tip[2] - pivot)) < 0.02f);
    }
    CHECK(!brushStroke({pivot, {pivot + Vec3{0, 0, 1}, pivot + Vec3{0, 0, 1.5f}, pivot + Vec3{0, 0, 2}}}, {1, 1, 1}));
}

TEST("Kampfwucht: ueber einem Hieb liegt ein Pinselstrich, Bodenzeichen behalten ihre Groesse") {
    std::vector<EffectShape> shapes(3);
    shapes[0].kind = EffectKind::Slash;
    shapes[1].kind = EffectKind::Slash, shapes[1].height = 0.5f, shapes[1].yaw = 0.8f;
    shapes[2].kind = EffectKind::Shockwave, shapes[2].size = 4;
    exaggerate(shapes, 1);
    CHECK_EQ(shapes.size(), size_t(4));
    CHECK_EQ(shapes[2].size, 4.0f);
    CHECK(shapes[3].kind == EffectKind::Brush);
    const Vec3 forward{std::sin(0.8f), 0, std::cos(0.8f)};
    CHECK(length(brushPoint(shapes[3], 0.5f) - forward) < 1e-3f);
}

TEST("Kampfwucht: viele oder weite Hiebe verdecken die Gegner nicht") {
    std::vector<EffectShape> shapes(6);
    for (EffectShape& s : shapes) s.kind = EffectKind::Slash;
    exaggerate(shapes, 0);
    CHECK_EQ(shapes.size(), size_t(6 + MAX_STROKES_OVER_ONE_EFFECT));
    std::vector<EffectShape> wide(1);
    wide[0].kind = EffectKind::Slash, wide[0].size = MAX_STROKE_REACH + 1;
    exaggerate(wide, 0);
    CHECK_EQ(wide.size(), size_t(1));
}

TEST("Kampfwucht: flache Kreise werden zu Ringen um den Koerper") {
    const auto countOf = [](const std::vector<EffectShape>& shapes, EffectKind kind) { return std::count_if(shapes.begin(), shapes.end(), [&](const EffectShape& s) { return s.kind == kind; }); };
    const CircledBody body{{4, 1, 2}, 1.0f};
    for (int cls = 0; cls < int(ClassId::Count); ++cls) {
        const Element element = elementOf(ClassId(cls));
        std::vector<EffectShape> shapes(5);
        shapes[0].kind = EffectKind::GroundRune, shapes[0].size = 9;
        shapes[1].kind = EffectKind::GroundRune, shapes[1].size = 3, shapes[1].pos = body.feet;
        shapes[2].kind = EffectKind::Shockwave, shapes[2].size = 2, shapes[2].age = 0.5f;
        shapes[3].kind = EffectKind::Star;
        shapes[4].kind = EffectKind::GroundCrack, shapes[4].size = 2;
        embodyCircles(shapes, 1, element, body, 0.7f);
        CHECK(shapes[0].kind == EffectKind::GroundRune);
        CHECK_EQ(countOf(shapes, EffectKind::GroundRune), 1);
        CHECK_EQ(countOf(shapes, EffectKind::Shockwave) + countOf(shapes, EffectKind::GroundCrack), 0);
        CHECK_EQ(countOf(shapes, EffectKind::Star), 1);
        CHECK_EQ(countOf(shapes, EffectKind::Orbit), 6);
        CHECK_EQ(countOf(shapes, EffectKind::Element), 1);
        bool aroundChest = false;
        for (const EffectShape& s : shapes) {
            if (s.kind == EffectKind::Orbit) aroundChest |= s.pos.y > body.feet.y + 0.7f && s.pos.y < body.feet.y + 1.0f && s.size < 2.0f;
            if (s.kind == EffectKind::Orbit || s.kind == EffectKind::Element) CHECK(int(s.span) % int(CLOSED_RIBBON) == int(element));
            CHECK(std::isfinite(s.pos.x + s.size + s.up.x) && std::abs(length(s.up) - 1.0f) < 1e-3f);
        }
        CHECK(aroundChest);
    }
}

TEST("Kampfwucht: viele Kreise auf einmal bleiben bezahlbar") {
    std::vector<EffectShape> many(40);
    for (EffectShape& s : many) s.kind = EffectKind::GroundRune, s.size = 9;
    embodyCircles(many, 0, Element::Fire, {}, 0);
    CHECK(many.size() <= size_t(MOST_EMBODIED_CIRCLES * 4));
}

TEST("Kampfwucht: das Element bricht aus dem Getroffenen und vergeht") {
    std::vector<EffectShape> shapes;
    appendElementBurst(shapes, Element::Frost, {0, 1, 0}, 1.0f, 0.3f, 0.1f);
    CHECK_EQ(shapes.size(), size_t(1));
    shapes.clear();
    appendElementBurst(shapes, Element::Frost, {0, 1, 0}, 1.0f, 0.3f, ELEMENT_BURST_SECONDS);
    CHECK(shapes.empty());
}

TEST("Kampfwucht: Glieder strecken sich nur in den Bildern vor dem Treffer") {
    CHECK_EQ(smearAt(0.1f, 0.3f), 0.0f);
    CHECK(smearAt(0.28f, 0.3f) > 0.9f);
    CHECK_EQ(smearAt(0.33f, 0.3f), 0.0f);
    CHECK_EQ(smearAt(0.0f, -1.0f), 0.0f);
    const Mat4 stretch = stretchAlong({1, 0, 0}, {0, 0, 2}, 1.5f);
    CHECK(length(stretch.transformPoint({1, 2, 2}) - Vec3{1, 2, 3}) < 1e-5f);
}

TEST("Kampfwucht: die Einstellung uebersteht das Speichern") {
    SaveGame save, loaded;
    save.drama = DramaLevel::Calm;
    std::vector<std::string> problems;
    CHECK(readSave(writeSave(save), loaded, problems));
    CHECK(loaded.drama == DramaLevel::Calm);
}

TEST("Klares Bild: nahe Gefahr leuchtet, ferne verblasst, Gefaehrten weichen aus der Sicht") {
    CHECK_NEAR(warningShare(-2), 1.0f, 1e-6f);
    CHECK(warningShare(3) < 1.0f);
    CHECK_NEAR(warningShare(100), FAINTEST_WARNING, 1e-6f);
    const Vec3 eye{0, 2, 0}, hero{0, 0, 6};
    CHECK(blocksView({0.3f, 0, 3}, eye, hero));
    CHECK(blocksView({1, 0, -1}, eye, hero));
    CHECK(!blocksView({3, 0, 4}, eye, hero));
    CHECK(!blocksView({0.3f, 0, 5.8f}, eye, hero));
    CHECK(!blocksView({0, 0, 9}, eye, hero));
    CHECK(showsPlate(true, false, false, 30) && showsPlate(false, false, true, 5));
    CHECK(!showsPlate(false, false, false, 5) && !showsPlate(false, false, true, 30));
}

TEST("Schulterkamera: nah steht der Held weiter seitlich, fern rueckt er zur Mitte") {
    CHECK_NEAR(shoulderAside(SHOULDER_DISTANCE), SHOULDER_ASIDE_NEAR, 1e-6f);
    CHECK_NEAR(shoulderAside(20), SHOULDER_ASIDE_FAR, 1e-6f);
    CHECK(shoulderAside(5) < SHOULDER_ASIDE_NEAR && shoulderAside(5) > SHOULDER_ASIDE_FAR);
}

TEST("Kamera: bei vielen Spruengen bleibt sie stehen und gleitet erst nach dem letzten hinterher") {
    const game::SkillDef& dance = game::abilityDef(game::AbilityId::EclipseDance);
    const game::BlinkSpan span = game::blinkSpan(dance);
    CHECK(span.active());
    CHECK(!game::blinkSpan(game::abilityDef(game::AbilityId::Shadowstep)).active());
    CHECK(!game::blinkSpan(game::abilityDef(game::AbilityId::TwinArc)).active());
    constexpr float DT = 1.0f / 60, USUAL = 12.0f;
    const mm::Vec3 start{1, 0, 2}, end{9, 0, -5};
    game::BlinkView view;
    CHECK_NEAR(length(view.focus(&dance, 0, start, DT) - start), 0, 1e-4);
    CHECK_NEAR(view.rate(USUAL), USUAL, 1e-4);
    CHECK_NEAR(length(view.focus(&dance, 0.5f * (span.from + span.to), end, DT) - start), 0, 1e-4);
    CHECK(view.further() > 0);
    CHECK_NEAR(length(view.focus(&dance, span.to, end, DT) - end), 0, 1e-4);
    CHECK_EQ(view.further(), 0.0f);
    CHECK(view.rate(USUAL) < 0.6f * USUAL);
    for (int k = 0; k < 60; ++k) view.focus(nullptr, 0, end, DT);
    CHECK_NEAR(view.rate(USUAL), USUAL, 1e-4);
}
