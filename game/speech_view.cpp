#include <algorithm>
#include <cstdio>

#include "game/content/asset_paths.hpp"
#include "game/content/voice_lines.hpp"
#include "game/crowd.hpp"
#include "game/game.hpp"

using namespace mm;

namespace game {

namespace {
constexpr float MOUTH_HEIGHT = 1.6f;
constexpr float SHOUT_CHANCE = 0.85f, COMPANION_SHOUT_CHANCE = 0.25f, COMPANION_ULTIMATE_CHANCE = 0.6f;
constexpr float STRIKE_CHANCE = 0.45f, COMPANION_STRIKE_CHANCE = 0.08f;
constexpr float PATH_LINE_SHARE = 0.5f, SWAP_SHOUT_CHANCE = 0.8f, SHATTER_SHOUT_CHANCE = 0.25f, PARRY_SHOUT_CHANCE = 0.4f;
constexpr float SHOUT_GAIN = 0.95f, COMPANION_GAIN = 0.65f, SHOUT_METRES = 40.0f, SHOUT_PRIORITY = 5.0f, SHOUT_DUCK = 0.35f;
constexpr float SCOLDING_GAIN = 0.95f, CHATTER_GAIN = 0.6f, CHATTER_METRES = 32.0f, CHATTER_PRIORITY = 1.5f;
constexpr float TITAN_WORDS_LINGER = 1.4f;

float shoutChance(bool own, bool ultimate) {
    if (own) return ultimate ? 1.0f : SHOUT_CHANCE;
    return ultimate ? COMPANION_ULTIMATE_CHANCE : COMPANION_SHOUT_CHANCE;
}
}

void Game::loadVoices() {
    voices_.load(voiceCast(), resolveAssetDir("voice"), *sounds_);
    std::printf("Stimmen: %d gesprochene Zeilen\n", voices_.recordedLines());
}

void Game::applyMix() {
    mixer_.setBusVolume(Bus::Sfx, mix_.gain(MixGroup::Effects));
    mixer_.setBusVolume(Bus::Ui, mix_.gain(MixGroup::Effects));
    mixer_.setBusVolume(Bus::Ambience, mix_.gain(MixGroup::Ambience));
    mixer_.setBusVolume(Bus::Music, MUSIC_LEVEL * mix_.gain(MixGroup::Music));
    mixer_.setBusVolume(Bus::Voice, mix_.gain(MixGroup::Voices));
}

void Game::letMixBeHeard(MixGroup group) {
    if (group == MixGroup::Voices) return letHeroSpeakUp();
    if (group == MixGroup::Effects || group == MixGroup::Master) playInterface(Sfx::UiTarget, 1.0f);
}

/** While the button is held the slider follows the pointer; what was changed is heard once it is let go. */
void Game::dragVolume(int entry, float share, bool held) {
    if (held && entry >= 0 && entry < MIX_GROUPS) dragged_ = MixGroup(entry);
    if (dragged_ == MixGroup::Count) return;
    if (!held) {
        letMixBeHeard(dragged_);
        dragged_ = MixGroup::Count;
        return;
    }
    mix_.slide(dragged_, share);
    applyMix();
}

float Game::heroPitch(const Actor& hero) const { return voicePitch(speciesOf(hero)) * (hero.id == shownSim().player().id ? tonePitch(voiceTone_) : 1.0f); }

/** The menu lets the hero say something in the voice just chosen. */
void Game::letHeroSpeakUp() {
    const Actor& hero = sim_->player();
    const std::optional<SpokenLine> line = voices_.heroLine(hero.cls, lookSex(hero.look), teaseLine(hero.cls, lookSex(hero.look), 0));
    if (!line) return;
    mixer_.stop(toneSample_);
    PlayParams p;
    p.gain = SHOUT_GAIN;
    p.pitch = heroPitch(hero);
    p.bus = Bus::Voice;
    p.spatial = false;
    p.reverb = 0;
    p.priority = SHOUT_PRIORITY;
    toneSample_ = mixer_.play(line->sound, {}, p);
}

bool Game::shoutFor(const Actor& hero, int skill) {
    if (arena_ || hero.faction != Faction::Player || hero.slot < 0 || skill < 0 || skill >= SKILL_SLOTS) return false;
    const SkillDef& sk = skillOf(hero, skill);
    const std::string onPath = pathLine(sk.key, strongestDirection(sk));
    const bool special = float(fx_.range(0, 1)) < PATH_LINE_SHARE && voices_.heroLine(hero.cls, lookSex(hero.look), onPath);
    const bool ultimate = skill == SKILL_SLOTS - 1;
    const std::string plain = variantLine(sk.key, std::min(int(fx_.range(0, float(1 + VARIANTS))), VARIANTS));
    const std::string& words = special ? onPath : voices_.heroLine(hero.cls, lookSex(hero.look), plain) ? plain : sk.key;
    return shout(hero, words, shoutChance(hero.id == sim_->player().id, ultimate), ultimate ? Urgency::Ultimate : Urgency::Shout);
}

/** The last blow of a basic combo, or a rifle letting off steam after its last shot, earns a battle cry. */
bool Game::shoutAtStrike(const Actor& hero, const CombatEvent& e) {
    if (arena_ || hero.faction != Faction::Player || hero.slot < 0 || hero.cls >= ClassId::Count) return false;
    const BasicAttack& attack = basicAttack(e.style, e.form);
    const int last = attack.projectile ? 1 : attack.steps - 1;
    if (int(e.step) != last) return false;
    const int number = std::min(STRIKE_LINES - 1, int(fx_.range(0, float(STRIKE_LINES))));
    return shout(hero, strikeLine(hero.cls, number), hero.id == sim_->player().id ? STRIKE_CHANCE : COMPANION_STRIKE_CHANCE, Urgency::Strike);
}

void Game::shoutAfterParry(const Actor& hero) {
    if (!arena_ && hero.faction == Faction::Player && hero.slot >= 0) shout(hero, PARRY_LINE, PARRY_SHOUT_CHANCE, Urgency::Shout);
}

/** Trading places, breaking someone's ice and a parry are worth a word too. */
void Game::shoutAtFlourish(const CombatEvent& e) {
    const Actor* hero = shownSim().find(e.attacker);
    if (arena_ || !hero || hero->faction != Faction::Player || hero->slot < 0) return;
    const BodyFlourish kind = BodyFlourish(e.step);
    if (kind == BodyFlourish::Swapped && e.attacker == e.target) shout(*hero, SWAP_LINE, SWAP_SHOUT_CHANCE, Urgency::Shout);
    if (kind == BodyFlourish::Shattered) shout(*hero, SHATTER_LINE, SHATTER_SHOUT_CHANCE, Urgency::Shout);
}

bool Game::shout(const Actor& hero, const std::string& name, float chance, Urgency urgency) {
    const std::optional<SpokenLine> line = voices_.heroLine(hero.cls, lookSex(hero.look), name);
    const bool own = hero.id == sim_->player().id;
    if (!line || float(fx_.range(0, 1)) >= chance || !speechFloor_.claim(urgency, line->seconds)) return false;
    PlayParams p;
    p.gain = own ? SHOUT_GAIN : COMPANION_GAIN;
    p.pitch = heroPitch(hero);
    p.bus = Bus::Voice;
    p.maxDist = SHOUT_METRES;
    p.priority = SHOUT_PRIORITY;
    p.duck = own ? SHOUT_DUCK : 0.0f;
    voiceGate_.hush(hero.id);
    voiceGate_.speak(hero.id, line->seconds);
    speech_[size_t(SpeechChannel::Hero)] = {mixer_.play(line->sound, hero.anim.pos + Vec3{0, MOUTH_HEIGHT, 0}, p), hero.id, line->text, 0, line->seconds};
    return true;
}

void Game::breakOffSpeech(int hero) {
    Speech& speech = speech_[size_t(SpeechChannel::Hero)];
    if (speech.speaker != hero || speech.words.empty()) return;
    mixer_.stop(speech.voice);
    speechFloor_.heroFallsSilent();
    speech = {};
}

void Game::updateSpeech(float dt) {
    speechFloor_.update(dt);
    for (size_t channel = 0; channel < speech_.size(); ++channel) {
        Speech& speech = speech_[channel];
        if (speech.words.empty()) continue;
        speech.age += dt;
        const bool titan = SpeechChannel(channel) == SpeechChannel::Titan;
        const Actor* speaker = sim_->find(speech.speaker);
        if (!titan && speaker && speech.age < speech.seconds) mixer_.setPosition(speech.voice, speaker->anim.pos + Vec3{0, MOUTH_HEIGHT * speaker->anim.scale, 0});
        if ((!speaker && !titan) || speech.age > speech.seconds + (titan ? TITAN_WORDS_LINGER : 0.0f)) speech = {};
    }
}

void Game::speakInTown() {
    const Vec3 ear = sim_->player().anim.pos;
    for (const NpcBark& bark : npcs_->barks()) {
        if (length(bark.pos - ear) > CHATTER_METRES) continue;
        const std::optional<CrowdVoice> voice = crowd_->voiceOf(*npcs_, bark.npc);
        if (!voice) continue;
        const std::optional<SpokenLine> line = voices_.townLine(voice->voice, bark.text);
        const bool pressing = line && (line->angry || bark.trigger == NpcTrigger::Talk);
        if (!line || !speechFloor_.claim(pressing ? Urgency::Scolding : Urgency::Chatter, line->seconds)) continue;
        PlayParams p;
        p.gain = line->angry ? SCOLDING_GAIN : CHATTER_GAIN;
        p.pitch = voicePitch(voice->species);
        p.bus = Bus::Voice;
        p.maxDist = CHATTER_METRES;
        p.priority = CHATTER_PRIORITY;
        mixer_.play(line->sound, bark.pos, p);
        crowd_->speaks(bark.npc, line->seconds);
    }
}

}
