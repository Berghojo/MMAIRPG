#include <algorithm>
#include <filesystem>
#include <iostream>
#include <set>
#include <string>
#include <vector>

#include "game/content/asset_paths.hpp"
#include "game/content/model_cache.hpp"
#include "game/content/npc_appearance.hpp"
#include "game/sim/npc.hpp"
#include "game/sim/save_game.hpp"
#include "tests/test.hpp"

using game::CivilCatalog;
using game::CivilianLook;
using game::CivilLayer;
using game::NpcAppearanceRequest;
using game::Sex;
using game::Species;
using game::WorldPhase;

namespace {

const CivilCatalog& shippedCivil() {
    static const CivilCatalog catalog = [] {
        std::vector<std::string> problems;
        CivilCatalog loaded = game::loadCivilCatalog(game::resolveAssetDir("appearance"), problems);
        for (const std::string& p : problems) std::cout << "        " << p << "\n";
        CHECK(problems.empty());
        return loaded;
    }();
    return catalog;
}

const game::ClothingDefinition* wornIn(const CivilianLook& look, CivilLayer layer) {
    return shippedCivil().garment(look.clothing.drawn[size_t(layer)].garment);
}

void checkRules(const CivilianLook& look) {
    const CivilCatalog& c = shippedCivil();
    const game::FacialHairDefinition* beard = c.facialHair(look.identity.beard);
    for (int l = 0; l < game::CIVIL_LAYERS; ++l) {
        const game::ClothingDefinition* g = wornIn(look, CivilLayer(l));
        if (!g) continue;
        CHECK(int(g->layer) == l);
        CHECK(g->species & 1 << int(look.identity.species));
        CHECK(g->sexes & 1 << int(look.identity.sex));
        CHECK(!(beard && beard->longBeard && g->beardClash));
        CHECK(look.clothing.drawn[size_t(l)].variant < g->variants.size());
        for (const std::string& excluded : g->excludedIds)
            for (int other = 0; other < game::CIVIL_LAYERS; ++other) {
                const game::ClothingDefinition* o = wornIn(look, CivilLayer(other));
                CHECK(!o || o->id != excluded);
            }
        for (int other = 0; other < game::CIVIL_LAYERS; ++other)
            if (g->excludedLayers & 1 << other) CHECK(!wornIn(look, CivilLayer(other)));
    }
    CHECK(wornIn(look, CivilLayer::Legs));
    CHECK(wornIn(look, CivilLayer::Footwear));
    CHECK(look.clothing.hiddenRegions & game::REGION_TORSO);
    if (look.identity.species == Species::Ratfolk) {
        const std::string& shoes = wornIn(look, CivilLayer::Footwear)->id;
        CHECK(shoes == "boots_tall" || shoes == "boots_work" || shoes == "wraps");
        CHECK(!(look.clothing.hiddenRegions & game::REGION_FEET));
    }
}

NpcAppearanceRequest townsfolk(uint32_t seed, game::MapId district = game::MapId::Innenstadt) {
    NpcAppearanceRequest request;
    request.seed = seed;
    request.district = district;
    request.role = game::NpcRole::Loiterer;
    return request;
}

}

TEST("Aussehen: alle Daten laden fehlerfrei und sind vollstaendig") {
    const CivilCatalog& c = shippedCivil();
    CHECK_EQ(int(c.presets.size()), 42);
    CHECK_EQ(int(c.hair.size()), 24);
    CHECK_EQ(int(c.heads.size()), 9);
    CHECK_EQ(int(c.faces.size()), 24);
    CHECK_EQ(int(c.beards.size()), 4);
    CHECK(c.named.size() >= 4);
    CHECK(c.headIndex("auto_lens") >= 0);
    for (const char* id :
         {"shirt_plain", "shirt_rolled", "shirt_striped", "blouse", "trousers_straight", "trousers_cargo", "breeches_puffed",
          "skirt_long", "skirt_layered", "overalls", "boots_tall", "boots_work", "shoes", "wraps", "waistcoat", "waistcoat_high",
          "vest_work", "jacket_short", "jacket_work", "coat_long", "coat_frock", "coat_patched", "coat_uniform", "coat_lab",
          "robe_cleric", "cloak_travel", "apron_leather", "apron_cloth", "belt_plain", "belt_pouches", "belt_tools",
          "gloves_leather", "gloves_long", "cravat", "scarf_wrap", "neckerchief", "respirator", "satchel", "shoulder_bag",
          "basket", "rope_coil", "lantern", "evac_pack", "rescue_kit", "top_hat", "bowler", "flat_cap", "peaked_cap", "brim_hat",
          "feather_hat", "headscarf", "headband", "hood", "goggles", "hardhat", "helmet_rescue"})
        CHECK(c.clothingIndex(id) >= 0);
    for (int m = 0; m < game::MAP_COUNT; ++m) {
        CHECK_EQ(int(std::count_if(c.presets.begin(), c.presets.end(), [&](const auto& p) { return int(p.district) == m; })), 6);
        for (const auto& role : c.districts[size_t(m)].roles) CHECK(!role.empty());
    }
    for (const WorldPhase phase : {WorldPhase::Awakening, WorldPhase::Encounter, WorldPhase::Aftermath, WorldPhase::Reconstruction})
        CHECK(!c.phases[size_t(phase)].kits.empty());
}

