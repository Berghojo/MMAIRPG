#include <algorithm>
#include <array>
#include <set>
#include <string>

#include "game/content/appearance.hpp"
#include "game/content/characters.hpp"
#include "game/content/garment_asset.hpp"
#include "game/content/hero_model.hpp"
#include "game/content/humanbody.hpp"
#include "game/content/items.hpp"
#include "game/content/model_asset.hpp"
#include "game/content/relic_looks.hpp"
#include "game/sim/legendary_defs.hpp"
#include "tests/test.hpp"

using game::Appearance;
using game::Archetype;

namespace {
constexpr game::EquipSlot GARMENT_SLOTS[] = {game::EQ_TOP, game::EQ_TROUSERS, game::EQ_SHOES, game::EQ_SHOULDERS};
constexpr game::EquipSlot DRESSED_SLOTS[] = {game::EQ_HEAD, game::EQ_SHOULDERS, game::EQ_TOP, game::EQ_TROUSERS, game::EQ_SHOES, game::EQ_WEAPON};

std::array<size_t, game::CHARACTER_LODS> trianglesOf(const std::string& name) {
    std::array<size_t, game::CHARACTER_LODS> out{};
    const auto asset = game::loadModelAsset(game::modelAssetDir() + "/" + name + ".mmm");
    CHECK(asset.has_value());
    if (!asset) return out;
    for (const game::ModelAssetPart& part : asset->parts)
        for (size_t lod = 0; lod < part.lods.size() && lod < out.size(); ++lod) out[lod] += part.lods[lod].triangles();
    CHECK(out[0] > 0);
    for (size_t lod = 1; lod < size_t(asset->lodCount) && lod < out.size(); ++lod) CHECK(out[lod] < out[lod - 1]);
    return out;
}

Appearance inRelics(Archetype archetype, int collection, int embellishment) {
    Appearance a = game::archetypeAppearance(archetype);
    game::wearRelicSet(a, collection, embellishment);
    return a;
}

void checkSoundModel(const Appearance& look) {
    const game::CharacterModel model = game::buildCharacter(look);
    size_t before = 0;
    for (int lod = 0; lod < model.lodCount; ++lod) {
        for (const mm::MeshData& slot : model.lods[size_t(lod)].slots) {
            CHECK_EQ(slot.vertices.size(), slot.skin.size());
            CHECK(std::all_of(slot.indices.begin(), slot.indices.end(), [&](uint32_t i) { return i < slot.vertices.size(); }));
        }
        const size_t triangles = model.lods[size_t(lod)].triangles();
        CHECK(triangles > 0 && (lod == 0 || triangles < before));
        before = triangles;
    }
    const auto carries = [&](uint8_t hand) { return std::any_of(model.rigid.begin(), model.rigid.end(), [&](const game::RigidPart& p) { return p.hand == hand; }); };
    CHECK(carries(1) && carries(game::RELIC_ORNAMENT_HAND) && carries(game::RELIC_MEDAL_HAND));
}
}  // namespace

TEST("Relikte: jedes Aussehen uebersteht Speichern und Pruefen, das getragene Stueck bleibt ein Klassenstueck") {
    for (Archetype archetype : {Archetype::Hero, Archetype::Vanguard, Archetype::Mender, Archetype::Striker})
        for (int c = 0; c < game::RELIC_COLLECTIONS; ++c)
            for (int e = 0; e <= game::RELIC_EMBELLISHMENTS; ++e) {
                Appearance a = inRelics(archetype, c, e);
                for (const game::EquipSlot slot : DRESSED_SLOTS) {
                    const auto relic = game::relicIn(a, slot);
                    CHECK(relic && relic->collection == c && relic->embellishment == e);
                    CHECK(a.item(slot) != game::ITEM_NONE);
                }
                CHECK(!game::relicIn(a, game::EQ_BACKPACK));
                Appearance sane = a;
                sane.sanitize();
                CHECK(sane == a);
                Appearance read;
                CHECK(Appearance::decode(a.encode(), read) && read == a);
                a.equipment[game::EQ_TOP] = uint8_t(game::IT_NIGHT_SHADE_COAT);
                CHECK(!game::relicIn(a, game::EQ_TOP));
            }
    CHECK(!game::RelicLook::unpack(0) && !game::RelicLook::unpack(255));
}

