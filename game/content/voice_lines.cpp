#include "game/content/voice_lines.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <iostream>
#include <iterator>

#include "engine/audio/wav.hpp"
#include "game/content/asset_paths.hpp"
#include "game/content/json_reader.hpp"
#include "game/sim/classes.hpp"

namespace game {
using namespace mm;

namespace {

const NameTable<ClassId> CLASSES{{"bollwerk", ClassId::Bollwerk}, {"feldscher", ClassId::Feldscher}, {"klinge", ClassId::Klinge}, {"schuetze", ClassId::Schuetze}, {"ronin", ClassId::Ronin}};
const NameTable<Sex> SEXES{{"female", Sex::Female}, {"male", Sex::Male}};

template <typename Entry>
void readBelonging(const JsonReader& r, Entry& entry) {
    r.flag("townsfolk", entry.townsfolk);
    r.choice("class", entry.cls, CLASSES, !entry.townsfolk);
    if (entry.townsfolk && r.has("class")) r.complain("entweder 'class' oder 'townsfolk'");
}

VoiceSpeaker readSpeaker(const JsonReader& r) {
    VoiceSpeaker speaker;
    speaker.id = r.text("id", true);
    readBelonging(r, speaker);
    r.flag("elder", speaker.elder);
    r.choice("sex", speaker.sex, SEXES, true);
    r.text("voice", true);
    r.text("sample", true);
    r.text("scold", speaker.townsfolk);
    return speaker;
}

VoiceLine readLine(const JsonReader& r) {
    VoiceLine line;
    line.id = r.text("id", true);
    line.text = r.text("text", true);
    line.spoken = r.text("spoken", true);
    readBelonging(r, line);
    r.flag("angry", line.angry);
    return line;
}

template <typename Entry>
void addUnique(const JsonReader& r, std::vector<Entry>& all, Entry entry) {
    if (indexOfId(all, entry.id) >= 0) r.complain("doppelte Kennung");
    all.push_back(std::move(entry));
}

std::vector<SoundBuffer> readTakes(const std::string& stem) {
    std::vector<SoundBuffer> takes;
    for (int take = 0; take < VoiceLibrary::MAX_TAKES; ++take) {
        std::vector<float> samples;
        std::string error;
        if (!readWav(stem + "_" + std::to_string(take) + ".wav", samples, error)) break;
        takes.push_back(SoundBuffer::fromFloat(samples));
    }
    return takes;
}

float longestSeconds(const std::vector<SoundBuffer>& takes) {
    size_t samples = 0;
    for (const SoundBuffer& take : takes) samples = std::max(samples, take.size());
    return float(samples) / float(Mixer::RATE);
}

}

std::string pathLine(const std::string& ability, int direction) {
    using Paths = std::array<const char*, EVOLUTION_DIRECTIONS>;
    static constexpr Paths PATHS{"flow", "ember", "oath"}, REMEDY_PATHS{"blood", "holy", "tech"};
    if (direction < 0 || direction >= EVOLUTION_DIRECTIONS) return ability;
    const auto& remedies = classDef(ClassId::Feldscher).skills;
    const bool heals = std::any_of(remedies.begin(), remedies.end(), [&](const SkillDef& skill) { return ability == skill.key; });
    return ability + "." + (heals ? REMEDY_PATHS : PATHS)[size_t(direction)];
}

std::string strikeLine(ClassId cls, int number) {
    static constexpr std::array<const char*, size_t(ClassId::Count)> SPOKEN_BY{"bollwerk", "feldscher", "klinge", "schuetze", "ronin"};
    return cls >= ClassId::Count ? std::string{} : std::string(SPOKEN_BY[size_t(cls)]) + "_strike_" + std::to_string(number + 1);
}

VoiceCast parseVoiceCast(const std::string& json, std::vector<std::string>& problems) {
    VoiceCast cast;
    JsonVal root;
    if (!parseJson(json, root)) {
        problems.push_back("kein gueltiges JSON");
        return cast;
    }
    const JsonReader r(root, "", problems);
    for (const JsonReader& speaker : r.list("speakers")) addUnique(speaker, cast.speakers, readSpeaker(speaker));
    for (const JsonReader& line : r.list("lines")) addUnique(line, cast.lines, readLine(line));
    return cast;
}

const VoiceCast& voiceCast() {
    static const VoiceCast cast = [] {
        std::vector<std::string> problems;
        std::ifstream in(resolveAssetPath("voice/lines.json"), std::ios::binary);
        const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        VoiceCast loaded = parseVoiceCast(text, problems);
        for (const std::string& problem : problems) std::cerr << "[Stimmen] lines.json" << problem << "\n";
        return loaded;
    }();
    return cast;
}

void VoiceLibrary::load(const VoiceCast& cast, const std::string& directory, SoundBank& bank) {
    recordings_.clear();
    if (directory.empty()) return;
    for (const VoiceSpeaker& speaker : cast.speakers)
        for (const VoiceLine& line : cast.lines) {
            if (!canSay(speaker, line)) continue;
            std::vector<SoundBuffer> takes = readTakes(directory + "/" + speaker.id + "/" + line.id);
            if (takes.empty()) continue;
            recordings_.push_back({speaker, line, {int(bank.sounds.size()), longestSeconds(takes), line.text, line.angry}});
            bank.sounds.push_back(std::move(takes));
        }
}

std::optional<SpokenLine> VoiceLibrary::heroLine(ClassId cls, Sex sex, const std::string& ability) const {
    for (const Recording& r : recordings_)
        if (!r.speaker.townsfolk && r.speaker.cls == cls && r.speaker.sex == sex && r.line.id == ability) return r.spoken;
    return std::nullopt;
}

std::optional<SpokenLine> VoiceLibrary::townLine(Sex sex, bool elder, const std::string& text) const {
    for (const Recording& r : recordings_)
        if (r.speaker.townsfolk && r.speaker.sex == sex && r.speaker.elder == elder && r.line.text == text) return r.spoken;
    return std::nullopt;
}

}