TEST("Aussehen: fehlerhafte Dateien werden ganz abgelehnt") {
    CivilCatalog catalog;
    std::vector<std::string> problems;
    CHECK(!game::addClothingDefinitions("{ kaputt", catalog, problems));
    CHECK(!game::addHairDefinitions(R"({"hair": [{"id": "x", "name": "X", "asset": "x", "species": ["ork"], "fallback": "bob"}]})",
                                    catalog, problems));
    CHECK(!game::addOutfitDefinitions(R"({"presets": [{"id": "p", "name": "P", "profession": "p", "district": "innenstadt",
        "layers": {"legs": {"gibt_es_nicht": 1}, "footwear": {"none": 1}}}]})",
                                      catalog, problems));
    CHECK(problems.size() >= 3);
    CHECK(catalog.hair.empty());
    CHECK(catalog.presets.empty());
}

TEST("Aussehen: jedes Preset kleidet alle Rassen und Geschlechter in jeder Weltlage regelgerecht") {
    for (int s = 0; s < game::CIVIL_SPECIES; ++s) {
        CivilCatalog only = shippedCivil();
        for (auto& district : only.districts) {
            district.species.fill(0);
            district.species[size_t(s)] = 1;
        }
        const game::NPCAppearanceGenerator generator(only);
        for (size_t p = 0; p < only.presets.size(); ++p) {
            std::set<Sex> sexes;
            for (uint32_t seed = 0; seed < 24; ++seed) {
                NpcAppearanceRequest request = townsfolk(seed, only.presets[p].district);
                request.preset = int(p);
                request.phase = WorldPhase(seed % game::WORLD_PHASES);
                request.environment = {seed % 3 == 0, seed % 5 == 0};
                const CivilianLook look = generator.generate(request);
                CHECK(int(look.identity.species) == s);
                sexes.insert(look.identity.sex);
                checkRules(look);
            }
            CHECK_EQ(int(sexes.size()), 2);
        }
    }
}

TEST("Aussehen: gleicher Seed ergibt dasselbe und die Identitaet bleibt ueber Weltlagen gleich") {
    const game::NPCAppearanceGenerator generator(shippedCivil());
    for (uint32_t seed = 1; seed < 40; ++seed) {
        const CivilianLook calm = generator.generate(townsfolk(seed));
        const CivilianLook again = generator.generate(townsfolk(seed));
        CHECK(calm.identity == again.identity);
        CHECK(calm.clothing.drawn == again.clothing.drawn);
        CHECK_EQ(calm.preset, again.preset);
        for (int phase = 0; phase < game::WORLD_PHASES; ++phase) {
            NpcAppearanceRequest request = townsfolk(seed);
            request.phase = WorldPhase(phase);
            request.environment = {true, true};
            request.role = game::NpcRole::Vendor;
            CHECK(generator.generate(request).identity == calm.identity);
        }
        NpcAppearanceRequest restored = townsfolk(seed);
        restored.phase = WorldPhase::Restored;
        CHECK(generator.generate(restored).clothing.drawn == calm.clothing.drawn);
    }
}

TEST("Aussehen: Weltlagen aendern Kleidung und Verschmutzung") {
    const game::NPCAppearanceGenerator generator(shippedCivil());
    int changed = 0;
    float calmDirt = 0, ruinDirt = 0;
    for (uint32_t seed = 0; seed < 30; ++seed) {
        const CivilianLook calm = generator.generate(townsfolk(seed));
        NpcAppearanceRequest request = townsfolk(seed);
        request.phase = WorldPhase::Aftermath;
        const CivilianLook ruin = generator.generate(request);
        changed += ruin.clothing.drawn != calm.clothing.drawn;
        calmDirt += calm.dirt;
        ruinDirt += ruin.dirt;
    }
    CHECK(changed > 20);
    CHECK(ruinDirt > calmDirt + 5.0f);
}

TEST("Aussehen: benannte NPCs behalten ihr festgelegtes Aussehen") {
    const CivilCatalog& c = shippedCivil();
    const game::NPCAppearanceGenerator generator(c);
    for (const game::CharacterAppearanceDefinition& named : c.named) {
        NpcAppearanceRequest request = townsfolk(5);
        request.named = named.id;
        const CivilianLook look = generator.generate(request);
        request.seed = 999;
        request.district = game::MapId::Aussenbezirk;
        CHECK(generator.generate(request).identity == look.identity);
        CHECK(look.identity.species == named.species);
        CHECK(look.identity.sex == named.sex);
        CHECK_EQ(look.preset, named.preset);
        if (named.hair) CHECK_EQ(look.identity.hair, *named.hair);
        if (named.face) CHECK_EQ(look.identity.face, *named.face);
        checkRules(look);
    }
}

