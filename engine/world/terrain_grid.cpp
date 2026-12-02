#include "engine/world/terrain_grid.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "engine/gfx/image.hpp"

namespace mm {

void TerrainLayer::cellTriangles(int i, int j, Vec3 out[6]) const {
    const Vec3 a = vertex(i, j), b = vertex(i + 1, j), c = vertex(i + 1, j + 1), d = vertex(i, j + 1);
    out[0] = a, out[1] = d, out[2] = c;
    out[3] = a, out[4] = c, out[5] = b;
}

float TerrainLayer::height(float x, float z, Vec3* normal) const {
    const float gx = std::clamp((x - x0) / cell, 0.0f, float(cols - 1) - 1e-4f);
    const float gz = std::clamp((z - z0) / cell, 0.0f, float(rows - 1) - 1e-4f);
    const int i = std::min(int(gx), cols - 2), j = std::min(int(gz), rows - 2);
    const float fx = gx - float(i), fz = gz - float(j);
    const float ha = at(i, j), hb = at(i + 1, j), hc = at(i + 1, j + 1), hd = at(i, j + 1);
    float y = 0.0f;
    Vec3 n{0, 1, 0};
    if (fz >= fx) {
        y = ha + fz * (hd - ha) + fx * (hc - hd);
        n = Vec3{-(hc - hd), cell, -(hd - ha)};
    } else {
        y = ha + fx * (hb - ha) + fz * (hc - hb);
        n = Vec3{-(hb - ha), cell, -(hc - hb)};
    }
    if (normal) *normal = normalize(n);
    return y;
}

const TerrainLayer* TerrainGrid::layerAt(float x, float z) const {
    for (size_t k = layers.size(); k-- > 0;)
        if (layers[k].contains(x, z)) return &layers[k];
    return nullptr;
}

bool TerrainGrid::height(float x, float z, float& y, Vec3* normal) const {
    const TerrainLayer* l = layerAt(x, z);
    if (!l) return false;
    const int i = std::clamp(int((x - l->x0) / l->cell), 0, l->cols - 2), j = std::clamp(int((z - l->z0) / l->cell), 0, l->rows - 2);
    if (l->material(i, j) == 255) return false;
    y = l->height(x, z, normal);
    return true;
}

bool TerrainGrid::coveredByFiner(size_t layer, int i, int j) const {
    const TerrainLayer& l = layers[layer];
    const float cx0 = l.x0 + l.cell * float(i), cz0 = l.z0 + l.cell * float(j);
    const float cx1 = cx0 + l.cell, cz1 = cz0 + l.cell;
    for (size_t k = layer + 1; k < layers.size(); ++k) {
        const TerrainLayer& f = layers[k];
        if (cx0 >= f.x0 - 1e-3f && cz0 >= f.z0 - 1e-3f && cx1 <= f.x1() + 1e-3f && cz1 <= f.z1() + 1e-3f) return true;
    }
    return false;
}

void TerrainGrid::updateRange() {
    minY = std::numeric_limits<float>::max();
    maxY = -std::numeric_limits<float>::max();
    for (const TerrainLayer& l : layers)
        for (float v : l.h) minY = std::min(minY, v), maxY = std::max(maxY, v);
    if (layers.empty()) minY = maxY = 0.0f;
}

bool loadTerrainLayer(const std::string& pngPath, float x0, float z0, float cell, float minY, float step, TerrainLayer& out) {
    DecodedImage img;
    if (!loadPngFile(pngPath, img) || img.width < 2 || img.height < 2) return false;
    out = TerrainLayer{};
    out.x0 = x0, out.z0 = z0, out.cell = cell;
    out.cols = img.width, out.rows = img.height;
    const size_t n = size_t(img.width) * size_t(img.height);
    out.h.resize(n);
    out.mat.resize(n);
    for (size_t k = 0; k < n; ++k) {
        const uint8_t* p = &img.rgba[k * 4];
        out.h[k] = minY + float(int(p[0]) * 256 + int(p[1])) * step;
        out.mat[k] = p[3] == 0 ? uint8_t(255) : p[2];
    }
    return true;
}

}  // namespace mm
