#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "engine/core/vecmath.hpp"

namespace mm {

/**
 * Authored ground as height grids: a coarse layer over the whole map and finer layers over the city cores. Every cell is
 * split along its (i,j)-(i+1,j+1) diagonal, exactly like the rendered tiles, so the walkable height is the drawn surface.
 */
struct TerrainLayer {
    float x0 = 0.0f, z0 = 0.0f, cell = 1.0f;
    int cols = 0, rows = 0;
    std::vector<float> h;
    std::vector<uint8_t> mat;

    float x1() const { return x0 + cell * float(cols - 1); }
    float z1() const { return z0 + cell * float(rows - 1); }
    bool contains(float x, float z) const { return cols > 1 && rows > 1 && x >= x0 && z >= z0 && x <= x1() && z <= z1(); }
    float at(int i, int j) const { return h[size_t(j) * size_t(cols) + size_t(i)]; }
    Vec3 vertex(int i, int j) const { return {x0 + cell * float(i), at(i, j), z0 + cell * float(j)}; }
    uint8_t material(int i, int j) const { return mat[size_t(j) * size_t(cols) + size_t(i)]; }
    void cellTriangles(int i, int j, Vec3 out[6]) const;
    float height(float x, float z, Vec3* normal = nullptr) const;
};

struct TerrainGrid {
    std::vector<TerrainLayer> layers;
    float minY = 0.0f, maxY = 0.0f;

    bool empty() const { return layers.empty(); }
    const TerrainLayer* layerAt(float x, float z) const;
    bool height(float x, float z, float& y, Vec3* normal = nullptr) const;
    /** Is coarse cell (i, j) of `layer` covered by a finer layer (and therefore not drawn or collided)? */
    bool coveredByFiner(size_t layer, int i, int j) const;
    void updateRange();
};

/** RGBA8 grid image: R,G = height (hi, lo) quantised as minY + value * step, B = material index, A = 0 marks a hole. */
bool loadTerrainLayer(const std::string& pngPath, float x0, float z0, float cell, float minY, float step, TerrainLayer& out);

}  // namespace mm
