#pragma once
// ART DIRECTION: one record drives everything look-related (tone curve, grade, bloom, atmosphere, surface
// stylisation, ink lines, painterly filter, sky). The renderer applies it globally (Renderer::style); the
// look-dev scene (--lookdev) cycles the candidates below so they can be compared in the real renderer.
// GPU-free (mm_core): the preset table and its parameter ranges are unit tested.
#include <string>
#include <vector>

#include "engine/core/vecmath.hpp"

namespace mm {

enum class Tonemapper : int {
    Aces = 0,    // Stephen Hill's ACES fit (the game's current curve): hue shifts towards white in highlights
    Filmic = 1,  // Hable / Uncharted 2: softer shoulder, lower contrast, more highlight detail
    Painted = 2  // ACES curve on luminance only: glows keep their hue (amber gas, toxic green) like painted light
};

struct ArtStyle {
    const char* key = "A";        // short label (A..D) shown on screen and in the contact sheets
    const char* name = "Grounded";
    const char* summary = "";     // German one-liner for the look-dev overlay

    // ---- tone mapping
    Tonemapper tonemapper = Tonemapper::Aces;
    float exposure = 1.0f;  // multiplies the auto-exposure target

    // ---- colour grade (display-linear, after the tone curve). Identity: lift 0, gamma 1, gain 1, contrast 1.
    Vec3 lift{0, 0, 0}, gamma{1, 1, 1}, gain{1, 1, 1};
    float contrast = 1.0f;    // around linear mid grey (0.18)
    float saturation = 1.08f;
    Vec3 shadowTint{0.97f, 0.99f, 1.04f};     // split toning: multiplier in the shadows ...
    Vec3 highlightTint{1.03f, 1.0f, 0.96f};   // ... and in the highlights
    float vignette = 0.35f;

    // ---- bloom
    float bloomStrength = 0.08f;
    float bloomThreshold = 1.3f;  // exposed brightness where bloom is fully on (soft knee 0.5 below)

    // ---- atmosphere
    float fogDensity = 1.0f;     // multiplies the height fog
    Vec3 fogTint{1, 1, 1};       // multiplies the fog inscatter colour
    float haze = 1.0f;           // multiplies the lamp-haze scattering (halos around gas lamps)
    float shafts = 0.0f;         // screen-space sun shafts (0 = off, no cost)

    // ---- surfaces
    float albedoDetail = 1.0f;   // 1 photo/scan detail as baked .. 0 simplified (blurred mip, flat relief tint)
    float simplifyBias = 0.0f;   // mip bias of the simplified albedo (value groups instead of grain)
    float normalStrength = 1.0f; // 0 flat (geometry only) .. 1 as baked .. 1.5 exaggerated
    float roughnessBias = 0.0f;  // added to roughness (positive: broader, softer highlights)
    float ambient = 1.0f;        // sky light (IBL) multiplier: lighter, fuller shadows when > 1
    float rim = 0.0f;            // fresnel rim light on characters and props (0 = off)
    Vec3 rimColour{1, 1, 1};
    float rimPower = 3.0f;
    float rimFloor = 0.0f;       // absolute rim radiance where the sky gives none (night, underground)
    float edgeWear = 0.0f;       // curvature highlight on metal and leather edges (worn brass, polished iron)

    // ---- stylisation filters
    float outline = 0.0f;        // ink lines on depth silhouettes (0 = off, no cost)
    float painterly = 0.0f;      // Kuwahara oil-paint filter strength (0 = off, no cost)

    // ---- sky
    float skySaturation = 1.0f;
    Vec3 skyHorizon{1, 1, 1};    // glow colour added towards the horizon ...
    float skyHorizonGlow = 0.0f; // ... and its strength (0 = physical sky only)
};

/** The art-direction candidates, A first (A = the game's current look, bit for bit). */
const std::vector<ArtStyle>& artStyles();
inline int artStyleCount() { return int(artStyles().size()); }
/** Preset by index (wraps around), so a key press can simply increment. */
const ArtStyle& artStyle(int index);
/** Index of the preset with this key ("A".."D", case-insensitive) or name; -1 if none. */
int findArtStyle(const std::string& keyOrName);
/** Empty if every parameter is inside its supported range, else a description of the first violation. */
std::string validateArtStyle(const ArtStyle& s);

}  // namespace mm
