#pragma once
#include <cstdint>

#include "game/content/maps.hpp"

namespace game {

enum class MusicMood : uint8_t { City, Industry, Harbour, Depths, Science, Toxic, Wild, Night, Undercity, Combat, Boss, Titan, Count };

inline const char* musicFile(MusicMood mood) {
    constexpr const char* FILES[] = {"music_city", "music_industry", "music_harbour", "music_depths", "music_science", "music_toxic",
                                       "music_wild", "music_night", "music_undercity", "music_combat", "music_boss", "music_titan"};
    static_assert(sizeof(FILES) / sizeof(FILES[0]) == size_t(MusicMood::Count));
    return FILES[size_t(mood)];
}

inline bool explores(MusicMood mood) { return mood < MusicMood::Combat; }

struct MusicSituation {
    MapId map = MapId::Innenstadt;
    bool undercity = false, night = false;
    bool fighting = false, boss = false, titan = false;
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
        if (now.titan) return MusicMood::Titan;
        if (now.boss) return MusicMood::Boss;
        if (now.fighting) return MusicMood::Combat;
        if (now.undercity) return MusicMood::Undercity;
        return moodOfDistrict(now.map, now.night);
    }
    static MusicMood moodOfDistrict(MapId map, bool night) {
        if (map == MapId::Atoxic) return MusicMood::Toxic;
        if (map == MapId::DieTiefe) return MusicMood::Depths;
        if (night) return MusicMood::Night;
        switch (map) {
            case MapId::Industriebezirk: return MusicMood::Industry;
            case MapId::Hafenviertel: return MusicMood::Harbour;
            case MapId::Wissenschaftsbezirk: return MusicMood::Science;
            case MapId::Aussenbezirk: return MusicMood::Wild;
            default: return MusicMood::City;
        }
    }
    float patience(MusicMood wanted) const {
        if (wanted == MusicMood::Boss || wanted == MusicMood::Titan) return 0;
        if (!explores(mood_)) return CALM_AFTER_FIGHT;
        return wanted == MusicMood::Combat ? FIGHT_BEFORE_MUSIC : STAY_BEFORE_MUSIC;
    }

    MusicMood mood_ = MusicMood::Wild, candidate_ = MusicMood::Wild;
    float waited_ = 0;
    bool started_ = false;
};

}  // namespace game
