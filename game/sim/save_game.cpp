#include "game/sim/save_game.hpp"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>
#include <utility>
#include <system_error>

#include "game/content/json_reader.hpp"

namespace game {
namespace {

constexpr int SAVE_VERSION = 2;
constexpr int FIRST_VERSION_WITH_SEPARATE_PATHS = 2;
constexpr int MAX_COUNT = 1000000000;
constexpr int MAX_KEY_LEVEL = 1000;
constexpr float MAX_GEAR = 1000.0f;
constexpr float FARTHEST_PIN = 100000.0f;

const NameTable<ClassId> CLASS_NAMES = {{"bollwerk", ClassId::Bollwerk}, {"feldscher", ClassId::Feldscher},
                                        {"klinge", ClassId::Klinge},     {"schuetze", ClassId::Schuetze},
                                        {"ronin", ClassId::Ronin}};
const NameTable<DramaLevel> DRAMA_NAMES = {
    {dramaName(DramaLevel::Full), DramaLevel::Full}, {dramaName(DramaLevel::Calm), DramaLevel::Calm}, {dramaName(DramaLevel::Off), DramaLevel::Off}};
template <typename Value, size_t N>
NameTable<Value> tableOf(const std::array<const char*, N>& names) {
    NameTable<Value> table;
    for (size_t i = 0; i < N; ++i) table.emplace_back(names[i], Value(i));
    return table;
}
const NameTable<VoiceLevel> VOICE_LEVELS = tableOf<VoiceLevel>(VOICE_LEVEL_NAMES);
const NameTable<VoiceTone> VOICE_TONES = tableOf<VoiceTone>(VOICE_TONE_NAMES);
const NameTable<Sex> SEX_NAMES = {{"m", Sex::Male}, {"w", Sex::Female}};
const NameTable<QuestProgress::State> QUEST_STATES = {
    {"gesperrt", QuestProgress::Locked}, {"offen", QuestProgress::Active}, {"erledigt", QuestProgress::Done}};

const NameTable<GearSlot> SLOT_NAMES = {{"kopf", GearSlot::Head},     {"schultern", GearSlot::Shoulders}, {"oberteil", GearSlot::Top},
                                        {"beinkleid", GearSlot::Legs}, {"stiefel", GearSlot::Feet},        {"waffe", GearSlot::Weapon}};

template <typename Enum>
const char* nameOf(Enum value, const NameTable<Enum>& table) {
    for (const auto& [name, known] : table)
        if (known == value) return name;
    return table.front().first;
}

std::string quoted(const std::string& text) {
    std::string out = "\"";
    for (const char c : text) {
        if (c == '"' || c == '\\') out += '\\';
        out += c;
    }
    return out + "\"";
}

template <typename Container, typename Write>
void writeList(std::ostringstream& out, const char* key, const Container& all, Write write) {
    out << ",\n  " << quoted(key) << ": [";
    const char* separator = "\n    ";
    for (const auto& entry : all) {
        out << separator;
        write(entry);
        separator = ",\n    ";
    }
    out << "\n  ]";
}

SavedPiece readPiece(const JsonReader& r) {
    SavedPiece piece;
    r.whole("look", piece.look, 0, CLASS_LOOKS - 1, true);
    r.whole("slot", piece.slot, 0, EQ_ARMOUR_SLOTS - 1, true);
    r.whole("item", piece.item, 0, 255, true);
    const mm::JsonVal* colours = r.json().get("colours");
    for (size_t i = 0; colours && i < piece.colours.size() && i < colours->arr.size(); ++i)
        piece.colours[i] = int(colours->arr[i].asFloat());
    return piece;
}

constexpr int MAX_BYTE = 255;

void writeAppearance(std::ostringstream& out, const SavedAppearance& a) {
    out << ",\n  \"appearance\": {\"species\": " << quoted(a.species) << ", \"face\": " << quoted(a.face) << ", \"hair\": " << quoted(a.hair)
        << ", \"beard\": " << quoted(a.beard) << ", \"head\": " << quoted(a.head) << ", \"legacyHair\": " << a.legacyHair
        << ", \"legacyBeard\": " << a.legacyBeard << ", \"skin\": " << a.skinColour << ", \"eyes\": " << a.eyeColour
        << ", \"hairColour\": " << a.hairColour << ", \"beardColour\": " << a.beardColour << ", \"glow\": " << a.glowColour << "}";
}

SavedAppearance readAppearance(const JsonReader& r) {
    SavedAppearance a;
    a.species = r.text("species", true);
    a.face = r.text("face");
    a.hair = r.text("hair");
    a.beard = r.text("beard");
    a.head = r.text("head");
    r.whole("legacyHair", a.legacyHair, 0, MAX_BYTE);
    r.whole("legacyBeard", a.legacyBeard, 0, MAX_BYTE);
    r.whole("skin", a.skinColour, 0, MAX_BYTE);
    r.whole("eyes", a.eyeColour, 0, MAX_BYTE);
    r.whole("hairColour", a.hairColour, 0, MAX_BYTE);
    r.whole("beardColour", a.beardColour, 0, MAX_BYTE);
    r.whole("glow", a.glowColour, 0, MAX_BYTE);
    return a;
}

/** Saves from when legendary gear had values: owned items stand in their own list, worn ones beside their look. */
constexpr const char* LOOK_SUFFIX = ".look";
constexpr const char* OWN_CLOTHES = "garderobe";

void readLegendary(const JsonReader& r, SaveGame& save) {
    for (const JsonReader& entry : r.list("legendary")) save.looks.insert(entry.text("id", true) + LOOK_SUFFIX);
    for (const JsonReader& entry : r.list("materials")) entry.whole("count", save.materials[entry.text("id", true)], 0, MAX_COUNT, true);
    for (const JsonReader& entry : r.list("looks")) save.looks.insert(entry.text("id", true));
    for (const JsonReader& entry : r.list("worn")) {
        ClassId cls = ClassId::Klinge;
        GearSlot slot = GearSlot::Head;
        entry.choice("class", cls, CLASS_NAMES, true);
        entry.choice("slot", slot, SLOT_NAMES, true);
        std::string look = entry.text("look");
        if (const std::string item = entry.text("item"); look.empty() && !item.empty()) look = item + LOOK_SUFFIX;
        if (look != OWN_CLOTHES) save.worn.push_back({int(cls), int(slot), look});
    }
}

std::string mixText(const SoundMix& mix) {
    std::string text = "{";
    for (int k = 0; k < MIX_GROUPS; ++k) text += std::string(k ? ", " : "") + "\"" + MIX_KEYS[size_t(k)] + "\": " + std::to_string(mix.percent[size_t(k)]);
    return text + "}";
}

std::filesystem::path fromEnvironment(const char* name) {
    const char* value = std::getenv(name);
    return value && *value ? std::filesystem::path(value) : std::filesystem::path();
}

}

std::string writeSave(const SaveGame& save) {
    std::ostringstream out;
    out << "{\n  \"version\": " << SAVE_VERSION << ",\n  \"level\": " << save.level << ",\n  \"xp\": " << save.xp
        << ",\n  \"coins\": " << save.coins << ",\n  \"keyLevel\": " << save.keyLevel << ",\n  \"gear\": " << save.gear;
    if (save.cls)
        out << ",\n  \"class\": " << quoted(nameOf(*save.cls, CLASS_NAMES)) << ",\n  \"sex\": " << quoted(nameOf(save.sex, SEX_NAMES));
    out << ",\n  \"drama\": " << quoted(nameOf(save.drama, DRAMA_NAMES)) << ",\n  \"mix\": " << mixText(save.mix) << ",\n  \"tone\": " << quoted(nameOf(save.tone, VOICE_TONES));
    out << ",\n  \"headwearShown\": " << (save.headwearShown ? "true" : "false");
    out << ",\n  \"lensEffects\": " << (save.lensEffects ? "true" : "false");
    if (save.appearance) writeAppearance(out, *save.appearance);
    writeList(out, "items", save.items, [&](const auto& item) {
        out << "{\"id\": " << quoted(item.first) << ", \"count\": " << item.second << "}";
    });
    writeList(out, "quests", save.quests, [&](const auto& quest) {
        out << "{\"id\": " << quoted(quest.first) << ", \"state\": " << quoted(nameOf(quest.second.state, QUEST_STATES))
            << ", \"count\": " << quest.second.count << "}";
    });
    writeList(out, "abilities", save.abilities, [&](const auto& ability) {
        out << "{\"id\": " << quoted(ability.first) << ", \"nodes\": [";
        const char* separator = "";
        for (int n = 0; n < EVOLUTION_NODES; ++n)
            if (ability.second.has(n)) out << std::exchange(separator, ", ") << n;
        out << "]}";
    });
    writeList(out, "paths", save.paths, [&](const auto& walked) { out << "{\"class\": " << quoted(nameOf(walked.first, CLASS_NAMES)) << ", \"path\": " << quoted(walked.second) << "}"; });
    const auto counted = [&](const char* count) {
        return [&out, count](const auto& entry) { out << "{\"id\": " << quoted(entry.first) << ", " << quoted(count) << ": " << entry.second << "}"; };
    };
    writeList(out, "materials", save.materials, counted("count"));
    writeList(out, "looks", save.looks, [&](const std::string& id) { out << "{\"id\": " << quoted(id) << "}"; });
    writeList(out, "worn", save.worn, [&](const SavedGear& gear) {
        out << "{\"class\": " << quoted(nameOf(ClassId(gear.cls), CLASS_NAMES)) << ", \"slot\": " << quoted(nameOf(GearSlot(gear.slot), SLOT_NAMES)) << ", \"look\": " << quoted(gear.look) << "}";
    });
    writeList(out, "outfit", save.outfit, [&](const SavedPiece& piece) {
        out << "{\"look\": " << piece.look << ", \"slot\": " << piece.slot << ", \"item\": " << piece.item << ", \"colours\": [";
        for (size_t i = 0; i < piece.colours.size(); ++i) out << (i ? ", " : "") << piece.colours[i];
        out << "]}";
    });
    std::vector<std::pair<std::string, MapPin>> pins;
    for (const auto& [map, set] : save.pins)
        for (const MapPin& pin : set) pins.push_back({map, pin});
    writeList(out, "pins", pins, [&](const auto& pin) {
        out << "{\"map\": " << quoted(pin.first) << ", \"x\": " << pin.second.at.x << ", \"z\": " << pin.second.at.y
            << ", \"colour\": " << int(pin.second.colour) << "}";
    });
    if (!save.world.empty()) out << ",\n  \"worldTime\": " << int64_t(save.worldTime) << ",\n  \"world\": " << save.world;
    if (!save.events.empty()) out << ",\n  \"worldEvents\": " << save.events;
    out << "\n}\n";
    return out.str();
}

double absence(const SaveGame& save, double now) {
    return save.worldTime > 0 ? std::clamp(now - save.worldTime, 0.0, LONGEST_ABSENCE) : 0.0;
}

namespace {
constexpr int BRIDGED_WEB_NODES = 109, BRIDGED_SPOKES_PER_DIRECTION = 4, BRIDGED_BORDER_SPOKE = 3;
constexpr int NO_LONGER_THERE = -1;

int nodeOfBridgedWeb(int node) {
    if (node >= BRIDGED_WEB_NODES - 1) return NO_LONGER_THERE;
    const int turned = spokeOfNode(node) + 1, place = turned % BRIDGED_SPOKES_PER_DIRECTION;
    if (place == BRIDGED_BORDER_SPOKE) return NO_LONGER_THERE;
    const int direction = turned / BRIDGED_SPOKES_PER_DIRECTION % FIRST_DIRECTIONS;
    return webNode(direction * SPOKES_PER_DIRECTION + place, ringOfNode(node));
}

AbilityBuild readNodes(const JsonReader& entry, int version) {
    AbilityBuild build;
    if (const mm::JsonVal* nodes = entry.json().get("nodes")) {
        for (const mm::JsonVal& value : nodes->arr) {
            const bool bridged = version < FIRST_VERSION_WITH_SEPARATE_PATHS;
            const int stored = value.asInt(-1);
            if (stored < 0 || stored >= (bridged ? BRIDGED_WEB_NODES : EVOLUTION_NODES)) {
                entry.complain("'nodes' nennt einen Knoten, den es nicht gibt");
                continue;
            }
            const int node = bridged ? nodeOfBridgedWeb(stored) : stored;
            if (node != NO_LONGER_THERE) build = build.withNode(node);
        }
        return build;
    }
    const mm::JsonVal* stored = entry.json().get("ranks");
    if (!stored || stored->arr.size() != size_t(FIRST_DIRECTIONS)) {
        entry.complain("'nodes' oder 'ranks' fehlt");
        return build;
    }
    for (int d = 0; d < FIRST_DIRECTIONS; ++d) {
        const int rank = stored->arr[size_t(d)].asInt(-1);
        if (rank < 0 || rank > EVOLUTION_RANKS) entry.complain("'ranks' muss zwischen 0 und 3 liegen");
        else build = build.with(d, rank);
    }
    return build;
}

bool flashesWereSwitchedOff(const JsonReader& r) {
    bool flashes = true;
    r.flag("impactFrames", flashes);
    return !flashes;
}
/** Saves from before the mixing desk only knew how loud people speak. */
void readMix(const JsonReader& r, SoundMix& mix) {
    if (r.has("voices")) {
        VoiceLevel level = VoiceLevel::Full;
        r.choice("voices", level, VOICE_LEVELS);
        mix.slide(MixGroup::Voices, voiceVolume(level) * 100.0f / float(SoundMix::most(MixGroup::Voices)));
    }
    if (!r.has("mix")) return;
    const JsonReader stored = r.child("mix");
    for (int k = 0; k < MIX_GROUPS; ++k) stored.whole(MIX_KEYS[size_t(k)], mix.percent[size_t(k)], 0, SoundMix::most(MixGroup(k)));
}
}  // namespace

bool readSave(const std::string& text, SaveGame& out, std::vector<std::string>& problems) {
    mm::JsonVal root;
    if (!mm::parseJson(text, root)) {
        problems.push_back("kein gueltiges JSON");
        return false;
    }
    const size_t before = problems.size();
    const JsonReader r(root, "spielstand", problems);
    int version = 0;
    r.whole("version", version, 1, SAVE_VERSION, true);
    SaveGame save;
    r.whole("level", save.level, 1, MAX_HERO_LEVEL, true);
    r.whole("xp", save.xp, 0, MAX_COUNT);
    r.whole("coins", save.coins, 0, MAX_COUNT);
    r.whole("keyLevel", save.keyLevel, 1, MAX_KEY_LEVEL);
    r.number("gear", save.gear, 1.0f, MAX_GEAR);
    if (r.has("drama")) r.choice("drama", save.drama, DRAMA_NAMES);
    else if (flashesWereSwitchedOff(r)) save.drama = DramaLevel::Calm;
    readMix(r, save.mix);
    if (r.has("tone")) r.choice("tone", save.tone, VOICE_TONES);
    r.flag("headwearShown", save.headwearShown);
    r.flag("lensEffects", save.lensEffects);
    if (r.has("class")) {
        ClassId cls = ClassId::Klinge;
        r.choice("class", cls, CLASS_NAMES);
        r.choice("sex", save.sex, SEX_NAMES, true);
        save.cls = cls;
    }
    if (r.has("appearance")) save.appearance = readAppearance(r.child("appearance"));
    for (const JsonReader& item : r.list("items")) {
        int count = 0;
        item.whole("count", count, 0, MAX_COUNT, true);
        save.items[item.text("id", true)] = count;
    }
    for (const JsonReader& entry : r.list("quests")) {
        SavedQuest quest;
        entry.choice("state", quest.state, QUEST_STATES, true);
        entry.whole("count", quest.count, 0, MAX_COUNT);
        save.quests[entry.text("id", true)] = quest;
    }
    for (const JsonReader& entry : r.list("abilities")) save.abilities[entry.text("id", true)] = readNodes(entry, version);
    for (const JsonReader& entry : r.list("paths")) {
        ClassId cls = ClassId::Klinge;
        entry.choice("class", cls, CLASS_NAMES, true);
        save.paths[cls] = entry.text("path", true);
    }
    readLegendary(r, save);
    if (r.has("world")) {
        const mm::JsonVal* written = root.get("worldTime");
        save.worldTime = written && written->kind == mm::JsonVal::Num ? written->num : 0.0;
        save.world = mm::writeJson(*root.get("world"));
    }
    if (r.has("worldEvents")) save.events = mm::writeJson(*root.get("worldEvents"));
    for (const JsonReader& piece : r.list("outfit")) save.outfit.push_back(readPiece(piece));
    for (const JsonReader& entry : r.list("pins")) {
        MapPin pin;
        int colour = 0;
        entry.number("x", pin.at.x, -FARTHEST_PIN, FARTHEST_PIN, true);
        entry.number("z", pin.at.y, -FARTHEST_PIN, FARTHEST_PIN, true);
        entry.whole("colour", colour, 0, 255);
        pin.colour = uint8_t(colour);
        save.pins[entry.text("map", true)].push_back(pin);
    }
    if (problems.size() != before) return false;
    out = std::move(save);
    return true;
}

void storeOutfit(const HeroLoadouts& loadouts, SaveGame& save) {
    save.outfit.clear();
    for (int look = 0; look < CLASS_LOOKS; ++look)
        for (int slot = 0; slot < EQ_ARMOUR_SLOTS; ++slot) {
            if (!loadouts.altered(look, slot)) continue;
            SavedPiece piece{look, slot, loadouts.armour(look)[size_t(slot)], {}};
            for (size_t c = 0; c < piece.colours.size(); ++c) piece.colours[c] = loadouts.pieceColours(look)[size_t(slot)][c];
            save.outfit.push_back(piece);
        }
}

void restoreOutfit(const SaveGame& save, HeroLoadouts& loadouts) {
    for (const SavedPiece& piece : save.outfit) {
        if (!loadouts.put(piece.look, piece.slot, piece.item)) continue;
        for (size_t c = 0; c < piece.colours.size(); ++c) loadouts.putColour(piece.look, piece.slot, int(c), piece.colours[c]);
    }
}

void storePins(const DistrictPins& pins, SaveGame& save) {
    for (size_t m = 0; m < pins.size(); ++m) {
        const std::string key = mapInfo(MapId(m)).key;
        if (pins[m].all().empty()) save.pins.erase(key);
        else save.pins[key] = pins[m].all();
    }
}

void restorePins(const SaveGame& save, DistrictPins& pins) {
    for (size_t m = 0; m < pins.size(); ++m)
        if (const auto saved = save.pins.find(mapInfo(MapId(m)).key); saved != save.pins.end()) pins[m].restore(saved->second);
}

std::filesystem::path defaultSavePath() {
    std::filesystem::path base = fromEnvironment("APPDATA");
    if (base.empty()) base = fromEnvironment("XDG_DATA_HOME");
    if (base.empty()) {
        const std::filesystem::path home = fromEnvironment("HOME");
        if (home.empty()) return {};
        base = home / ".local" / "share";
    }
    return base / "mmairpg" / "spielstand.json";
}

SaveFile::Opened SaveFile::open(const std::filesystem::path& path, std::vector<std::string>& problems) {
    path_.clear();
    written_.clear();
    data_ = SaveGame{};
    std::error_code ec;
    const bool exists = std::filesystem::exists(path, ec);
    if (ec) {
        problems.push_back(ec.message());
        return Opened::Refused;
    }
    if (exists) {
        std::ifstream file(path, std::ios::binary);
        const std::string text{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
        if (!file || !readSave(text, data_, problems)) return Opened::Refused;
        written_ = writeSave(data_);
    }
    path_ = path;
    return exists ? Opened::Loaded : Opened::Created;
}

bool SaveFile::store() {
    if (!active()) return false;
    const std::string text = writeSave(data_);
    if (text == written_) return true;
    std::error_code ec;
    if (path_.has_parent_path()) std::filesystem::create_directories(path_.parent_path(), ec);
    std::filesystem::path temporary = path_;
    temporary += ".neu";
    {
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        file << text;
        file.close();
        if (!file) return false;
    }
    std::filesystem::rename(temporary, path_, ec);
    if (ec) return false;
    written_ = text;
    return true;
}

}
