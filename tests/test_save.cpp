#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "game/content/civil_defs.hpp"
#include "game/content/enemy_defs.hpp"
#include "game/sim/district_world.hpp"
#include "game/sim/save_game.hpp"
#include "game/sim/skill_points.hpp"
#include "tests/test.hpp"

using game::SaveFile;
using game::SaveGame;

namespace {

struct TempSave {
    std::filesystem::path dir;
    std::filesystem::path file;

    explicit TempSave(const char* name)
        : dir(std::filesystem::temp_directory_path() / (std::string("mm_save_") + name)), file(dir / "tief" / "spielstand.json") {
        std::filesystem::remove_all(dir);
    }
    ~TempSave() { std::filesystem::remove_all(dir); }
};

SaveGame sample() {
    SaveGame save;
    save.level = 7;
    save.xp = 40;
    save.coins = 1234;
    save.keyLevel = 4;
    save.gear = 1.25f;
    save.cls = game::ClassId::Schuetze;
    save.sex = game::Sex::Male;
    save.items["gibt_es_nicht_mehr"] = 3;
    save.quests["alte_aufgabe"] = {game::QuestProgress::Done, 2};
    save.outfit.push_back({1, 0, 0, {}});
    save.world = game::DistrictWorld(game::districtCatalog(), 11).write();
    save.worldTime = 1700000000.0;
    return save;
}

std::unique_ptr<game::WorldSim> heroSim(const game::EnemyCatalog& enemies) {
    static const mm::Heightfield ground;
    auto sim = std::make_unique<game::WorldSim>(ground, 7u, [](float, float, float, std::vector<mm::Collider>&) {});
    sim->setEnemies(&enemies);
    sim->spawnPlayer("Held", {0, 0});
    return sim;
}

}  // namespace

TEST("Spielstand: Schreiben und Lesen ergibt dasselbe") {
    const SaveGame save = sample();
    SaveGame read;
    std::vector<std::string> problems;
    CHECK(game::readSave(game::writeSave(save), read, problems));
    CHECK(problems.empty());
    SaveGame same = read;
    same.world = save.world;
    CHECK(game::writeSave(same) == game::writeSave(save));
    mm::JsonVal world;
    CHECK(mm::parseJson(read.world, world));
    game::DistrictWorld restored(game::districtCatalog(), 99);
    CHECK(restored.read(world, problems));
    CHECK(problems.empty());
    CHECK_EQ(restored.write(), save.world);
    CHECK_NEAR(game::absence(read, 1700003600.0), 3600.0, 1.0);
    CHECK_NEAR(game::absence(read, 1900000000.0), game::LONGEST_ABSENCE, 1.0);
    CHECK_NEAR(game::absence(read, 1600000000.0), 0.0, 1e-6);
    CHECK_EQ(read.level, 7);
    CHECK(read.cls == game::ClassId::Schuetze);
    CHECK_EQ(int(read.outfit.size()), 1);
}

TEST("Spielstand: eine neue Datei entsteht samt Ordner und wird wieder geladen") {
    const TempSave temp("neu");
    std::vector<std::string> problems;
    SaveFile first;
    CHECK(first.open(temp.file, problems) == SaveFile::Opened::Created);
    first.data() = sample();
    CHECK(first.store());
    SaveFile second;
    CHECK(second.open(temp.file, problems) == SaveFile::Opened::Loaded);
    CHECK_EQ(second.data().coins, 1234);
}

