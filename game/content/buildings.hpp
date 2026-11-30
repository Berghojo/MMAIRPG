#pragma once
// Modular building kit of the steam city: every piece is one instanced mesh with up to three LODs at
// real scale (storey 3.5 m, ground storey 4.4 m, bay ~3.4 m, cobbles ~12 cm). cityInstances() turns a
// CityPlan into placed modules for engine/render/static_props. GPU-free (mm_game_logic).
//
// Texturing: unless a vertex has CF_MESHUV, the shader projects the material from world space (walls
// (x|z, y), floors/roofs (x, z)), so pieces can be scaled non-uniformly without stretching bricks.
#include <array>
#include <vector>

#include "engine/render/static_instance.hpp"
#include "game/content/city.hpp"

namespace game {

/** City vertex flags (MeshVertex::flags) read by shaders_city.hpp; layers are CityLayer (materials.hpp). */
enum CityFlags : uint8_t {
    CF_TERRAIN = 1,
    CF_MESHUV = 8,     // mesh uv in metres (round pieces); scaled by the instance's x scale
    CF_GLASS = 16,     // window glass: reflective, emissive at night when the instance's lit bit is set
    CF_LAMP = 32,      // lamp glass / furnace: emissive from dusk on regardless of the lit bit
    CF_PROCWIN = 64,   // distant facade quad: uv in [0,1] over the bay, window rect in the colour bytes
    CF_TINT = 128,     // painted: albedo times a colour from the instance seed (shop fronts, doors, canvas)
};

enum class Piece : int {
    Box,  // unit box x,z in [-0.5,0.5], y in [0,1] (bodies, walls, slabs; layer via params.w)
    RoofCap, Plinth, Belt, Cornice, Parapet, GableRoof, MansardSide, MansardCorner, Dormer, SawTooth, DomeDrum, Dome,
    ChimneyStack, WallPipe, HangingSign, Gear, Catwalk,
    BayWindow, BayWindowArch, BayWindowPair, BayBalcony, BayBlank, BayGroundWindow, BayShop, BayDoor, BayArch,
    BayFactoryWindow, BayFactoryGate,
    Cobbles, Rails, GateTower,
    GasLamp, SteamVent, Bench, MarketStall, Bollard, Crates, Monument, TramStop, GuardPost, DeadTree, SlagHeap, PipeBridge,
    WaterTank, FactoryChimney,
    // hand-modelled (buildings_modelled.cpp)
    TurretStorey, TurretCorbel, TurretRoof, Spire, TowerStorey, ClockFace, BridgeSegment, Airship, AetherCrown, StreetArch,
    BayDoorOpen, BayFactoryGateOpen, InteriorBox,
    FurTable, FurChair, FurBed, FurShelf, FurStove, FurCounter, FurCrates, FurBarrel, FurWorkbench, FurStairs, FurLamp,
    FurRug, FurWallArt, FurPlant, FurHearth,
    HeroStatue, AetherOrrery, HarborShip, HarborCrane, PierDeck, Banner, Windmill, ElevatorPavilion,
    SidewalkSlab, TerraceRail, EntryStoop,
    GrandCathedral, StoneViaduct, TriumphalArch, FoundryReactor, ObservatoryDome, ClockCitadel, DrydockGantry,
    COUNT
};
constexpr int PIECE_COUNT = int(Piece::COUNT);

struct KitPiece {
    // empty mesh = not drawn at that LOD. The kit uses two levels (near detail, far quads/boxes; LOD2 stays
    // empty, lodDistance[1] = 1e9): beyond that the far level is already a few quads and maxDistance culls.
    std::array<mm::MeshData, 3> lod;
    float lodDistance[2] = {40, 120};
    float maxDistance = 1500;
    bool castsShadow = true;
};

/** Fills the hand-modelled pieces (turrets, spires, clock towers, skybridges, airships) into the kit. */
void addModelledPieces(std::vector<KitPiece>& kit);

/** All pieces, indexed by Piece. Deterministic, no GPU. */
std::vector<KitPiece> buildCityKit();

/** Placed modules of the whole district, sorted by piece (params[0]); lit bits from windowLit(). */
std::vector<mm::StaticInstance> cityInstances(const CityPlan& plan);

}  // namespace game
