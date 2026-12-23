#pragma once
// Hard-surface modeling kit: polygon generators for hand-modelled props, weapons and armour (no SDF, no GPU).
//
// Everything is built into a Soup (positions + triangles, counter-clockwise = outward) and turned into render
// geometry by toMesh(), which welds positions and splits normals at creases: faces meeting at more than
// `creaseDeg` keep their own flat normal (bevels, chamfers, panel edges read as hard), gentler angles are
// smoothed (domes, curved plates, lathe profiles). Units are metres; every generator is deterministic.
#include <cstdint>
#include <functional>
#include <vector>

#include "engine/core/math.hpp"
#include "engine/render/mesh.hpp"

namespace mm::hs {

struct Soup {
    std::vector<Vec3> p;
    std::vector<uint32_t> idx;
    /** Empty, or one authored texture point per position (hair strips, see stripMesh). */
    std::vector<Vec2> uv;

    uint32_t add(Vec3 v) {
        p.push_back(v);
        return uint32_t(p.size() - 1);
    }
    void tri(uint32_t a, uint32_t b, uint32_t c) { idx.insert(idx.end(), {a, b, c}); }
    void quad(uint32_t a, uint32_t b, uint32_t c, uint32_t d) { idx.insert(idx.end(), {a, b, c, a, c, d}); }
    /** Adds the quad a b c d, flipped if its normal points away from `want`. */
    void quadFacing(Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec3 want);
    void append(const Soup& o, const Mat4& xf = Mat4{});
    void flip();
    size_t triangles() const { return idx.size() / 3; }
    void bounds(Vec3& lo, Vec3& hi) const;
};

/** Welds the soup and reduces it by quadric edge collapses within `maxError` metres (flat plate regions collapse to
 * a few triangles, curvature and silhouettes keep their vertices). Returns the triangle count. */
size_t simplify(Soup& s, float maxError);

/** Removes closed parts (connected through welded vertices) whose bounding box diagonal is below `minDiag`
 * (rivet heads, small bosses) - for distant LODs. Returns the triangles left. */
size_t dropSmall(Soup& s, float minDiag);

/** Welds by position, splits normals at creases sharper than `creaseDeg`, ao per vertex = 1. */
MeshData toMesh(const Soup& s, float creaseDeg = 40.0f);

/** Thin open strips with authored texture points: nothing is welded or split, every vertex gets its smooth normal. */
MeshData stripMesh(const Soup& s);

/** Ear-clipping triangulation of a polygon with holes. Indices refer to the concatenation outer + holes...;
 * the outer loop may be either orientation (it is treated as CCW), holes are any orientation too. */
std::vector<uint32_t> triangulate(const std::vector<Vec2>& outer, const std::vector<std::vector<Vec2>>& holes = {});
/** Signed area (> 0 counter-clockwise). */
float polygonArea(const std::vector<Vec2>& poly);

/**
 * Slab extruded along Z from a 2D outline (XY) with optional holes. Half-thickness per outline vertex
 * (`half` sized like outer + holes concatenated, or one value for all), chamfered by `bevel` on both faces.
 * Varying thickness makes wedges: a blade thick at the spine and thin at the edge.
 */
Soup extrude(const std::vector<Vec2>& outer, const std::vector<std::vector<Vec2>>& holes, const std::vector<float>& half, float bevel);
inline Soup extrude(const std::vector<Vec2>& outer, float half, float bevel = 0) { return extrude(outer, {}, {half}, bevel); }

/** Surface of revolution around +Y of the profile (radius, y), low to high; radius 0 ends are poles.
 * `a0..a1` = angle range (radians, 0 = +Z, increasing towards +X); a full turn is closed. */
Soup lathe(const std::vector<Vec2>& profile, int segments, float a0 = 0, float a1 = 6.28318531f);

/** Closed 2D profile (x along the frame normal, y along the binormal, CCW) swept along a path; open paths get caps. */
Soup sweep(const std::vector<Vec2>& profile, const std::vector<Vec3>& path, bool closedPath = false, Vec3 up = {0, 1, 0});
/** Profiles for sweep/lathe: circle, rounded rectangle (w x h, corner radius). */
std::vector<Vec2> circle(float r, int segments);
std::vector<Vec2> roundRect(float w, float h, float r, int cornerSegments = 2);
/** Regular gear outline: `teeth` teeth between radius rRoot and rTip (tooth width ~ half the pitch). */
std::vector<Vec2> gearOutline(int teeth, float rRoot, float rTip);

/** Bevelled box (centre, half extents), chamfer `bevel`. */
Soup box(Vec3 c, Vec3 half, float bevel = 0);
/** Cylinder along +Y from y0 to y1 with chamfered rims. */
Soup cylinder(float r, float y0, float y1, int segments, float bevel = 0);
/** Domed rivet head at `pos`, sitting on a surface with normal `n`. */
Soup rivet(Vec3 pos, Vec3 n, float r, int segments = 6);

/** Parametric surface for plates: point and outward normal at (u, v) in [0, 1]^2. */
using SurfaceFn = std::function<void(float u, float v, Vec3& point, Vec3& normal)>;
/**
 * Curved plate of thickness `thick` over a parametric surface (inner face on the surface, outer face pushed out
 * along the normal), border walls closing it. `rim` > 0 adds a rolled rim (tube of that radius) along the outer
 * border; `rimMask` bits 0..3 select the borders v=0, u=1, v=1, u=0.
 */
Soup plate(const SurfaceFn& f, int nu, int nv, float thick, float rim = 0, unsigned rimMask = 15, int rimSegments = 6);
/** Points along one plate border (outer face), for rivet rows: border 0 v=0, 1 u=1, 2 v=1, 3 u=0. */
std::vector<std::pair<Vec3, Vec3>> plateBorder(const SurfaceFn& f, int border, int count, float thick, float inset);

/** Trim mask over the surface domain: > 0 keeps material (e.g. minus the signed distance of cut shapes). */
using KeepFn = std::function<float(float u, float v)>;
struct Trimmed {
    Soup soup;
    /** Border loops on the outer face (point, outward surface normal), counter-clockwise in (u, v). */
    std::vector<std::vector<std::pair<Vec3, Vec3>>> borders;
    /** The (u, v) of every border point, same layout as `borders`. */
    std::vector<std::vector<Vec2>> borderUV;
};
/**
 * Plate over the part of a parametric surface where `keep` > 0: the trim line is found per grid cell (marching
 * squares, linear crossings), so openings and cut edges follow smooth contours instead of the grid. Inner face on
 * the surface, outer face `thick` out along the normal, walls along every border. `wrapU`: u = 0 and 1 meet (tubes).
 */
Trimmed trimmedPlate(const SurfaceFn& f, const KeepFn& keep, int nu, int nv, float thick, bool wrapU = false);
/** Rolled rim (tube of radius r) along a border loop of a trimmed plate, only where `on(u, v)` holds (open runs). */
Soup rimAlong(const std::vector<std::pair<Vec3, Vec3>>& loop, const std::vector<Vec2>& uv, float r, const std::function<bool(Vec2)>& on,
              float lift, int segments = 6);
/** The same with a flat, square-edged bar (width x height) instead of a round tube: forged edges. */
Soup barAlong(const std::vector<std::pair<Vec3, Vec3>>& loop, const std::vector<Vec2>& uv, float width, float height,
              const std::function<bool(Vec2)>& on, float lift);

/** Frame with +Y along `dir` (any perpendicular twist) placed at `at`. */
Mat4 frameY(Vec3 at, Vec3 dir);

}  // namespace mm::hs