TEST("Relikte: Aussehen und Gegenstaende zaehlen Sammlungen und Klassen gleich") {
    CHECK_EQ(int(game::RELIC_COLLECTIONS), int(game::BOSS_COLLECTIONS));
    CHECK_EQ(int(game::RELIC_CLASSES), int(game::CLASS_COUNT));
    for (int c = 0; c < game::RELIC_COLLECTIONS; ++c) CHECK_EQ(std::string(game::relicCollectionName(c)), game::legendaryCatalog().collections[size_t(c)].id);
}

TEST("Relikte: alle 32 Gewaender sitzen an Mann und Frau mit eigenem Modell und je LOD sparsamer") {
    for (Archetype sex : {Archetype::Hero, Archetype::Gunslinger}) {
        const bool feminine = sex == Archetype::Gunslinger;
        const game::HumanBody body = game::buildHumanBody(game::archetypeAppearance(sex));
        std::set<const game::GarmentAsset*> coats;
        for (int look = 0; look < game::RELIC_LOOKS; ++look)
            for (const game::EquipSlot slot : GARMENT_SLOTS) {
                Appearance a = game::archetypeAppearance(sex);
                game::wearRelic(a, slot, look, 0);
                const game::GarmentAsset* garment = game::garmentFor(a, slot, feminine, body);
                CHECK(garment != nullptr);
                if (!garment) continue;
                CHECK(garment != game::garmentFor(a.item(slot), feminine, body));
                if (slot == game::EQ_TOP) coats.insert(garment);
                std::array<size_t, 3> triangles{};
                CHECK_EQ(garment->model.lodCount, 3);
                for (size_t lod = 0; lod < triangles.size(); ++lod)
                    for (const auto& part : garment->model.parts) triangles[lod] += part.lods[lod].triangles();
                CHECK(triangles[1] < triangles[0] && triangles[2] < triangles[1] && triangles[2] > 0);
            }
        CHECK_EQ(int(coats.size()), int(game::RELIC_LOOKS));
    }
}

TEST("Relikte: ohne Kopfbedeckung verschwinden Hut, Farbe und Relikt vom Kopf, der Rest bleibt an") {
    game::Appearance look = game::archetypeAppearance(game::Archetype(0));
    game::wearRelicSet(look, 0, 0);
    look.pieceColours[game::EQ_HEAD].fill(1);
    const game::Appearance dressed = look;
    look.takeOffHeadwear();
    CHECK_EQ(look.item(game::EQ_HEAD), 0);
    CHECK_EQ(int(look.relics[game::EQ_HEAD]), 0);
    CHECK_EQ(int(look.pieceColours[game::EQ_HEAD][0]), 0);
    CHECK_EQ(look.item(game::EQ_TOP), dressed.item(game::EQ_TOP));
    CHECK_EQ(int(look.relics[game::EQ_TOP]), int(dressed.relics[game::EQ_TOP]));
}

TEST("Relikte: 36 Kopfbedeckungen, 40 Waffenteile und 27 Zierden vorhanden und im Budget jeder LOD-Stufe") {
    const game::CharacterLodPolicy policy;
    for (int c = 0; c < game::RELIC_COLLECTIONS; ++c) {
        const std::string collection = game::relicCollectionName(c);
        for (int cls = 0; cls < game::RELIC_CLASSES; ++cls) trianglesOf("armour/" + game::relicAssetName({c, cls, 0}, "head"));
        if (collection == "finsternis")
            for (int cls = 0; cls < game::RELIC_CLASSES; ++cls) trianglesOf("armour/" + game::relicAssetName({c, cls, 0}, "crown"));
        for (int cls = 0; cls < game::RELIC_CLASSES; ++cls) trianglesOf("relics/" + game::relicOrnamentName({c, cls, 0}));
        for (const char* ornament : {"finials", "medal"}) trianglesOf("relics/" + collection + "_" + ornament);
        std::array<size_t, game::CHARACTER_LODS> mostMain{};
        for (const char* weapon : {"rifle", "steam_hammer", "lantern_staff", "cleaver"}) {
            const auto triangles = trianglesOf("weapons/" + collection + "_" + weapon);
            const size_t pieces = std::string(weapon) == "cleaver" ? 2 : 1;
            for (size_t lod = 0; lod < mostMain.size(); ++lod) {
                CHECK(triangles[lod] * pieces <= policy.weaponTriangles(int(lod)) * 2 + 32);
                if (std::string(weapon) == "steam_hammer") mostMain[lod] = triangles[lod];
            }
        }
        const auto shield = trianglesOf("weapons/" + collection + "_tower_shield");
        for (size_t lod = 0; lod < mostMain.size(); ++lod) CHECK(mostMain[lod] + shield[lod] <= policy.weaponTriangles(int(lod)) * 2 + 32);
    }
}

