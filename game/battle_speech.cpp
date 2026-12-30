#include <algorithm>
#include <cmath>

#include "game/content/district_defs.hpp"
#include "game/content/enemy_defs.hpp"
#include "game/game.hpp"
#include "game/sim/sound_cues.hpp"

using namespace mm;

namespace game {

namespace {
constexpr float MOUTH_HEIGHT = 1.6f, CAST_METRES = 42.0f, HEARD_FROM = 30.0f, CAST_GAIN = 0.85f, TOWERING_GAIN = 1.1f, CAST_PRIORITY = 4.0f;
constexpr float FOE_ABILITY_CHANCE = 0.45f, GREAT_FOE_ABILITY_CHANCE = 0.85f, FOE_ENGAGE_CHANCE = 0.5f, FOE_FEAR_CHANCE = 0.3f;
constexpr float ENGAGE_REST = 14.0f, COMRADE_METRES = 14.0f;
constexpr float ALLY_ABILITY_CHANCE = 0.65f, HURT_CHANCE = 0.6f, DODGE_CHANCE = 0.35f, FALLEN_CHANCE = 0.8f, LOW_HEALTH = 0.35f, HURT_REST = 20.0f;
constexpr float SPREE_SECONDS = 6.0f, SPREE_REST = 18.0f, ANSWER_AFTER_WAKING = 6.5f, CHEER_AFTER_FALL = 5.0f;
constexpr int SPREE_KILLS = 3;
constexpr float TEASE_CHANCE = 0.3f, DEATH_CRY_CHANCE = 0.3f;
constexpr float BOSS_HEARD_FROM = 45.0f, BOSS_NEAR = 9.0f, BOSS_FAR = 70.0f, BOSS_GAIN = 1.15f;
constexpr float TITAN_MOUTH = 14.0f, TITAN_HEARD_FROM = 260.0f, TITAN_NEAR = 45.0f, TITAN_FAR = 320.0f, TITAN_GAIN = 1.25f, TITAN_DUCK = 0.55f, TITAN_PRIORITY = 12.0f;
constexpr float TITAN_WORDS_LINGER = 1.4f, WORDS_FADE_IN = 5.0f, WORDS_FADE_OUT = 1.6f;

const std::string& factionId(const EnemyDef& def) { return enemyCatalog().factions[size_t(def.faction)].id; }
}

bool Game::castSpeaks(SpeechChannel channel, const Actor& speaker, const std::string& id, float chance) {
    if (arena_ || !speaker.alive() || length(speaker.anim.pos - sim_->player().anim.pos) > HEARD_FROM || float(fx_.range(0, 1)) >= chance) return false;
    const std::optional<SpokenLine> line = voices_.castLine(id, uint32_t(speaker.id));
    if (!line || !speechFloor_.claim(channel == SpeechChannel::Foe ? Urgency::Foe : Urgency::Ally, line->seconds)) return false;
    const EnemyDef* def = sim_->enemyDef(speaker);
    PlayParams p;
    p.gain = def && def->towering() ? TOWERING_GAIN : CAST_GAIN;
    p.bus = Bus::Voice;
    p.maxDist = CAST_METRES;
    p.priority = CAST_PRIORITY;
    voiceGate_.hush(speaker.id);
    voiceGate_.speak(speaker.id, line->seconds);
    speech_[size_t(channel)] = {mixer_.play(line->sound, speaker.anim.pos + Vec3{0, MOUTH_HEIGHT * speaker.anim.scale, 0}, p), speaker.id, line->text, 0, line->seconds};
    return true;
}

bool Game::foeCallsAbility(const Actor& foe, const EnemyDef& def, int ability) {
    const bool great = def.rank == EnemyRank::Boss || def.towering();
    const std::string plain = def.id + "." + def.abilities[size_t(ability)].id, other = plain + "_2";
    const bool changed = fx_.range(0, 1) < 0.5 && voices_.castLine(other, 0);
    return castSpeaks(SpeechChannel::Foe, foe, changed ? other : plain, great ? GREAT_FOE_ABILITY_CHANCE : FOE_ABILITY_CHANCE);
}

bool Game::foeTaunts(const Actor& foe) {
    constexpr float WAYS_TO_ENGAGE = 4;
    const EnemyDef* def = sim_->enemyDef(foe);
    if (!def || battleSpeech_.engageRest > 0) return false;
    const int way = 1 + std::min(int(fx_.range(0, WAYS_TO_ENGAGE)), int(WAYS_TO_ENGAGE) - 1);
    if (!castSpeaks(SpeechChannel::Foe, foe, factionId(*def) + ".engage_" + std::to_string(way), FOE_ENGAGE_CHANCE)) return false;
    battleSpeech_.engageRest = ENGAGE_REST;
    return true;
}

/** A foe who stood by when somebody of their own fell. */
const Actor* Game::comradeOf(const Actor& fallen) const {
    const EnemyDef* def = sim_->enemyDef(fallen);
    if (!def) return nullptr;
    const Actor* nearest = nullptr;
    float best = COMRADE_METRES;
    for (const Actor& a : sim_->actors()) {
        const EnemyDef* other = a.alive() && a.id != fallen.id ? sim_->enemyDef(a) : nullptr;
        const float away = length(a.anim.pos - fallen.anim.pos);
        if (other && other->faction == def->faction && away < best) best = away, nearest = &a;
    }
    return nearest;
}

void Game::speakOfDeath(const Actor& fallen, const Actor* killer) {
    const std::string way = std::to_string(1 + int(fx_.range(0, 2)) % 2);
    const Actor& own = sim_->player();
    const EnemyDef* felled = sim_->enemyDef(fallen);
    if (felled && felled->rank == EnemyRank::Boss) bossSpeaks(fallen, {fx_.range(0, 1) < DEATH_CRY_CHANCE ? "death" : "dying", true});
    if (fallen.faction == Faction::Player && fallen.slot >= 0) {
        const EnemyDef* def = killer ? sim_->enemyDef(*killer) : nullptr;
        if (def) castSpeaks(SpeechChannel::Foe, *killer, factionId(*def) + ".triumph_" + way, 1.0f);
        if (fallen.id != own.id && own.alive()) heroRemarks(own, HeroMoment::Fallen, FALLEN_CHANCE);
        return;
    }
    if (const Actor* comrade = comradeOf(fallen)) castSpeaks(SpeechChannel::Foe, *comrade, factionId(*sim_->enemyDef(*comrade)) + ".fear_" + way, FOE_FEAR_CHANCE);
    if (!killer || killer->id != own.id) return;
    battleSpeech_.kills = battleSpeech_.sinceKill < SPREE_SECONDS ? battleSpeech_.kills + 1 : 1;
    battleSpeech_.sinceKill = 0;
    if (battleSpeech_.kills < SPREE_KILLS || battleSpeech_.spreeRest > 0 || !heroRemarks(own, HeroMoment::Spree, 1.0f)) {
        heroTeases(own);
        return;
    }
    battleSpeech_.spreeRest = SPREE_REST;
    battleSpeech_.kills = 0;
}

bool Game::heroRemarks(const Actor& hero, HeroMoment moment, float chance) {
    if (arena_ || hero.faction != Faction::Player || hero.slot < 0 || hero.cls >= ClassId::Count) return false;
    const int ways = momentLines(moment);
    return shout(hero, momentLine(hero.cls, moment, std::min(int(fx_.range(0, float(ways))), ways - 1)), chance, Urgency::Shout);
}

bool Game::heroTeases(const Actor& hero) {
    if (arena_ || !hero.alive() || hero.cls >= ClassId::Count) return false;
    const int number = std::min(int(fx_.range(0, float(TEASE_LINES))), TEASE_LINES - 1);
    return shout(hero, teaseLine(hero.cls, lookSex(hero.look), number), TEASE_CHANCE, Urgency::Strike);
}

const Actor* Game::bossNearby() const {
    const Vec3 hero = sim_->player().anim.pos;
    const Actor* nearest = nullptr;
    float best = BOSS_HEARD_FROM;
    for (const Actor& a : sim_->actors()) {
        const EnemyDef* def = a.alive() ? sim_->enemyDef(a) : nullptr;
        const float away = length(a.anim.pos - hero);
        if (def && def->rank == EnemyRank::Boss && away < best) best = away, nearest = &a;
    }
    return nearest;
}

void Game::bossSpeaks(const Actor& boss, const TitanWords& words) {
    const EnemyDef* def = sim_->enemyDef(boss);
    const std::optional<SpokenLine> line = def ? voices_.castLine(def->id + "." + words.moment, 0) : std::nullopt;
    if (!line || length(boss.anim.pos - sim_->player().anim.pos) > BOSS_HEARD_FROM) return;
    if (!speechFloor_.claim(words.decree ? Urgency::TitanDecree : Urgency::Titan, line->seconds)) return;
    Speech& speech = speech_[size_t(SpeechChannel::Foe)];
    mixer_.stop(speech.voice);
    PlayParams p;
    p.gain = BOSS_GAIN;
    p.bus = Bus::Voice;
    p.minDist = BOSS_NEAR;
    p.maxDist = BOSS_FAR;
    p.priority = TITAN_PRIORITY;
    p.duck = TITAN_DUCK;
    voiceGate_.hush(boss.id);
    voiceGate_.speak(boss.id, line->seconds);
    speech = {mixer_.play(line->sound, boss.anim.pos + Vec3{0, MOUTH_HEIGHT * boss.anim.scale, 0}, p), boss.id, line->text, 0, line->seconds};
}

void Game::updateBossSpeech(float dt) {
    if (arena_) return;
    const Actor* boss = bossNearby();
    BossMoment now;
    if (boss) {
        now.body = boss->id;
        now.presenting = boss->enemy.presenting > 0;
        now.fighting = boss->enemy.mode == EnemyMode::Fight;
        now.phase = boss->enemy.phase;
        now.fallenHeroes = fallenHeroes();
    }
    const std::optional<TitanWords> words = bossSpeech_.hear(now, dt);
    if (words) bossSpeaks(*boss, *words);
}

void Game::heroHurt(const Actor& hero) {
    if (hero.id != sim_->player().id || !hero.alive() || hero.hp > LOW_HEALTH * hero.maxHp || battleSpeech_.hurtRest > 0) return;
    if (heroRemarks(hero, HeroMoment::Hurt, HURT_CHANCE)) battleSpeech_.hurtRest = HURT_REST;
}

void Game::heroDodged(const Actor& hero) {
    if (hero.id == sim_->player().id) heroRemarks(hero, HeroMoment::Dodge, DODGE_CHANCE);
}

void Game::defendersSpeak() {
    for (const AllyCue& cue : sim_->allyCues()) {
        const Actor* ally = cue.kind == AllyCue::Bark || cue.kind == AllyCue::Cast ? sim_->find(cue.ally) : nullptr;
        const AllyUnit* unit = ally ? sim_->allyUnit(*ally) : nullptr;
        if (!unit || cue.index < 0) continue;
        const bool bark = cue.kind == AllyCue::Bark;
        if (bark) castSpeaks(SpeechChannel::Ally, *ally, unit->id + ".bark_" + std::to_string(cue.index + 1), 1.0f);
        if (!bark && size_t(cue.index) < unit->abilities.size()) castSpeaks(SpeechChannel::Ally, *ally, unit->id + "." + unit->abilities[size_t(cue.index)].id, ALLY_ABILITY_CHANCE);
    }
}

int Game::fallenHeroes() const {
    return int(std::count_if(sim_->actors().begin(), sim_->actors().end(), [](const Actor& a) { return a.faction == Faction::Player && a.slot >= 0 && !a.alive(); }));
}

TitanMoment Game::titanMoment(const DistrictDef& def) const {
    const ColossalFight& fight = sim_->colossus();
    const DistrictStatus& status = districts_->status(def.map);
    TitanMoment now;
    now.body = fight.body;
    now.gathering = status.phase == DistrictPhase::Escalation;
    if (!fight.body) return now;
    const Actor* body = sim_->find(fight.body);
    const bool leaving = fight.farewell > 0;
    now.dying = leaving && (!body || !body->alive());
    now.victorious = leaving && !now.dying;
    now.staggered = fight.stagger > 0;
    now.ritual = fight.channel > 0;
    now.finale = fight.finale;
    now.marching = sim_->colossusMarches();
    now.kneeling = sim_->colossusOpen() && !leaving;
    now.departing = now.marching;
    now.trial = sim_->titanTrial() != nullptr;
    if (fight.trialWon) now.trialResult = *fight.trialWon ? TitanTrial::HeroesPrevailed : TitanTrial::HeroesFailed;
    now.stage = status.encounter.stage;
    now.brokenParts = int(std::count_if(status.encounter.parts.begin(), status.encounter.parts.end(), [](const PartStatus& part) { return part.health <= 0; }));
    now.fallenHeroes = fallenHeroes();
    now.attackShown = fight.moveTime;
    if (fight.lastAttack >= 0 && size_t(fight.lastAttack) < def.colossus.attacks.size()) {
        const ColossalAttackDef& attack = def.colossus.attacks[size_t(fight.lastAttack)];
        if (attack.name == fight.moveName) now.attack = attack.id;
    }
    return now;
}

void Game::titanSpeaks(const DistrictDef& def, const TitanWords& words) {
    const ColossalFight& fight = sim_->colossus();
    const bool present = fight.body != 0;
    const Vec3 hero = sim_->player().anim.pos;
    const Vec3 at = present ? Vec3{fight.at.x, fight.footing + TITAN_MOUTH, fight.at.y} : hero;
    if (length(Vec2{at.x - hero.x, at.z - hero.z}) > TITAN_HEARD_FROM) return;
    const std::optional<SpokenLine> line = voices_.castLine(def.colossus.id + "." + words.moment, 0);
    if (!line || !speechFloor_.claim(words.decree ? Urgency::TitanDecree : Urgency::Titan, line->seconds)) return;
    Speech& speech = speech_[size_t(SpeechChannel::Titan)];
    mixer_.stop(speech.voice);
    PlayParams p;
    p.gain = TITAN_GAIN;
    p.bus = Bus::Voice;
    p.minDist = TITAN_NEAR;
    p.maxDist = TITAN_FAR;
    p.spatial = present;
    p.priority = TITAN_PRIORITY;
    p.duck = TITAN_DUCK;
    speech = {mixer_.play(line->sound, at, p), fight.body, line->text, 0, line->seconds};
}

void Game::updateBattleSpeech(float dt) {
    for (float* left : {&battleSpeech_.engageRest, &battleSpeech_.hurtRest, &battleSpeech_.spreeRest}) *left = std::max(0.0f, *left - dt);
    battleSpeech_.sinceKill += dt;
    if (battleSpeech_.answerIn > 0 && (battleSpeech_.answerIn -= dt) <= 0) heroRemarks(sim_->player(), battleSpeech_.answer, 1.0f);
    defendersSpeak();
    updateBossSpeech(dt);
    const DistrictDef* def = sim_->run().active || arena_ ? nullptr : sim_->district();
    if (!def || !districts_) return;
    const TitanMoment moment = titanMoment(*def);
    soundTitanEvents(moment);
    const std::optional<TitanWords> words = titanSpeech_.hear(moment, dt);
    if (!words) return;
    titanSpeaks(*def, *words);
    if (words->moment == "wake") battleSpeech_.answer = HeroMoment::Titan, battleSpeech_.answerIn = ANSWER_AFTER_WAKING;
    if (words->moment == "dying") battleSpeech_.answer = HeroMoment::Victory, battleSpeech_.answerIn = CHEER_AFTER_FALL;
}

void Game::soundTitanEvents(const TitanMoment& now) {
    constexpr float KNEE_HEIGHT = 4.0f, STINGER_GAIN = 0.8f;
    const ColossalFight& fight = sim_->colossus();
    for (const Sfx sound : titanEventSounds(battleSpeech_.titan, now))
        if (sound == Sfx::TrialSuccess || sound == Sfx::TrialFailure) playInterface(sound, STINGER_GAIN);
        else playTitan(sound, {fight.at.x, fight.footing + KNEE_HEIGHT, fight.at.y}, 1.0f, 1.0f);
    battleSpeech_.titan = now;
}

/** The titan's words stand large across the lower middle of the screen, under its name. */
void Game::drawTitanSpeech(const hud::Kit& K, int w, int h) const {
    constexpr float LINE_AT = 0.735f, WIDEST = 0.62f;
    const Speech& speech = speech_[size_t(SpeechChannel::Titan)];
    const DistrictDef* def = sim_->district();
    if (speech.words.empty() || !def) return;
    const float left = speech.seconds + TITAN_WORDS_LINGER - speech.age;
    const float fade = std::clamp(std::min(speech.age * WORDS_FADE_IN, left * WORDS_FADE_OUT), 0.0f, 1.0f);
    const float cx = float(w) / 2, y = float(h) * LINE_AT, u = K.u;
    const std::string words = "\"" + speech.words + "\"";
    K.text(def->colossus.name, cx, y - 27 * u, K.label(13, hud::withAlpha(hud::HOSTILE, fade)).at(Align::Center, VAlign::Middle));
    K.text(words, cx, y, K.font.fit(words, K.title(27, hud::withAlpha(hud::TEXT, fade)), float(w) * WIDEST, 14 * u).at(Align::Center, VAlign::Middle));
}

}
