#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include "game/content/civil_defs.hpp"
#include "game/game.hpp"
#include "game/ui/control_input.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float PREVIEW_FOV = 0.9f, PREVIEW_NEAR = 0.05f, CLOSEST_PREVIEW = 0.45f, PREVIEW_WALL_GAP = 0.2f, HEAD_JOINT_GUESS = 1.55f;
constexpr float TURN_SPEED = 2.2f, ZOOM_SPEED = 1.2f, DRAG_TURN = 0.008f, DRAG_TILT = 0.004f, WHEEL_ZOOM = 0.14f;
}

Appearance Game::classDefault(int look) const { return appearanceOf(Archetype(look)); }

Appearance Game::styledBase(int look) const {
    return beardlessWomen(heroBase(classDefault(look), heroStyle_ ? &*heroStyle_ : nullptr, civilCatalog()));
}

Appearance Game::shownHero(int look) const {
    Appearance shown = heroLoadouts_.appearance(look);
    if (lookMenu_.isOpen() && !headwearShown_) {
        shown.equipment[EQ_HEAD] = ITEM_NONE;
        shown.pieceColours[EQ_HEAD].fill(0);
    }
    return shown;
}

bool Game::needsOwnModel(int look) const { return !(meshShape(shownHero(look)) == meshShape(classDefault(look))); }

float Game::heightOf(const Actor& a) const { return wearsHeroModel(a) ? heroHeight_ : heights_[size_t(archetypeOf(a))]; }

Species Game::speciesOf(const Actor& a) const { return wearsHeroModel(a) ? heroSpecies_ : species_[size_t(archetypeOf(a))]; }

void Game::restyleHeroes() {
    for (int look = 0; look < CLASS_LOOKS; ++look) heroLoadouts_.rebase(look, styledBase(look));
    refreshHeroModel(playerLook());
}

void Game::settleHeroModel() {
    if (!heroBuilder_) return;
    if (const std::unique_ptr<HeroBuild> build = heroBuilder_->finish()) installHeroBuild(*build);
}

LookSubject Game::lookSubject() const {
    const Appearance classBase = classDefault(playerLook());
    LookSubject subject;
    subject.look = heroBase(classBase, heroStyle_ ? &*heroStyle_ : nullptr, civilCatalog());
    subject.standard = speciesBase(classBase, subject.look.species);
    subject.sex = opts_.playerSex;
    subject.headwearShown = headwearShown_;
    return subject;
}

void Game::chooseHeroLook(const LookChoice& choice) {
    const CivilCatalog& catalog = civilCatalog();
    LookSubject subject = lookSubject();
    switch (choice.field) {
        case LookField::Sex: {
            const Sex sex = choice.option == 0 ? Sex::Female : Sex::Male;
            if (sex != opts_.playerSex) swapPlayerClass(opts_.playerClass, sex);
            return;
        }
        case LookField::Headwear:
            headwearShown_ = choice.option == 1;
            refreshHeroModel(playerLook());
            return;
        case LookField::Species: {
            const Species species = lookSpecies(choice.option);
            if (species == subject.look.species) return;
            styleMemory_[size_t(subject.look.species)] = heroStyle_;
            heroStyle_ = styleMemory_[size_t(species)];
            if (!heroStyle_) heroStyle_ = CharacterAppearancePersistence::capture(speciesBase(classDefault(playerLook()), species), catalog);
            break;
        }
        case LookField::Reset:
            heroStyle_.reset();
            styleMemory_.fill(std::nullopt);
            break;
        default:
            if (choice.option == lookSelection(choice.field, subject, catalog)) return;
            chooseLook(choice.field, choice.option, subject, catalog);
            heroStyle_ = CharacterAppearancePersistence::capture(subject.look, catalog, heroStyle_.value_or(SavedAppearance{}));
            break;
    }
    restyleHeroes();
}

void Game::setHeroPage(bool appearance) {
    if (appearance == lookMenu_.isOpen()) return;
    if (appearance) {
        lookMenu_.open();
        preview_ = {};
        heroHead_ = sim_->player().anim.pos + Vec3{0, HEAD_JOINT_GUESS * heightOf(sim_->player()), 0};
        previewDrag_ = false;
        window_.captureMouse(false);
    } else {
        lookMenu_.close();
    }
    refreshHeroModel(playerLook());
}

void Game::closeHeroMenu() {
    setHeroPage(false);
    heroMenu_.close();
}

