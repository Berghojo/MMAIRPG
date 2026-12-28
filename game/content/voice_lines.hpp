#pragma once
#include <optional>
#include <string>
#include <vector>

#include "engine/audio/mixer.hpp"
#include "game/sim/party.hpp"
#include "game/sim/classes.hpp"

namespace game {

struct VoiceSpeaker {
    std::string id;
    bool townsfolk = false, elder = false;
    ClassId cls = ClassId::Count;
    Sex sex = Sex::Female;
};

struct VoiceLine {
    std::string id, text, spoken;
    bool townsfolk = false, angry = false;
    ClassId cls = ClassId::Count;
};

struct VoiceCast {
    std::vector<VoiceSpeaker> speakers;
    std::vector<VoiceLine> lines;
};

inline bool canSay(const VoiceSpeaker& speaker, const VoiceLine& line) {
    return speaker.townsfolk == line.townsfolk && speaker.cls == line.cls;
}

/** The shout for the way an ability was evolved: "flow", "ember" or "oath" (the healer: "blood", "holy" or "tech") behind its key. */
std::string pathLine(const std::string& ability, int direction);
/** The battle cry a class throws in with the last blow of its basic attack, one of STRIKE_LINES. */
std::string strikeLine(ClassId cls, int number);
constexpr int STRIKE_LINES = 3;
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
    std::optional<SpokenLine> townLine(Sex sex, bool elder, const std::string& text) const;
    int recordedLines() const { return int(recordings_.size()); }

private:
    struct Recording {
        VoiceSpeaker speaker;
        VoiceLine line;
        SpokenLine spoken;
    };
    std::vector<Recording> recordings_;
};

}
