#include "game/content/voice_lines.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <fstream>
#include <iostream>
#include <iterator>
#include <thread>

#include "engine/audio/ogg.hpp"
#include "engine/audio/wav.hpp"
#include "game/content/asset_paths.hpp"
#include "game/content/json_reader.hpp"
#include "game/sim/classes.hpp"

namespace game {
using namespace mm;

namespace {

const NameTable<ClassId> CLASSES{{"bollwerk", ClassId::Bollwerk}, {"feldscher", ClassId::Feldscher}, {"klinge", ClassId::Klinge}, {"schuetze", ClassId::Schuetze}, {"ronin", ClassId::Ronin}};
const NameTable<Sex> SEXES{{"female", Sex::Female}, {"male", Sex::Male}};

Townsfolk readTownsfolkKind(const JsonReader& r) {
    bool child = false, automaton = false;
    r.flag("child", child);
    r.flag("automaton", automaton);
    if (automaton) return Townsfolk::Porter;
    return child ? Townsfolk::Child : Townsfolk::Adult;
}

template <typename Entry>
void readBelonging(const JsonReader& r, Entry& entry) {
    r.flag("townsfolk", entry.townsfolk);
    if (r.has("speakers") || r.has("cast")) return;
    r.choice("class", entry.cls, CLASSES, !entry.townsfolk);
    if (entry.townsfolk && r.has("class")) r.complain("entweder 'class' oder 'townsfolk'");
}

VoiceSpeaker readSpeaker(const JsonReader& r) {
    VoiceSpeaker speaker;
    speaker.id = r.text("id", true);
    readBelonging(r, speaker);
    r.flag("cast", speaker.cast);
    r.flag("elder", speaker.elder);
    r.choice("sex", speaker.sex, SEXES, true);
    r.text("voice", true);
    r.text("sample", true);
    speaker.kind = readTownsfolkKind(r);
    r.text("scold", speaker.townsfolk && speaker.kind == Townsfolk::Adult);
    return speaker;
}

VoiceLine readLine(const JsonReader& r) {
    VoiceLine line;
    line.id = r.text("id", true);
    line.text = r.text("text", true);
    line.spoken = r.text("spoken", true);
    readBelonging(r, line);
    line.speakers = r.texts("speakers");
    r.flag("angry", line.angry);
    line.cry = r.has("cry");
    if (r.has("sex")) r.choice("sex", line.sex.emplace(), SEXES);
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
        const std::string name = stem + "_" + std::to_string(take);
        SoundBuffer spoken;
        if (!readOgg(name + ".ogg", spoken)) {
            std::vector<float> samples;
            std::string error;
            if (!readWav(name + ".wav", samples, error)) break;
            spoken = SoundBuffer::fromFloat(samples);
        }
        takes.push_back(std::move(spoken));
    }
    return takes;
}

std::vector<std::vector<SoundBuffer>> readAll(const std::vector<std::string>& stems) {
    constexpr unsigned MOST_READERS = 12;
    std::vector<std::vector<SoundBuffer>> takes(stems.size());
    std::atomic<size_t> next{0};
    std::vector<std::thread> readers;
    for (unsigned k = 0; k < std::clamp(std::thread::hardware_concurrency(), 1u, MOST_READERS); ++k)
        readers.emplace_back([&] {
            for (size_t i = next++; i < stems.size(); i = next++) takes[i] = readTakes(stems[i]);
        });
    for (std::thread& reader : readers) reader.join();
    return takes;
}

float longestSeconds(const std::vector<SoundBuffer>& takes) {
    size_t samples = 0;
    for (const SoundBuffer& take : takes) samples = std::max(samples, take.size());
    return float(samples) / float(Mixer::RATE);
}

}

namespace {
ClassId classWith(const std::string& ability) {
    for (int c = 0; c < int(ClassId::Count); ++c) {
        const auto& skills = classDef(ClassId(c)).skills;
        if (std::any_of(skills.begin(), skills.end(), [&](const SkillDef& skill) { return ability == skill.key; })) return ClassId(c);
    }
    return ClassId::Count;
}
}