bool Game::clickHeroTab(Input& in) {
    if (!in.mousePressed(key::MOUSE_LEFT) || window_.mouseCaptured()) return false;
    const float ratio = float(window_.pixelRatio());
    const HeroLayout L = heroMenuLayout(window_.framebufferWidth(), window_.framebufferHeight(), hudScale() / 2);
    for (int tab = 0; tab < 2; ++tab)
        if (L.tabs[size_t(tab)].contains(float(in.mouseX) * ratio, float(in.mouseY) * ratio)) {
            setHeroPage(tab == 1);
            return true;
        }
    return false;
}

void Game::pressLookKey(HeroKey heroKey) {
    const float unit = hudScale() / 2;
    const LookSubject subject = lookSubject();
    const std::vector<LookField> fields = lookFields(subject.look.species, subject.sex);
    lookMenu_.keepFieldInRange(fields);
    const LookField field = lookMenu_.current(fields);
    const HeroLayout L = heroMenuLayout(window_.framebufferWidth(), window_.framebufferHeight(), unit);
    const LookLayout page = lookLayout(L, unit, int(fields.size()));
    const CivilCatalog& catalog = civilCatalog();
    const auto choice = lookMenu_.press(heroKey, fields, lookSelection(field, subject, catalog), lookOptionCount(field, subject, catalog),
                                        lookColumns(field, page));
    if (choice) chooseHeroLook(*choice);
}

void Game::readLookMouse(Input& in) {
    if (window_.mouseCaptured() || !in.mousePressed(key::MOUSE_LEFT)) return;
    const float ratio = float(window_.pixelRatio()), unit = hudScale() / 2;
    const float mx = float(in.mouseX) * ratio, my = float(in.mouseY) * ratio;
    const LookSubject subject = lookSubject();
    const std::vector<LookField> fields = lookFields(subject.look.species, subject.sex);
    lookMenu_.keepFieldInRange(fields);
    const LookLayout page = lookLayout(heroMenuLayout(window_.framebufferWidth(), window_.framebufferHeight(), unit), unit, int(fields.size()));
    for (int i = 0; i < int(fields.size()); ++i)
        if (page.fields[size_t(i)].contains(mx, my)) {
            lookMenu_.clickField(i, fields);
            if (fields[size_t(i)] == LookField::Reset) chooseHeroLook({LookField::Reset, 0});
            return;
        }
    const LookField field = lookMenu_.current(fields);
    const bool grid = lookColumns(field, page) > 1;
    for (int option = 0; option < lookOptionCount(field, subject, civilCatalog()); ++option) {
        const HeroBox box = grid ? page.swatch(option) : page.optionRow(option);
        if (!box.contains(mx, my)) continue;
        if (const auto choice = lookMenu_.clickOption(option, fields)) chooseHeroLook(*choice);
        return;
    }
}

void Game::updatePreviewView(Input& in, double mouseDx, double mouseDy, float dt) {
    const float ratio = float(window_.pixelRatio());
    const HeroLayout L = heroMenuLayout(window_.framebufferWidth(), window_.framebufferHeight(), hudScale() / 2);
    const bool overPanel = L.panel.contains(float(in.mouseX) * ratio, float(in.mouseY) * ratio);
    const bool buttonHeld = in.mouseDown(key::MOUSE_LEFT) || in.mouseDown(key::MOUSE_RIGHT);
    if ((in.mousePressed(key::MOUSE_LEFT) || in.mousePressed(key::MOUSE_RIGHT)) && !overPanel) previewDrag_ = true;
    else if (!buttonHeld) previewDrag_ = false;
    if (previewDrag_) {
        preview_.rotate(-float(mouseDx) * DRAG_TURN);
        preview_.tilt(float(mouseDy) * DRAG_TILT);
    }
    const ControlBinding& turn = controlBinding(Control::HeroTurn);
    const ControlBinding& zoom = controlBinding(Control::HeroZoom);
    if (in.isDown(turn.keys[0])) preview_.rotate(-TURN_SPEED * dt);
    if (in.isDown(turn.keys[1])) preview_.rotate(TURN_SPEED * dt);
    if (in.isDown(zoom.keys[0])) preview_.zoomBy(ZOOM_SPEED * dt);
    if (in.isDown(zoom.keys[1])) preview_.zoomBy(-ZOOM_SPEED * dt);
    preview_.zoomBy(float(in.consumeWheel()) * WHEEL_ZOOM);
}