TEST("Relikte: in der Finsternis tragen Frauen eine offene Krone, Maenner einen geschlossenen Helm") {
    constexpr int ECLIPSE = game::RELIC_COLLECTIONS - 1;
    for (const Archetype figure : {Archetype::Hero, Archetype::Vanguard, Archetype::Mender, Archetype::Striker}) {
        Appearance man = inRelics(figure, ECLIPSE, 0), woman = man;
        man.sliders[game::SL_BUILD] = 0;
        woman.sliders[game::SL_BUILD] = 255;
        CHECK_EQ(game::wearsRelicCrown(woman), true);
        CHECK_EQ(game::wearsRelicCrown(man), false);
        CHECK(game::relicHeadName(man, *game::relicIn(man, game::EQ_HEAD)) != game::relicHeadName(woman, *game::relicIn(woman, game::EQ_HEAD)));
        CHECK_EQ(game::wearsRelicCrown(inRelics(figure, 0, 0)), false);
    }
}

TEST("Relikte: der schwere Helm einer Frau laesst das Gesicht frei, der eines Mannes nicht") {
    constexpr int WITH_WAR_HELM = game::RELIC_COLLECTIONS - 1;
    for (int collection = 0; collection < WITH_WAR_HELM; ++collection) {
        Appearance man = inRelics(Archetype::Vanguard, collection, 0), woman = man;
        man.sliders[game::SL_BUILD] = 0;
        woman.sliders[game::SL_BUILD] = 255;
        CHECK_EQ(game::wearsOpenWarHelm(woman), true);
        CHECK_EQ(game::wearsOpenWarHelm(man), false);
        const auto open = trianglesOf("armour/" + game::relicHeadName(woman, *game::relicIn(woman, game::EQ_HEAD)));
        CHECK(open[0] > 0 && open[0] <= 32000);
        CHECK(open[2] < open[1] && open[1] < open[0]);
        CHECK_EQ(game::wearsOpenWarHelm(inRelics(Archetype::Mender, collection, 0)), false);
    }
}

TEST("Relikte: alle fuenf Voelker tragen sie, mit gueltigem Netz, Waffe und Zierden") {
    if (!game::humanBodyAvailable()) return;
    constexpr Archetype CLASSES[] = {Archetype::Hero, Archetype::Vanguard, Archetype::Mender, Archetype::Striker};
    int next = 0;
    for (const char* people : {"mensch-m", "elf-w", "zwerg-m", "ratte-w", "automat", "mensch-w", "ratte"}) {
        Appearance wearer;
        CHECK(game::parseLook(people, wearer));
        const int collection = next % game::RELIC_COLLECTIONS;
        const Appearance dressed = game::dressedAs(wearer, inRelics(CLASSES[next % std::size(CLASSES)], collection, game::RELIC_EMBELLISHMENTS));
        CHECK(dressed.species == wearer.species);
        for (const game::EquipSlot slot : DRESSED_SLOTS) CHECK(game::relicIn(dressed, slot).has_value());
        checkSoundModel(dressed);
        ++next;
    }
}

TEST("Relikte: das volle Set jeder Sammlung passt in den Speicherbereich der Heldenfigur") {
    if (!game::humanBodyAvailable()) return;
    constexpr Archetype FIGURES[] = {Archetype::Hero, Archetype::Vanguard, Archetype::Mender, Archetype::Striker, Archetype::Gunslinger};
    const game::HeroBankSize bank = game::heroBankSize(game::CharacterLodPolicy{});
    const auto fits = [&](Archetype figure, int collection) {
        const game::PackedHeroModel packed = game::packHeroModel(game::buildCharacter(inRelics(figure, collection, game::RELIC_EMBELLISHMENTS)));
        CHECK(packed.vertices.size() <= bank.vertices);
        CHECK(packed.indices.size() <= bank.indices);
    };
    for (int c = 0; c < game::RELIC_COLLECTIONS; ++c) fits(FIGURES[size_t(c) % std::size(FIGURES)], c);
    for (const Archetype heaviest : {Archetype::Hero, Archetype::Vanguard}) fits(heaviest, game::RELIC_COLLECTIONS - 1);
}
