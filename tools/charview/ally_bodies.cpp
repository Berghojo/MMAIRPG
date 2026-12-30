#include "tools/charview/ally_bodies.hpp"

#include <cstdio>
#include <fstream>
#include <map>
#include <memory>

#include "game/content/ally_looks.hpp"
#include "game/content/civil_model.hpp"

using namespace mm;

namespace {

constexpr int EXPORTED_LOD = 1;

const game::CivilLods* lodsOf(const game::CivilShapeModel& shape, const game::CivilPiece& piece) {
    switch (piece.kind) {
        // cppcheck-suppress CastIntegerToAddressAtReturn
        case game::CivilPieceKind::Body: return &shape.body;
        case game::CivilPieceKind::Head: return &shape.heads[size_t(piece.index)];
        case game::CivilPieceKind::Hair: return &shape.hair[size_t(piece.index)];
        case game::CivilPieceKind::Beard: return &shape.beards[size_t(piece.index)];
        case game::CivilPieceKind::Garment: return &shape.garments[size_t(piece.index)];
    }
    return nullptr;
}

const char* groupOf(const game::CivilPiece& piece) {
    constexpr const char* NAMES[] = {"body", "head", "hair", "beard", "garment"};
    return NAMES[size_t(piece.kind)];
}

bool writeUnit(const game::AllyUnit& unit, const game::CivilShapeModel& shape, const std::string& path) {
    const game::CivilianLook look = game::allyLook(unit, 1);
    const std::array<game::AllyDye, game::CIVIL_LAYERS> dyes = game::allyDyes(unit, look);
    const game::CivilAssembly assembly = game::assembleCivilian(game::civilCatalog(), look, EXPORTED_LOD);
    std::ofstream out(path);
    size_t offset = 1;
    for (int p = 0; p < assembly.count; ++p) {
        const game::CivilPiece& piece = assembly.pieces[size_t(p)];
        const game::CivilLods* lods = lodsOf(shape, piece);
        if (!lods) continue;
        const Vec3 dye = piece.kind == game::CivilPieceKind::Garment ? dyes[size_t(piece.layer)].colours[0] : Vec3{0.7f, 0.5f, 0.4f};
        for (const game::CivilMesh& m : (*lods)[EXPORTED_LOD]) {
            out << "g " << groupOf(piece) << '_' << piece.index << '\n' << "# colour " << dye.x << ' ' << dye.y << ' ' << dye.z << '\n';
            for (const MeshVertex& v : m.mesh.vertices) out << "v " << v.px << ' ' << v.py << ' ' << v.pz << '\n';
            std::array<game::IndexRange, game::CIVIL_RANGES> ranges;
            const int count = game::visibleRanges(m.start, piece.omit, ranges);
            for (int r = 0; r < count; ++r)
                for (uint32_t i = ranges[size_t(r)].first; i + 2 < ranges[size_t(r)].first + ranges[size_t(r)].count; i += 3)
                    out << "f " << offset + m.mesh.indices[i] << ' ' << offset + m.mesh.indices[i + 1] << ' ' << offset + m.mesh.indices[i + 2] << '\n';
            offset += m.mesh.vertices.size();
        }
    }
    std::ofstream frames(path + ".frames");
    for (size_t b = 0; b < shape.inverseBind.size(); ++b) {
        const Mat4 bind = shape.inverseBind[b].inverse();
        frames << shape.skel.bones()[b].name << ' ' << b;
        for (int row = 0; row < 3; ++row)
            for (int column = 0; column < 4; ++column) frames << ' ' << bind(row, column);
        frames << '\n';
    }
    return bool(out) && bool(frames);
}

}  // namespace

bool writeAllyBodies(const std::string& directory) {
    std::map<int, std::unique_ptr<game::CivilShapeModel>> shapes;
    for (const game::AllyUnit& unit : game::allyCatalog().units) {
        if (unit.body != game::AllyBody::Humanoid) continue;
        std::unique_ptr<game::CivilShapeModel>& shape = shapes[game::civilShapeIndex(unit.look.species, unit.look.sex)];
        if (!shape) shape = std::make_unique<game::CivilShapeModel>(game::buildCivilShape(game::civilCatalog(), unit.look.species, unit.look.sex));
        if (!writeUnit(unit, *shape, directory + "/" + unit.id + ".obj")) return false;
        std::printf("%s\n", unit.id.c_str());
    }
    return true;
}