void Game::aimHeroPreview() {
    const Actor& hero = sim_->player();
    const float height = heightOf(hero);
    const float yaw = hero.anim.yaw + preview_.turn;
    const Vec3 focus = preview_.focus(hero.anim.pos, heroHead_, height);
    const Vec3 back{std::sin(yaw) * std::cos(preview_.pitch), std::sin(preview_.pitch), std::cos(yaw) * std::cos(preview_.pitch)};
    const Vec3 right = normalize(cross(back * -1.0f, {0, 1, 0}));
    float distance = preview_.distance() * height;
    if (float hit = distance; authoredMap_.loaded && !opts_.studio && authoredMap_.collision.raycast(focus, back, distance, hit))
        distance = std::max(CLOSEST_PREVIEW, hit - PREVIEW_WALL_GAP);
    const float width = float(window_.framebufferWidth()), screenHeight = float(std::max(1, window_.framebufferHeight()));
    const HeroLayout L = heroMenuLayout(window_.framebufferWidth(), window_.framebufferHeight(), hudScale() / 2);
    const float coveredShare = (width - L.panel.x) / width;
    const Vec3 aside = right * (coveredShare * std::tan(PREVIEW_FOV / 2) * (width / screenHeight) * distance);
    camera_.target = focus + aside;
    camera_.eye = camera_.target + back * distance;
    camera_.fovY = PREVIEW_FOV;
    camera_.zNear = PREVIEW_NEAR;
}

void Game::showAppearanceUi(const std::string& tokens) {
    openHeroMenu();
    setHeroPage(true);
    const CivilCatalog& catalog = civilCatalog();
    for (size_t at = tokens.find(','); at != std::string::npos;) {
        const size_t next = tokens.find(',', at + 1);
        const std::string token = tokens.substr(at + 1, next == std::string::npos ? next : next - at - 1);
        at = next;
        if (token == "kopf") {
            preview_.zoomBy(1);
        } else if (token == "hut") {
            chooseHeroLook({LookField::Headwear, 1});
        } else if (Species species; parseSpeciesId(token, species)) {
            const LookSubject subject = lookSubject();
            for (int option = 0; option < lookOptionCount(LookField::Species, subject, catalog); ++option)
                if (lookSpecies(option) == species) chooseHeroLook({LookField::Species, option});
        } else if (token.rfind("feld", 0) == 0) {
            const LookSubject subject = lookSubject();
            const std::vector<LookField> fields = lookFields(subject.look.species, subject.sex);
            lookMenu_.clickField(std::atoi(token.c_str() + 4), fields);
            pressLookKey(HeroKey::Right);
        } else if (token.rfind("wahl", 0) == 0) {
            const LookSubject subject = lookSubject();
            const std::vector<LookField> fields = lookFields(subject.look.species, subject.sex);
            chooseHeroLook({lookMenu_.current(fields), std::atoi(token.c_str() + 4)});
        } else if (!chooseCatalogEntry(token)) {
            std::fprintf(stderr, "Aussehen: '%s' passt nicht zu diesem Helden\n", token.c_str());
        }
    }
    settleHeroModel();
}

bool Game::chooseCatalogEntry(const std::string& id) {
    const CivilCatalog& catalog = civilCatalog();
    for (const LookField field : {LookField::Face, LookField::Head, LookField::Hair, LookField::Beard}) {
        const LookSubject subject = lookSubject();
        const std::vector<LookField> fields = lookFields(subject.look.species, subject.sex);
        if (std::find(fields.begin(), fields.end(), field) == fields.end()) continue;
        for (int option = 0; option < lookOptionCount(field, subject, catalog); ++option) {
            LookSubject trial = subject;
            chooseLook(field, option, trial, catalog);
            const bool matches = (field == LookField::Face && trial.look.face == catalog.faceIndex(id) + 1 && trial.look.face) ||
                                 (field == LookField::Head && trial.look.mechanicalHead == catalog.headIndex(id) + 1 && trial.look.mechanicalHead) ||
                                 (field == LookField::Hair && trial.look.hairStyle == catalog.hairIndex(id) + 1 && trial.look.hairStyle) ||
                                 (field == LookField::Beard && trial.look.beardStyle == catalog.beardIndex(id) + 1 && trial.look.beardStyle);
            if (!matches) continue;
            chooseHeroLook({field, option});
            return true;
        }
    }
    return false;
}

}
