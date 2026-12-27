#include <algorithm>
#include <array>
#include <string>
#include <vector>

#include "game/content/appearance.hpp"
#include "game/content/asset_paths.hpp"
#include "game/content/carved_head.hpp"
#include "game/content/civil_model.hpp"
#include "game/content/relic_looks.hpp"
#include "game/sim/npc.hpp"
#include "tests/test.hpp"

using game::Appearance;
using game::CivilCatalog;
using game::CivilianLook;
using game::CivilLayer;
using game::CivilPieceKind;
using game::Sex;
using game::Species;

namespace {

const game::CivilShapeModel& humanWoman() {
    static const game::CivilShapeModel shape = game::buildCivilShape(game::civilCatalog(), Species::Human, Sex::Female);
    return shape;
}

CivilianLook townswoman(uint32_t seed) {
    game::NpcAppearanceRequest request;
    request.seed = seed;
    request.role = game::NpcRole::Loiterer;
    request.species = Species::Human;
    return game::NPCAppearanceGenerator(game::civilCatalog()).generate(request);
}

bool wears(const game::CivilAssembly& assembly, CivilLayer layer) {
    return std::any_of(assembly.pieces.begin(), assembly.pieces.begin() + assembly.count,
                       [layer](const game::CivilPiece& p) { return p.kind == CivilPieceKind::Garment && p.layer == int(layer); });
}

void checkMeshes(const game::CivilLods& lods) {
    for (const std::vector<game::CivilMesh>& level : lods)
        for (const game::CivilMesh& m : level) {
            CHECK_EQ(size_t(m.start[game::CIVIL_RANGES]), m.mesh.indices.size());
            CHECK(std::is_sorted(m.start.begin(), m.start.end()));
            CHECK_EQ(m.mesh.skin.size(), m.mesh.vertices.size());
            CHECK(std::all_of(m.mesh.indices.begin(), m.mesh.indices.end(), [&](uint32_t i) { return i < m.mesh.vertices.size(); }));
        }
}

}

TEST("Zivil: ausgelassene Koerperteile fallen aus den Indexbereichen") {
    std::array<uint32_t, game::CIVIL_RANGES + 1> start{};
    for (int r = 0; r <= game::CIVIL_RANGES; ++r) start[size_t(r)] = uint32_t(r * 3);
    std::array<game::IndexRange, game::CIVIL_RANGES> out{};
    CHECK_EQ(game::visibleRanges(start, 0, out), 1);
    CHECK_EQ(out[0].count, uint32_t(game::CIVIL_RANGES * 3));
    CHECK_EQ(game::visibleRanges(start, game::REGION_TORSO, out), 2);
    CHECK_EQ(out[0].count + out[1].count, uint32_t((game::CIVIL_RANGES - 1) * 3));
    CHECK_EQ(game::visibleRanges(start, 0xff, out), 1);
    CHECK_EQ(out[0].count, 3u);
}

TEST("Zivil: ein Koerperbau bringt gueltige Teile mit guenstigeren Detailstufen") {
    const game::CivilShapeModel& shape = humanWoman();
    CHECK(shape.built());
    CHECK(!shape.hair.empty());
    CHECK(!shape.garments.empty());
    checkMeshes(shape.body);
    for (const std::vector<game::CivilLods>* group : {&shape.heads, &shape.hair, &shape.hatHair, &shape.garments})
        for (const game::CivilLods& lods : *group) {
            checkMeshes(lods);
            CHECK(game::civilTriangles(lods, 1) <= game::civilTriangles(lods, 0));
            CHECK(game::civilTriangles(lods, 2) <= game::civilTriangles(lods, 1));
        }
    CHECK(game::civilTriangles(shape.body, 0) < 120000);
    CHECK(game::civilTriangles(shape.body, 1) < game::civilTriangles(shape.body, 0));
    CHECK(game::civilTriangles(shape.body, 2) < game::civilTriangles(shape.body, 1));
}

TEST("Zivil: die fernste Stufe laesst kleine Teile weg und verdeckt nur, was bedeckt ist") {
    const CivilCatalog& catalog = game::civilCatalog();
    bool dropped = false;
    for (uint32_t seed = 1; seed < 200; ++seed) {
        const CivilianLook look = townswoman(seed * 7919u);
        const game::CivilAssembly near = game::assembleCivilian(catalog, look, 0);
        const game::CivilAssembly far = game::assembleCivilian(catalog, look, 2);
        CHECK(near.count <= game::CIVIL_MAX_PIECES);
        CHECK(far.count <= near.count);
        CHECK(near.pieces[0].kind == CivilPieceKind::Body);
        CHECK(!wears(far, CivilLayer::Gloves));
        CHECK(!wears(far, CivilLayer::Neck));
        CHECK(wears(far, CivilLayer::Legs));
        dropped = dropped || far.count < near.count;
    }
    CHECK(dropped);
}

TEST("Zivil: der Kopf folgt Gesicht, Frisur und Bart aus dem Aussehen") {
    Appearance elf;
    CHECK(game::parseLook("elf-m/face_elf_m_b/hair_e_half_up/beard_c_braided", elf));
    CHECK_EQ(game::carvedHeadName(elf), std::string("elf_m_b"));
    CHECK_EQ(game::carvedHairName(elf), std::string("hair_e_half_up"));
    CHECK(!game::carvedBeardName(elf).empty());
    Appearance machine;
    CHECK(game::parseLook("automat/auto_gauge", machine));
    CHECK_EQ(game::carvedHeadName(machine), std::string("auto_gauge"));
    Appearance plain;
    CHECK(game::parseLook("elf-m", plain));
    CHECK(game::carvedHeadName(plain) != game::carvedHeadName(elf));
    Appearance unknown;
    CHECK(!game::parseLook("elf-m/kein_bart_dieser_art", unknown));
}

TEST("Aussehen: Reliktlook und Zivilfelder bleiben gemeinsam in der Kodierung erhalten") {
    game::Appearance worn = game::archetypeAppearance(game::Archetype::Hero);
    game::wearRelic(worn, game::EQ_HEAD, 0, 0);
    game::Appearance back;
    CHECK_EQ(int(worn.encode()[0]), int(game::Appearance::VERSION_WITH_RELICS));
    CHECK(game::Appearance::decode(worn.encode(), back));
    CHECK(back == worn);
    worn.hairStyle = 2, worn.face = 1;
    CHECK_EQ(int(worn.encode()[0]), int(game::Appearance::VERSION));
    CHECK(game::Appearance::decode(worn.encode(), back));
    CHECK(back == worn);
}
