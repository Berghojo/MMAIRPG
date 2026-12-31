#include <algorithm>
#include <cmath>

#include "game/content/npc_appearance.hpp"
#include "game/game.hpp"
#include "game/sim/npc.hpp"
#include "game/sim/npc_anim.hpp"

namespace game {
using namespace mm;

namespace {

constexpr float SPACING = 0.95f, ROW_DEPTH = 1.6f;
constexpr int PER_ROW = 8;
constexpr NpcRole CIVIL_ROLE_CYCLE[] = {NpcRole::Worker, NpcRole::Vendor, NpcRole::Loiterer, NpcRole::Urchin,
                                        NpcRole::Beggar, NpcRole::Lamplighter, NpcRole::Porter, NpcRole::Loiterer};

}  // namespace

CivilEnvironment Game::civilEnvironment() const {
    constexpr float DAWN = 6.0f, DUSK = 20.0f;
    return {weather_.rain > 0.5f, hours_ < DAWN || hours_ > DUSK};
}

void Game::addCivilianShowcase() {
    if (!civilians_ || !civilians_->ready()) return;
    const CivilCatalog& catalog = civilCatalog();
    const NPCAppearanceGenerator generator(catalog);
    const int count = opts_.civilianNamed ? int(catalog.named.size()) : opts_.civilianCount;
    const Actor& p = sim_->player();
    for (int k = 0; k < count; ++k) {
        NpcAppearanceRequest request;
        request.seed = uint32_t(opts_.civilianFirst + k) * 2654435761u;
        request.district = map_.id;
        request.role = CIVIL_ROLE_CYCLE[size_t(k) % std::size(CIVIL_ROLE_CYCLE)];
        request.phase = sim_->worldPhase();
        request.environment = civilEnvironment();
        if (opts_.civilianNamed) request.named = catalog.named[size_t(k)].id;
        if (request.role == NpcRole::Porter) request.species = Species::Automaton;
        const CivilianLook look = generator.generate(request);

        const int row = k / PER_ROW, inRow = std::min(count - row * PER_ROW, PER_ROW);
        Vec3 pos = p.anim.pos + Vec3{(float(k % PER_ROW) - float(inRow - 1) * 0.5f) * SPACING, 0, -ROW_DEPTH * float(row)};
        if (!opts_.studio) pos.y = sim_->ground().height(pos.x, pos.z);
        Mat4 root = Mat4::translate(pos);
        Pose pose;
        if (opts_.turnaroundPose) {
            pose = characterTurnaroundPose(opts_.turnaroundArmDegrees * PI / 180.0f, opts_.turnaroundLegDegrees * PI / 180.0f);
        } else {
            NpcPoseInput in;
            in.pos = pos;
            in.species = look.identity.species;
            in.feminine = look.identity.sex == Sex::Female;
            in.seed = request.seed;
            in.time = p.anim.time;
            in.speed = opts_.civilianSpeed;
            in.walkPhase = std::fmod(in.time * in.speed / (2.0f * npcStepLength(in.speed)) + 0.13f * float(k), 1.0f);
            evaluateNpcPose(in, pose, root);
        }
        const float distance = length(pos - camera_.eye);
        const int lod = characterLod(characterPixels(1.0f, distance), -1, opts_.characterLod);
        charStats_.triangles += civilians_->preview(look, pose, root, lod, renderer_->bones, dynamic_);
    }
}

}  // namespace game
