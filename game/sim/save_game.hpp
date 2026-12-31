#pragma once
#include <array>
#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "game/content/battle_drama.hpp"
#include "game/sim/sound_mix.hpp"
#include "game/sim/voice_settings.hpp"
#include "game/content/maps.hpp"
#include "game/content/minimap_map.hpp"
#include "game/sim/appearance_persistence.hpp"
#include "game/sim/world_sim.hpp"
#include "game/ui/hero_menu.hpp"

namespace game {

struct SavedQuest {
    QuestProgress::State state = QuestProgress::Locked;
    int count = 0;
};

struct SavedPiece {
    int look = 0, slot = 0, item = 0;
    std::array<int, PIECE_COLOURS> colours{};
};

struct SavedGear {
    int cls = 0, slot = 0;
    std::string look;
};

struct SaveGame {
    int level = 1, xp = 0, coins = 0, keyLevel = 1;
    float gear = 1;
    std::map<std::string, int> items;
    std::map<std::string, SavedQuest> quests;
    std::optional<ClassId> cls;
    Sex sex = Sex::Female;
    std::vector<SavedPiece> outfit;
    std::optional<SavedAppearance> appearance;
    std::map<std::string, AbilityBuild> abilities;
    std::map<ClassId, std::string> paths;  // the path each class walks
    std::map<std::string, std::vector<MapPin>> pins;  // the player's map markers by map key
    std::map<std::string, int> materials;  // what world bosses leave behind
    std::set<std::string> looks;           // unlocked legendary looks
    std::vector<SavedGear> worn;
    std::string world, events;
    DramaLevel drama = DramaLevel::Full;
    SoundMix mix;
    VoiceTone tone = VoiceTone::Natural;
    bool headwearShown = true;
    bool lensEffects = true;
    double worldTime = 0;
};

constexpr double LONGEST_ABSENCE = 24.0 * 3600.0;
double absence(const SaveGame& save, double now);

std::string writeSave(const SaveGame& save);
bool readSave(const std::string& text, SaveGame& out, std::vector<std::string>& problems);

void storeOutfit(const HeroLoadouts& loadouts, SaveGame& save);
void restoreOutfit(const SaveGame& save, HeroLoadouts& loadouts);

using DistrictPins = std::array<MapPins, size_t(MapId::Count)>;
void storePins(const DistrictPins& pins, SaveGame& save);
void restorePins(const SaveGame& save, DistrictPins& pins);

std::filesystem::path defaultSavePath();

class SaveFile {
public:
    enum class Opened { Created, Loaded, Refused };

    Opened open(const std::filesystem::path& path, std::vector<std::string>& problems);
    bool store();
    bool active() const { return !path_.empty(); }
    const std::filesystem::path& path() const { return path_; }
    SaveGame& data() { return data_; }

private:
    std::filesystem::path path_;
    std::string written_;
    SaveGame data_;
};

}
