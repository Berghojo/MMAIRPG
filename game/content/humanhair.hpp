#pragma once
// Realistic hair for MakeHuman bodies: the MakeHuman hair proxies (CC0 assets, converted by
// tools/import_makehuman_hair.py into assets/human/hair.mhh + hair.dds) are alpha-textured hair cards bound
// to the base mesh. Every card vertex follows three skin vertices of the morphed body plus an offset that
// scales with the head, so a style fits every face and skull; skin weights come from the same vertices.
// The renderer shades them as material type 12 (strand texture layer = DynamicInstance::detailLayer).
#include <string>
#include <vector>

#include "engine/render/mesh.hpp"
#include "game/content/appearance.hpp"

namespace game {

struct HumanBody;

/** Hair card UVs are shifted by this in u (the texture repeats): the shader tells cards apart from the
 * sculpted facial hair / mohawk that shares the HAIR slot by u >= HAIR_CARD_U / 2. */
constexpr float HAIR_CARD_U = 8.0f;

struct HairStyleInfo {
    std::string name;  // MakeHuman proxy name, e.g. "long01"
    int layer = 0;     // layer of the hair texture array
    size_t vertices = 0, triangles = 0;
};

/** False when hair.mhh is missing, unreadable or made for another base mesh (sculpted hair is used then). */
bool hairProxiesAvailable();
/** Styles of hair.mhh in file order (empty without the asset). */
std::vector<HairStyleInfo> hairStyles();
/** Proxy name a Hair style maps to for a body sex, nullptr for styles that stay sculpted (bald, mohawk). */
const char* hairProxyName(Hair h, bool female);
/** Style index (into hairStyles()) that replaces the sculpted hair of this look, -1 if none: humans with a
 * MakeHuman body and a mapped style only. */
int hairProxyStyle(const Appearance& a);
/** Texture layer of hairProxyStyle(a), -1 if none. */
int hairProxyLayer(const Appearance& a);

/**
 * Fits style `style` to a morphed body: bind-pose cards (metres, like HumanBody::body) with volume normals
 * (outward from the head and the hair's fall line), slot HAIR, UV u shifted by HAIR_CARD_U, root occlusion
 * in the vertex AO (also in `r`, untouched by later outfit occlusion) and skin weights blended from the bound body vertices. One side per card (simplify it
 * for LODs, then addHairBackFaces). Empty if the asset is missing or was made for another base mesh.
 */
mm::MeshData fitHairStyle(const HumanBody& hb, int style);
/** Cards are seen from both sides but the renderer culls back faces: adds every triangle reversed (same
 * vertices; the volume normals light both sides alike). */
void addHairBackFaces(mm::MeshData& md);
/** Strand roughness for the HAIR material of hairProxyStyle(a): short styles get broader, weaker highlights
 * (their cards curve tightly, and sharp lobes show every card). */
float hairProxyRoughness(const Appearance& a);
/**
 * A level of detail of fitted cards: whole cards are kept, outermost first, until `maxTriangles` (one side)
 * are used. Outermost = near the outer hull of the hair in its direction from the skull, blended with the
 * style's own baked occlusion (vertex `r`, as fitHairStyle stores it; the outfit's shading is not used);
 * cards larger than an eighth of the budget count triangle by triangle. Unused vertices are dropped.
 * `outward` turns every triangle to face along its vertex normals (for single-sided far LODs).
 */
mm::MeshData reduceHairCards(const mm::MeshData& md, size_t maxTriangles, bool outward);

}  // namespace game