std::string pathLine(const std::string& ability, int direction) {
    using Paths = std::array<const char*, EVOLUTION_DIRECTIONS>;
    static constexpr std::array<Paths, size_t(ClassId::Count)> PATHS{{{"flow", "ember", "oath", "lightning", "water", "thorns"},
                                                                      {"blood", "holy", "tech", "water", "nature", "wind"},
                                                                      {"flow", "ember", "oath", "shadow", "ice", "fire"},
                                                                      {"flow", "ember", "oath", "wind", "poison", "earth"},
                                                                      {"flow", "ember", "oath", "wind", "shade", "bloom"}}};
    const ClassId cls = classWith(ability);
    if (direction < 0 || direction >= EVOLUTION_DIRECTIONS || cls == ClassId::Count) return ability;
    return ability + "." + PATHS[size_t(cls)][size_t(direction)];
}

namespace {
std::string className(ClassId cls) {
    static constexpr std::array<const char*, size_t(ClassId::Count)> SPOKEN_BY{"bollwerk", "feldscher", "klinge", "schuetze", "ronin"};
    return cls >= ClassId::Count ? std::string{} : SPOKEN_BY[size_t(cls)];
}

std::string classLine(ClassId cls, const char* occasion, int number) {
    return cls >= ClassId::Count ? std::string{} : className(cls) + "_" + occasion + "_" + std::to_string(number + 1);
}
}

std::string strikeLine(ClassId cls, int number) { return classLine(cls, "strike", number); }

std::string variantLine(const std::string& ability, int number) { return number <= 0 ? ability : ability + "_" + std::to_string(number + 1); }

int momentLines(HeroMoment moment) { return moment == HeroMoment::Hurt || moment == HeroMoment::Spree ? 2 : 1; }

std::string momentLine(ClassId cls, HeroMoment moment, int number) {
    static constexpr std::array<const char*, 6> OCCASIONS{"hurt", "spree", "dodge", "fallen", "titan", "victory"};
    return classLine(cls, OCCASIONS[size_t(moment)], number);
}

std::string teaseLine(ClassId cls, Sex sex, int number) { return classLine(cls, sex == Sex::Female ? "tease_f" : "tease_m", number); }

std::string cryLine(ClassId cls, HeroVoice cry) {
    static constexpr std::array<const char*, 4> CRIES{"cry_effort", "cry_roar", "cry_pain", "cry_death"};
    return className(cls) + "_" + CRIES[size_t(cry)];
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
    cast_.clear();
    if (directory.empty()) return;
    std::vector<std::pair<const VoiceSpeaker*, const VoiceLine*>> parts;
    std::vector<std::string> stems;
    for (const VoiceSpeaker& speaker : cast.speakers)
        for (const VoiceLine& line : cast.lines)
            if (canSay(speaker, line)) parts.emplace_back(&speaker, &line), stems.push_back(directory + "/" + speaker.id + "/" + line.id);
    std::vector<std::vector<SoundBuffer>> recorded = readAll(stems);
    for (size_t i = 0; i < parts.size(); ++i) {
        const auto [speaker, line] = parts[i];
        if (recorded[i].empty()) continue;
        if (speaker->cast) cast_[line->id].push_back(int(recordings_.size()));
        recordings_.push_back({*speaker, *line, {int(bank.sounds.size()), longestSeconds(recorded[i]), line->cry ? std::string() : line->text, line->angry}});
        bank.sounds.push_back(std::move(recorded[i]));
    }
}

std::optional<SpokenLine> VoiceLibrary::castLine(const std::string& id, uint32_t seed) const {
    const auto found = cast_.find(id);
    if (found == cast_.end()) return std::nullopt;
    return recordings_[size_t(found->second[seed % found->second.size()])].spoken;
}

std::optional<SpokenLine> VoiceLibrary::heroLine(ClassId cls, Sex sex, const std::string& ability) const {
    for (const Recording& r : recordings_)
        if (!r.speaker.townsfolk && !r.speaker.cast && r.speaker.cls == cls && r.speaker.sex == sex && r.line.id == ability) return r.spoken;
    return std::nullopt;
}

std::optional<SpokenLine> VoiceLibrary::townLine(const TownVoice& voice, const std::string& text) const {
    for (const Recording& r : recordings_)
        if (soundsLike(r.speaker, voice) && r.line.text == text) return r.spoken;
    return std::nullopt;
}

}