TEST("Spielstand: eine kaputte oder neuere Datei wird nie ueberschrieben") {
    for (const char* content : {"{ kaputt", "{\"version\": 99, \"level\": 3}", "{\"version\": 1, \"level\": -4}"}) {
        const TempSave temp("kaputt");
        std::filesystem::create_directories(temp.file.parent_path());
        std::ofstream(temp.file) << content;
        std::vector<std::string> problems;
        SaveFile file;
        CHECK(file.open(temp.file, problems) == SaveFile::Opened::Refused);
        CHECK(!problems.empty());
        CHECK(!file.store());
        std::ifstream in(temp.file);
        const std::string kept{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        CHECK(kept == content);
    }
}

TEST("Spielstand: der Fortschritt des Helden kommt in der naechsten Sitzung wieder an") {
    const game::EnemyCatalog& enemies = game::enemyCatalog();
    CHECK(!enemies.items.empty());
    CHECK(!enemies.quests.empty());
    SaveGame save = sample();
    save.items[enemies.items[0].id] = 2;
    save.quests[enemies.quests[0].id] = {game::QuestProgress::Active, 1};

    const auto sim = heroSim(enemies);
    sim->restoreProgress(save);
    CHECK_EQ(sim->progress().level, 7);
    CHECK_EQ(sim->progress().coins, 1234);
    CHECK_EQ(sim->progress().items[0], 2);
    CHECK_NEAR(sim->gearScore(), 1.25f, 1e-4f);
    CHECK_EQ(sim->run().keyLevel, 4);

    SaveGame again = save;
    sim->grantExperience(10);
    sim->saveProgress(again);
    CHECK_EQ(again.xp, 50);
    CHECK_EQ(again.items[enemies.items[0].id], 2);
    CHECK_EQ(again.items["gibt_es_nicht_mehr"], 3);
    CHECK(again.quests["alte_aufgabe"].state == game::QuestProgress::Done);
    CHECK(again.quests[enemies.quests[0].id].state == game::QuestProgress::Active);
}

TEST("Spielstand: die geaenderte Ausruestung wird wieder angelegt") {
    game::HeroLoadouts worn, fresh;
    for (int look = 0; look < game::CLASS_LOOKS; ++look) {
        game::Appearance base;
        base.equipment[game::EQ_HEAD] = 1;
        worn.setBase(look, base);
        fresh.setBase(look, base);
    }
    CHECK(worn.put(2, game::EQ_HEAD, game::ITEM_NONE));
    SaveGame save;
    game::storeOutfit(worn, save);
    CHECK_EQ(int(save.outfit.size()), 1);
    game::restoreOutfit(save, fresh);
    CHECK_EQ(int(fresh.armour(2)[game::EQ_HEAD]), int(game::ITEM_NONE));
    CHECK_EQ(int(fresh.armour(3)[game::EQ_HEAD]), 1);
}

TEST("Spielstand: Kartenmarkierungen bleiben je Bezirk erhalten") {
    game::DistrictPins set, loaded;
    game::MapPins& city = set[size_t(game::MapId::Innenstadt)];
    city.click({-512.25f, 80.5f}, 5);
    city.click({40, 7}, 5);
    set[size_t(game::MapId::Aussenbezirk)].click({3, 4}, 5);
    SaveGame save, read;
    save.pins["gibt_es_nicht_mehr"] = {{{1, 2}, 3}};
    game::storePins(set, save);
    std::vector<std::string> problems;
    CHECK(game::readSave(game::writeSave(save), read, problems));
    game::restorePins(read, loaded);
    const auto& pins = loaded[size_t(game::MapId::Innenstadt)].all();
    CHECK_EQ(pins.size(), size_t(2));
    CHECK_NEAR(pins[0].at.x, -512.25, 1e-2);
    CHECK_NEAR(pins[0].at.y, 80.5, 1e-2);
    CHECK_EQ(int(pins[1].colour), int(city.all()[1].colour));
    CHECK_EQ(loaded[size_t(game::MapId::Aussenbezirk)].all().size(), size_t(1));
    CHECK_EQ(read.pins["gibt_es_nicht_mehr"].size(), size_t(1));

    CHECK(city.remove({40, 7}, 5) && city.remove({-512, 80}, 5));
    game::storePins(set, read);
    CHECK(!read.pins.contains("innenstadt"));
}

TEST("Spielstand: das gewaehlte Aussehen kommt nach Schreiben und Lesen wieder an, unbekannte Ids bleiben") {
    const game::CivilCatalog& catalog = game::civilCatalog();
    game::Appearance chosen = game::nakedAppearance(game::Species::Dwarf, false);
    chosen.hairStyle = uint8_t(catalog.hairIndex("hair_d_crown") + 1);
    chosen.beardStyle = uint8_t(catalog.beardIndex("beard_c_braided") + 1);
    chosen.face = uint8_t(catalog.faceIndex("face_dwarf_m_b") + 1);
    chosen.beardColour = 4;
    chosen.colours[game::C_SKIN] = 2;
    chosen.colours[game::C_HAIR] = 5;
    game::SaveGame save;
    save.appearance = game::CharacterAppearancePersistence::capture(chosen, catalog);
    game::SaveGame read;
    std::vector<std::string> problems;
    CHECK(game::readSave(game::writeSave(save), read, problems));
    CHECK(read.appearance.has_value());
    const game::Appearance restored = game::heroBase(game::nakedAppearance(game::Species::Human, false), &*read.appearance, catalog);
    CHECK(restored.species == game::Species::Dwarf);
    CHECK_EQ(int(restored.hairStyle), int(chosen.hairStyle));
    CHECK_EQ(int(restored.beardStyle), int(chosen.beardStyle));
    CHECK_EQ(int(restored.face), int(chosen.face));
    CHECK_EQ(int(restored.beardColour), 4);
    CHECK_EQ(int(restored.colours[game::C_SKIN]), 2);
    CHECK_EQ(int(restored.colours[game::C_HAIR]), 5);
    read.appearance->hair = "frisur_von_morgen";
    game::Appearance edited = game::heroBase(restored, &*read.appearance, catalog);
    edited.colours[game::C_HAIR] = 1;
    const game::SavedAppearance again = game::CharacterAppearancePersistence::capture(edited, catalog, *read.appearance);
    CHECK_EQ(again.hair, std::string("frisur_von_morgen"));
    CHECK_EQ(again.hairColour, 1);
}

TEST("Spielstand: die Startstufe hebt an, senkt nie und gibt Punkte frei") {
    const game::EnemyCatalog enemies;
    const auto sim = heroSim(enemies);
    sim->raiseLevel(game::MAX_HERO_LEVEL + 5);
    CHECK_EQ(sim->progress().level, game::MAX_HERO_LEVEL);
    CHECK_EQ(game::skillPoints().available(sim->progress().evolution, game::ClassId::Klinge, sim->progress().level), game::skillPoints().budget(game::MAX_HERO_LEVEL));
    sim->raiseLevel(1);
    CHECK_EQ(sim->progress().level, game::MAX_HERO_LEVEL);
}

TEST("Spielstand: eine ausgeblendete Kopfbedeckung bleibt ausgeblendet, aeltere Staende zeigen sie") {
    SaveGame save;
    save.headwearShown = false;
    std::string text = game::writeSave(save);
    SaveGame loaded;
    std::vector<std::string> problems;
    CHECK(game::readSave(text, loaded, problems));
    CHECK(!loaded.headwearShown);
    const std::string entry = ",\n  \"headwearShown\": false";
    CHECK(text.find(entry) != std::string::npos);
    text.erase(text.find(entry), entry.size());
    SaveGame older;
    CHECK(game::readSave(text, older, problems));
    CHECK(older.headwearShown);
}

TEST("Spielstand: abgeschaltete Linseneffekte bleiben aus") {
    SaveGame save;
    CHECK(save.lensEffects);
    save.lensEffects = false;
    SaveGame loaded;
    std::vector<std::string> problems;
    CHECK(game::readSave(game::writeSave(save), loaded, problems));
    CHECK(!loaded.lensEffects);
}

TEST("Spielstand: abgeschaltete Trefferblitze eines aelteren Stands bleiben aus") {
    SaveGame save;
    save.drama = game::DramaLevel::Full;
    std::string text = game::writeSave(save);
    const std::string drama = "\"drama\": \"voll\"";
    CHECK(text.find(drama) != std::string::npos);
    text.replace(text.find(drama), drama.size(), "\"impactFrames\": false");
    SaveGame loaded;
    std::vector<std::string> problems;
    CHECK(game::readSave(text, loaded, problems));
    CHECK(loaded.drama == game::DramaLevel::Calm);
}

TEST("Spielstand: das Mischpult und der Klang der Heldenstimme bleiben") {
    game::SaveGame save;
    save.mix.set(game::MixGroup::Music, 30);
    save.mix.set(game::MixGroup::Voices, 150);
    save.tone = game::VoiceTone::Deep;
    game::SaveGame loaded;
    std::vector<std::string> problems;
    CHECK(game::readSave(game::writeSave(save), loaded, problems));
    CHECK(loaded.mix == save.mix);
    CHECK(loaded.tone == game::VoiceTone::Deep);
}

TEST("Spielstand: alte Staende behalten ihre leisen Stimmen, der Rest ist wie gemischt") {
    game::SaveGame loaded;
    std::vector<std::string> problems;
    CHECK(game::readSave("{\"version\": 1, \"level\": 3, \"voices\": \"aus\"}", loaded, problems));
    CHECK_EQ(loaded.mix.of(game::MixGroup::Voices), 0);
    CHECK_EQ(loaded.mix.of(game::MixGroup::Music), 100);
    game::SaveGame older;
    CHECK(game::readSave("{\"version\": 1, \"level\": 3}", older, problems));
    CHECK(older.mix == game::SoundMix{});
}

TEST("Mischpult: Regler rasten ein und bleiben in ihren Grenzen") {
    game::SoundMix mix;
    mix.slide(game::MixGroup::Music, 0.52f);
    CHECK_EQ(mix.of(game::MixGroup::Music), 100);
    mix.step(game::MixGroup::Master, 9);
    CHECK_EQ(mix.of(game::MixGroup::Master), 100);
    mix.step(game::MixGroup::Effects, -99);
    CHECK_EQ(mix.of(game::MixGroup::Effects), 0);
}

TEST("Stimmeinstellung: jeder Druck geht eine Stufe weiter und kommt wieder am Anfang an") {
    game::VoiceTone tone = game::VoiceTone::Natural;
    for (int i = 0; i < int(game::VoiceTone::Count); ++i) tone = game::nextVoiceTone(tone);
    CHECK(tone == game::VoiceTone::Natural);
    CHECK(game::tonePitch(game::VoiceTone::Deep) < 1.0f && game::tonePitch(game::VoiceTone::Bright) > 1.0f);
}
