#pragma once
#include <algorithm>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "engine/audio/mixer.hpp"
#include "game/sim/party.hpp"
#include "game/sim/classes.hpp"
#include "game/sim/hero_voice.hpp"

namespace game {

enum class Townsfolk : uint8_t { Adult, Child, Porter };

struct TownVoice {
    Townsfolk kind = Townsfolk::Adult;
    Sex sex = Sex::Female;
    bool elder = false;
};

struct VoiceSpeaker {
    std::string id;
    bool townsfolk = false, elder = false;
    Townsfolk kind = Townsfolk::Adult;
    bool cast = false;  // a defender, foe or titan: says only the lines that name them
    ClassId cls = ClassId::Count;
    Sex sex = Sex::Female;
};

struct VoiceLine {
    std::string id, text, spoken;
    bool townsfolk = false, angry = false;
    bool cry = false;  // no words
    std::optional<Sex> sex;
    ClassId cls = ClassId::Count;
    std::vector<std::string> speakers;  // ids of the cast that says it; empty = townsfolk or a class
};

struct VoiceCast {
    std::vector<VoiceSpeaker> speakers;
    std::vector<VoiceLine> lines;
};

inline bool canSay(const VoiceSpeaker& speaker, const VoiceLine& line) {
    if (speaker.cast || !line.speakers.empty()) return std::find(line.speakers.begin(), line.speakers.end(), speaker.id) != line.speakers.end();
    return speaker.townsfolk == line.townsfolk && speaker.cls == line.cls && line.sex.value_or(speaker.sex) == speaker.sex;
}

inline bool soundsLike(const VoiceSpeaker& speaker, const TownVoice& voice) {
    if (!speaker.townsfolk || speaker.kind != voice.kind) return false;
    if (voice.kind == Townsfolk::Porter) return true;
    return speaker.sex == voice.sex && (voice.kind == Townsfolk::Child || speaker.elder == voice.elder);
}

/** The shout for the way an ability was evolved: "flow", "ember", "oath" (the healer: "blood", "holy", "tech") or the element of its class behind its key. */
std::string pathLine(const std::string& ability, int direction);
/** The battle cry a class throws in with the last blow of its basic attack, one of STRIKE_LINES. */
std::string strikeLine(ClassId cls, int number);
constexpr int STRIKE_LINES = 6;
/** The words for an ability: its own shout and VARIANTS further ones, all under ids of their own. */
constexpr int VARIANTS = 2;
std::string variantLine(const std::string& ability, int number);
/** What heroes say outside their abilities. */
enum class HeroMoment { Hurt, Spree, Dodge, Fallen, Titan, Victory };
std::string momentLine(ClassId cls, HeroMoment moment, int number);
int momentLines(HeroMoment moment);
/** What a hero throws at the enemy between blows; women and men have words of their own. */
constexpr int TEASE_LINES = 3;
std::string teaseLine(ClassId cls, Sex sex, int number);
std::string cryLine(ClassId cls, HeroVoice cry);
constexpr const char *SWAP_LINE = "ronin_swap", *SHATTER_LINE = "ronin_shatter", *PARRY_LINE = "ronin_parry";

VoiceCast parseVoiceCast(const std::string& json, std::vector<std::string>& problems);
const VoiceCast& voiceCast();

struct SpokenLine {
    int sound = -1;
    float seconds = 0;
    std::string text;
    bool angry = false;
};

class VoiceLibrary {
public:
    static constexpr int MAX_TAKES = 4;

    void load(const VoiceCast& cast, const std::string& directory, mm::SoundBank& bank);
    std::optional<SpokenLine> heroLine(ClassId cls, Sex sex, const std::string& ability) const;
    std::optional<SpokenLine> townLine(const TownVoice& voice, const std::string& text) const;
    /** A line of the cast (defenders, foes, titans); one of several voices by `seed`, so that a body keeps its voice. */
    std::optional<SpokenLine> castLine(const std::string& id, uint32_t seed) const;
    int recordedLines() const { return int(recordings_.size()); }

private:
    struct Recording {
        VoiceSpeaker speaker;
        VoiceLine line;
        SpokenLine spoken;
    };
    std::vector<Recording> recordings_;
    std::unordered_map<std::string, std::vector<int>> cast_;
};

}
