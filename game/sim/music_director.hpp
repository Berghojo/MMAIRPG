#pragma once
#include <cstdint>

#include "game/content/maps.hpp"

namespace game {

enum class MusicMood : uint8_t {
    DayInnenstadt, DayIndustriebezirk, DayHafenviertel, DayDieTiefe, DayWissenschaftsbezirk, DayAussenbezirk, DayAtoxic,
    NightInnenstadt, NightIndustriebezirk, NightHafenviertel, NightDieTiefe, NightWissenschaftsbezirk, NightAussenbezirk, NightAtoxic,
    Undercity, Combat, Boss, Titan,
    ThemeInnenstadt, ThemeIndustriebezirk, ThemeHafenviertel, ThemeDieTiefe, ThemeWissenschaftsbezirk, ThemeAussenbezirk, ThemeAtoxic,
    FinaleInnenstadt, FinaleIndustriebezirk, FinaleHafenviertel, FinaleDieTiefe, FinaleWissenschaftsbezirk, FinaleAussenbezirk, FinaleAtoxic, Count };

inline const char* musicFile(MusicMood mood) {
    constexpr const char* FILES[] = {
        "bezirk_innenstadt", "bezirk_industriebezirk", "bezirk_hafenviertel", "bezirk_dietiefe", "bezirk_wissenschaftsbezirk", "bezirk_aussenbezirk", "bezirk_atoxic",
        "bezirk_innenstadt_nacht", "bezirk_industriebezirk_nacht", "bezirk_hafenviertel_nacht", "bezirk_dietiefe_nacht", "bezirk_wissenschaftsbezirk_nacht", "bezirk_aussenbezirk_nacht", "bezirk_atoxic_nacht",
        "bezirk_unterstadt", "music_combat", "music_boss", "music_titan",
        "titan_innenstadt", "titan_industriebezirk", "titan_hafenviertel", "titan_dietiefe", "titan_wissenschaftsbezirk", "titan_aussenbezirk", "titan_atoxic",
        "titan_innenstadt_finale", "titan_industriebezirk_finale", "titan_hafenviertel_finale", "titan_dietiefe_finale", "titan_wissenschaftsbezirk_finale", "titan_aussenbezirk_finale", "titan_atoxic_finale"};
    static_assert(sizeof(FILES) / sizeof(FILES[0]) == size_t(MusicMood::Count));
    return FILES[size_t(mood)];
}

inline bool explores(MusicMood mood) { return mood < MusicMood::Combat; }
inline bool belongsToTitan(MusicMood mood) { return mood >= MusicMood::Titan; }

inline MusicMood titanTheme(MapId map, bool finale) {
    return MusicMood(int(finale ? MusicMood::FinaleInnenstadt : MusicMood::ThemeInnenstadt) + int(map));
}

inline MusicMood districtMusic(MapId map, bool night) {
    return MusicMood(int(night ? MusicMood::NightInnenstadt : MusicMood::DayInnenstadt) + int(map));
}

/** What plays instead while a piece of its own is missing. */
inline MusicMood standInFor(MusicMood mood) {
    if (mood >= MusicMood::FinaleInnenstadt) return MusicMood(int(mood) - MAP_COUNT);
    if (mood >= MusicMood::NightInnenstadt && mood < MusicMood::Undercity) return MusicMood(int(mood) - MAP_COUNT);
    return belongsToTitan(mood) ? MusicMood::Titan : mood;
}

struct MusicSituation {
    MapId map = MapId::Innenstadt;
    bool undercity = false, night = false;
    bool fighting = false, boss = false, titan = false, titanFinale = false;
};

/** Which music fits the moment: a fight has to last a moment before it is scored, and its music outlives short pauses. */
class MusicDirector {
public:
    static constexpr float FIGHT_BEFORE_MUSIC = 1.5f, CALM_AFTER_FIGHT = 7.0f, STAY_BEFORE_MUSIC = 4.0f;
    static constexpr float FADE_TO_FIGHT = 1.2f, FADE_TO_CALM = 5.0f;

    MusicMood mood() const { return mood_; }
    float fadeSeconds() const { return explores(mood_) ? FADE_TO_CALM : FADE_TO_FIGHT; }

    void update(const MusicSituation& now, float dt) {
        const MusicMood wanted = moodOf(now);
        if (!started_) {
            started_ = true;
            mood_ = wanted;
            return;
        }
        waited_ = wanted == candidate_ && wanted != mood_ ? waited_ + dt : 0;
        candidate_ = wanted;
        if (wanted != mood_ && waited_ >= patience(wanted)) {
            mood_ = wanted;
            waited_ = 0;
        }
    }

private:
    static MusicMood moodOf(const MusicSituation& now) {
        if (now.titan) return titanTheme(now.map, now.titanFinale);
        if (now.boss) return MusicMood::Boss;
        if (now.fighting) return MusicMood::Combat;
        if (now.undercity) return MusicMood::Undercity;
        return districtMusic(now.map, now.night);
    }
    float patience(MusicMood wanted) const {
        if (wanted == MusicMood::Boss || belongsToTitan(wanted)) return 0;
        if (!explores(mood_)) return CALM_AFTER_FIGHT;
        return wanted == MusicMood::Combat ? FIGHT_BEFORE_MUSIC : STAY_BEFORE_MUSIC;
    }

    MusicMood mood_ = MusicMood::DayInnenstadt, candidate_ = MusicMood::DayInnenstadt;
    float waited_ = 0;
    bool started_ = false;
};

}  // namespace game
