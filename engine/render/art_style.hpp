#pragma once
#include <string>
#include <vector>

#include "engine/core/vecmath.hpp"

namespace mm {

enum class Tonemapper : int { Aces = 0, Filmic = 1, Painted = 2 };

struct ArtStyle {
    const char* key = "A";
    const char* name = "Grounded";
    const char* alias = "standard";
    const char* summary = "Realistisches PBR, Foto-Detail, neutrales ACES";

    Tonemapper tonemapper = Tonemapper::Aces;
    float exposure = 1.0f;

    float painterly = 0.0f;
    float outline = 0.0f;
    float silhouetteGlow = 0.0f;
    Vec3 glowColour{1.0f, 0.68f, 0.4f};
    float shafts = 0.0f;

    float bloomStrength = 0.08f;
    float bloomThreshold = 1.3f;
    float bloomKnee = 0.8f;

    float umberPull = 0.0f;
    float saturation = 1.08f;
    Vec3 shadowTint{0.97f, 0.99f, 1.04f};
    Vec3 highlightTint{1.03f, 1.0f, 0.96f};
    float splitLow = 0.2f;
    float splitHigh = 0.8f;
    Vec3 lift{0, 0, 0};
    Vec3 gamma{1, 1, 1};
    Vec3 gain{1, 1, 1};
    float contrast = 1.0f;
    float vignette = 0.35f;
    Vec3 vignetteColour{0, 0, 0};
    float vignetteInner = 0.0f;
    float grain = 0.0f;

    float fogDensityDay = 1.0f;
    float fogDensityNight = 1.0f;
    Vec3 fogTint{1, 1, 1};
    float haze = 1.0f;
    float hazeAdd = 0.0f;
    float cloudCoverage = -1.0f;

    float albedoDetail = 1.0f;
    float simplifyBias = 0.0f;
    float normalStrength = 1.0f;
    float roughnessBias = 0.0f;
    float ambient = 1.0f;
    float rim = 0.0f;
    Vec3 rimColour{1, 1, 1};
    float rimPower = 3.0f;
    float rimFloor = 0.0f;
    float edgeWear = 0.0f;

    float facet = 0.0f;
    float flatPaint = 0.0f;
    float lightSteps = 0.0f;
    bool paintedSky = false;

    float skySaturation = 1.0f;
    Vec3 skyHorizon{1, 1, 1};
    float skyHorizonGlow = 0.0f;
};

struct StyleUbo {
    Vec3 rimColour;
    float rimPower;
    Vec3 glowColour;
    float silhouetteGlow;
    Vec3 skyHorizon;
    float skySaturation;
    Vec3 shadowTint;
    float saturation;
    Vec3 highlightTint;
    float grain;
    Vec3 lift;
    float contrast;
    Vec3 gamma;
    float vignette;
    Vec3 gain;
    float vignetteInner;
    Vec3 vignetteColour;
    float umberPull;
    float albedoDetail, normalStrength, roughnessBias, simplifyBias;
    float edgeWear, edgeCurvatureStart, edgeCurvatureFull, rimFloor;
    float painterly, outline, shafts, rim;
    float bloomStrength, bloomThreshold, bloomKnee, skyHorizonGlow;
    float splitLow, splitHigh;
    int tonemapper, toneCurve;
    float facet, flatPaint, lightSteps, paintedSky;
};
static_assert(sizeof(Vec3) == 12, "StyleUbo packs a Vec3 and a float into one std140 vec4");
static_assert(sizeof(StyleUbo) == 240, "StyleUbo mirrors the std140 Style block in glsl::HEADER");

const std::vector<ArtStyle>& artStyles();
int artStyleCount();
const ArtStyle& artStyle(int index);
const ArtStyle& defaultArtStyle();
int findArtStyle(const std::string& keyNameOrAlias);
std::string validateArtStyle(const ArtStyle& s);

bool hasToneCurve(const ArtStyle& s);
float styledFogDensity(const ArtStyle& s, float sunHeight);
StyleUbo styleUniforms(const ArtStyle& s);

}  // namespace mm