TEST("Aussehen: der Look wird zu einer Figur mit Gesicht, Frisur und Kopf") {
    const CivilCatalog& c = shippedCivil();
    const game::NPCAppearanceGenerator generator(c);
    std::set<int> faces, heads;
    for (uint32_t seed = 0; seed < 300; ++seed) {
        const CivilianLook look = generator.generate(townsfolk(seed, game::MapId::Atoxic));
        const game::Appearance a = game::civilianAppearance(look, c);
        CHECK(a.species == look.identity.species);
        if (a.species == Species::Automaton) {
            CHECK_EQ(int(a.face), 0);
            CHECK_EQ(int(a.mechanicalHead), look.identity.head + 1);
            heads.insert(look.identity.head);
        } else {
            CHECK(c.faceOf(a) == c.face(look.identity.face));
            CHECK_EQ(int(a.hairStyle), look.identity.hair + 1);
            faces.insert(look.identity.face);
        }
    }
    CHECK(faces.size() > 12);
    CHECK(heads.size() > 5);
}

TEST("Aussehen: Kodierung traegt Gesicht und Stile und liest alte Staende") {
    game::Appearance plain = game::nakedAppearance(Species::Human, true);
    std::vector<uint8_t> old = plain.encode();
    old[0] = 3;
    game::Appearance read;
    CHECK(game::Appearance::decode(old, read));
    CHECK(read == plain);
    CHECK_EQ(int(read.face), 0);

    game::Appearance styled = plain;
    styled.face = 2;
    styled.hairStyle = 3;
    styled.beardColour = 5;
    CHECK(game::Appearance::decode(styled.encode(), read));
    CHECK(read == styled);
    CHECK_EQ(read.beardColourIndex(), 4);
    CHECK(game::meshKey(styled) != game::meshKey(plain));
    game::Appearance otherFace = styled;
    otherFace.face = 3;
    CHECK(game::meshKey(otherFace) != game::meshKey(styled));
    game::Appearance dyed = styled;
    dyed.beardColour = 7;
    CHECK(game::meshKey(dyed) == game::meshKey(styled));
    CHECK(dyed.hash() != styled.hash());
}

TEST("Aussehen: die Weltlage durchlaeuft ihre Stufen in Sim-Zeit") {
    const game::PhaseTimings t = game::phaseTimings(shippedCivil());
    game::WorldStateOutfitController controller;
    controller.update(1, false, t);
    CHECK(controller.phase() == WorldPhase::Normal);
    controller.update(1, true, t);
    CHECK(controller.phase() == WorldPhase::Awakening);
    controller.update(t.awakening, true, t);
    CHECK(controller.phase() == WorldPhase::Encounter);
    controller.update(1000, true, t);
    CHECK(controller.phase() == WorldPhase::Encounter);
    controller.update(1, false, t);
    CHECK(controller.phase() == WorldPhase::Aftermath);
    controller.update(t.aftermath, false, t);
    CHECK(controller.phase() == WorldPhase::Reconstruction);
    controller.update(t.reconstruction, false, t);
    CHECK(controller.phase() == WorldPhase::Restored);
    controller.update(t.restored, false, t);
    CHECK(controller.phase() == WorldPhase::Normal);
    controller.force(WorldPhase::Encounter);
    controller.update(1, false, t);
    CHECK(controller.phase() == WorldPhase::Encounter);
    controller.force(std::nullopt);
    CHECK(controller.phase() == WorldPhase::Normal);
}

TEST("Spielstand: das gewaehlte Aussehen bleibt erhalten, auch unbekannte Ids") {
    const CivilCatalog& c = shippedCivil();
    game::Appearance look = game::nakedAppearance(Species::Dwarf, false);
    look.face = uint8_t(c.faceIndex("face_dwarf_m_b") + 1);
    look.hairStyle = uint8_t(c.hairIndex("hair_d_crown") + 1);
    look.beardStyle = uint8_t(c.beardIndex("beard_c_braided") + 1);
    look.beardColour = 4;
    look.colours[game::C_HAIR] = 6;

    game::SaveGame save;
    save.appearance = game::CharacterAppearancePersistence::capture(look, c);
    game::SaveGame read;
    std::vector<std::string> problems;
    CHECK(game::readSave(game::writeSave(save), read, problems));
    CHECK(read.appearance == save.appearance);
    game::Appearance restored = game::nakedAppearance(Species::Human, false);
    game::CharacterAppearancePersistence::apply(*read.appearance, restored, c);
    CHECK(restored.species == Species::Dwarf);
    CHECK_EQ(int(restored.face), int(look.face));
    CHECK_EQ(int(restored.hairStyle), int(look.hairStyle));
    CHECK_EQ(int(restored.beardStyle), int(look.beardStyle));
    CHECK_EQ(int(restored.beardColour), 4);
    CHECK_EQ(int(restored.colours[game::C_HAIR]), 6);

    game::SavedAppearance future = *save.appearance;
    future.hair = "frisur_von_morgen";
    game::Appearance fallback = restored;
    game::CharacterAppearancePersistence::apply(future, fallback, c);
    CHECK_EQ(int(fallback.hairStyle), 0);
    CHECK(game::CharacterAppearancePersistence::capture(fallback, c, future).hair == "frisur_von_morgen");
}
