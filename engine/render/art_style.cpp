#include "engine/render/art_style.hpp"

#include <algorithm>
#include <cctype>

namespace mm {

namespace {

constexpr float EDGE_CURVATURE_START = 6.0f;
constexpr float EDGE_CURVATURE_FULL = 25.0f;
constexpr float DAY_SUN_HEIGHT_START = -0.05f;
constexpr float DAY_SUN_HEIGHT_FULL = 0.25f;

ArtStyle groundedStyle() { return ArtStyle{}; }

ArtStyle stylizedPbrStyle() {
    ArtStyle s;
    s.key = "B";
    s.name = "Stylized PBR";
    s.alias = "stilisiert";
    s.summary = "Saubere Materialien, Randlicht, Kantenabrieb, satte Farben, weiches Bloom";
    s.tonemapper = Tonemapper::Filmic;
    s.exposure = 1.25f;
    s.lift = {0.004f, 0.008f, 0.012f};
    s.contrast = 1.15f;
    s.saturation = 1.28f;
    s.shadowTint = {0.93f, 0.99f, 1.07f};
    s.highlightTint = {1.07f, 1.0f, 0.91f};
    s.vignette = 0.3f;
    s.bloomStrength = 0.13f;
    s.bloomThreshold = 1.1f;
    s.bloomKnee = 0.6f;
    s.fogDensityDay = s.fogDensityNight = 1.2f;
    s.haze = 1.2f;
    s.albedoDetail = 0.3f;
    s.simplifyBias = 2.5f;
    s.normalStrength = 0.55f;
    s.roughnessBias = 0.06f;
    s.ambient = 1.2f;
    s.rim = 0.7f;
    s.rimColour = {1.0f, 0.88f, 0.7f};
    s.rimPower = 3.5f;
    s.rimFloor = 0.03f;
    s.edgeWear = 0.8f;
    s.skySaturation = 1.15f;
    s.skyHorizon = {1.0f, 0.75f, 0.5f};
    s.skyHorizonGlow = 0.12f;
    return s;
}

ArtStyle conceptStyle() {
    ArtStyle s;
    s.key = "C";
    s.name = "Konzept";
    s.alias = "konzept";
    s.summary = "Concept-Art-Look: Malfilter, Tuschekonturen, Messing-Grading, warmer Kohlenrauch";
    s.painterly = 0.85f;
    s.outline = 0.5f;
    s.silhouetteGlow = 0.6f;
    s.glowColour = {1.0f, 0.68f, 0.4f};
    s.bloomStrength = 0.14f;
    s.umberPull = 1.0f;
    s.saturation = 1.22f;
    s.shadowTint = {0.97f, 0.94f, 0.93f};
    s.highlightTint = {1.08f, 0.99f, 0.82f};
    s.splitLow = 0.04f;
    s.splitHigh = 0.6f;
    s.gamma = Vec3{1, 1, 1} * (0.5f / 0.45f);
    s.contrast = 1.15f;
    s.gain = {0.94f, 0.94f, 0.94f};
    s.lift = {0.03f, 0.022f, 0.014f};
    s.vignette = 1.0f;
    s.vignetteColour = {0.58f, 0.47f, 0.38f};
    s.vignetteInner = 0.08f;
    s.grain = 0.035f;
    s.fogDensityNight = 1.6f;
    s.fogDensityDay = 2.6f;
    s.fogTint = {1.06f, 0.88f, 0.68f};
    s.hazeAdd = 0.008f;
    s.cloudCoverage = 0.52f;
    return s;
}

ArtStyle stylizedAtmosphericStyle() {
    ArtStyle s = conceptStyle();
    const ArtStyle materials = stylizedPbrStyle();
    s.key = "D";
    s.name = "Stylized Atmospheric";
    s.alias = "atmosphaerisch";
    s.summary = "Stilisierte Materialien von B mit Licht und Luft von C, ohne Filter";
    s.tonemapper = Tonemapper::Painted;
    s.exposure = 0.86f;
    s.lift = {0.003f, 0.005f, 0.011f};
    s.painterly = s.outline = s.silhouetteGlow = 0.0f;
    s.grain = 0.0f;
    s.shafts = 0.36f;
    s.umberPull = 0.25f;
    s.saturation = 1.18f;
    s.shadowTint = {0.78f, 0.87f, 1.12f};
    s.highlightTint = {1.04f, 0.99f, 0.92f};
    s.splitLow = 0.05f;
    s.splitHigh = 0.68f;
    s.contrast = 1.12f;
    s.vignette = 0.48f;
    s.bloomStrength = 0.09f;
    s.bloomThreshold = 2.65f;
    s.bloomKnee = 0.35f;
    s.fogDensityDay = 0.92f;
    s.fogDensityNight = 0.88f;
    s.hazeAdd = 0.002f;
    s.albedoDetail = materials.albedoDetail;
    s.simplifyBias = materials.simplifyBias;
    s.normalStrength = 0.68f;
    s.roughnessBias = materials.roughnessBias;
    s.ambient = 0.92f;
    s.rim = 0.46f;
    s.rimColour = {1.0f, 0.86f, 0.62f};
    s.rimFloor = 0.03f;
    s.edgeWear = 1.10f;
    s.skySaturation = 1.20f;
    s.skyHorizon = {1.0f, 0.66f, 0.34f};
    s.skyHorizonGlow = 0.32f;
    return s;
}

ArtStyle cyberpunkOverdriveStyle() {
    ArtStyle s;
    s.key = "E";
    s.name = "Cyberpunk Overdrive";
    s.alias = "cyberpunk";
    s.summary = "Kontrastreiches ACES, anamorphes Neon-Bloom, tiefe Schatten, volumetrischer Dunst";
    s.tonemapper = Tonemapper::Aces;
    s.exposure = 1.08f;
    s.shafts = 0.55f;
    s.bloomStrength = 0.28f;
    s.bloomThreshold = 0.90f;
    s.bloomKnee = 0.50f;
    s.saturation = 1.28f;
    s.shadowTint = {0.80f, 0.95f, 1.16f};
    s.highlightTint = {1.12f, 0.98f, 0.92f};
    s.splitLow = 0.08f;
    s.splitHigh = 0.72f;
    s.lift = {-0.004f, 0.002f, 0.008f};
    s.contrast = 1.18f;
    s.vignette = 0.42f;
    s.fogDensityDay = 1.15f;
    s.fogDensityNight = 1.35f;
    s.haze = 1.8f;
    s.hazeAdd = 0.012f;
    s.rim = 0.42f;
    s.rimColour = {0.35f, 0.90f, 1.0f};
    s.rimPower = 3.2f;
    s.rimFloor = 0.02f;
    s.skySaturation = 1.28f;
    s.skyHorizon = {1.0f, 0.45f, 0.62f};
    s.skyHorizonGlow = 0.38f;
    return s;
}

ArtStyle aetherhavenStyle() {
    ArtStyle s;
    s.key = "F";
    s.name = "Aetherhaven";
    s.alias = "aetherhaven";
    s.summary = "Gemalter Abend wie im Stadtblatt: warmes Licht, violette Schatten, Abendrot, feine Konturen";
    s.tonemapper = Tonemapper::Painted;
    s.exposure = 0.98f;
    s.painterly = 0.55f;
    s.outline = 0.35f;
    s.silhouetteGlow = 0.12f;
    s.glowColour = {1.0f, 0.70f, 0.42f};
    s.shafts = 0.5f;
    s.bloomStrength = 0.17f;
    s.bloomThreshold = 1.2f;
    s.bloomKnee = 0.6f;
    s.umberPull = 0.12f;
    s.saturation = 1.30f;
    s.shadowTint = {0.92f, 0.91f, 1.10f};
    s.highlightTint = {1.12f, 1.0f, 0.86f};
    s.splitLow = 0.05f;
    s.splitHigh = 0.6f;
    s.lift = {0.006f, 0.005f, 0.010f};
    s.contrast = 1.20f;
    s.vignette = 0.45f;
    s.fogDensityDay = 1.35f;
    s.fogDensityNight = 1.2f;
    s.fogTint = {1.05f, 0.94f, 0.90f};
    s.hazeAdd = 0.004f;
    s.albedoDetail = 0.7f;
    s.simplifyBias = 0.8f;
    s.normalStrength = 0.85f;
    s.ambient = 1.1f;
    s.rim = 0.20f;
    s.rimColour = {1.0f, 0.82f, 0.58f};
    s.rimFloor = 0.02f;
    s.edgeWear = 0.3f;
    s.skySaturation = 1.25f;
    s.skyHorizon = {1.0f, 0.66f, 0.40f};
    s.skyHorizonGlow = 0.25f;
    return s;
}

ArtStyle brassEveningStyle() {
    ArtStyle s;
    s.key = "G";
    s.name = "Messingabend";
    s.alias = "messing";
    s.summary = "Klares Bild wie im Schuetzenblatt: goldenes Abendlicht, flieder Himmel, Weinrot, Messing, Tuerkis";
    s.tonemapper = Tonemapper::Painted;
    s.exposure = 1.06f;
    s.shafts = 0.30f;
    s.bloomStrength = 0.12f;
    s.bloomThreshold = 1.7f;
    s.bloomKnee = 0.5f;
    s.saturation = 1.24f;
    s.shadowTint = {0.93f, 0.91f, 1.12f};
    s.highlightTint = {1.10f, 1.0f, 0.88f};
    s.splitLow = 0.06f;
    s.splitHigh = 0.62f;
    s.lift = {0.004f, 0.003f, 0.009f};
    s.contrast = 1.14f;
    s.vignette = 0.25f;
    s.fogDensityDay = 1.15f;
    s.fogDensityNight = 1.0f;
    s.fogTint = {1.04f, 0.94f, 1.02f};
    s.hazeAdd = 0.002f;
    s.albedoDetail = 0.85f;
    s.simplifyBias = 0.3f;
    s.roughnessBias = -0.06f;
    s.ambient = 1.08f;
    s.rim = 0.32f;
    s.rimColour = {1.0f, 0.80f, 0.56f};
    s.rimPower = 3.6f;
    s.rimFloor = 0.02f;
    s.edgeWear = 0.45f;
    s.skySaturation = 1.20f;
    s.skyHorizon = {1.0f, 0.70f, 0.58f};
    s.skyHorizonGlow = 0.28f;
    return s;
}

ArtStyle handPaintedStyle() {
    ArtStyle s;
    s.key = "H";
    s.name = "Handgemalt";
    s.alias = "handgemalt";
    s.summary = "Handgemalt: runde Formen, weiches Licht, gemalte Kanten und Metalle, klarer Himmel";
    s.tonemapper = Tonemapper::Painted;
    s.flatPaint = 0.8f;
    s.lightSteps = 0.3f;
    s.paintedSky = true;
    s.saturation = 1.18f;
    s.albedoDetail = 0.22f;
    s.simplifyBias = 3.0f;
    s.normalStrength = 0.35f;
    s.ambient = 2.9f;
    s.exposure = 1.6f;
    s.shadowTint = {0.88f, 0.94f, 1.16f};
    s.highlightTint = {1.10f, 1.0f, 0.86f};
    s.shafts = 0.55f;
    s.contrast = 1.02f;
    s.bloomStrength = 0.10f;
    s.bloomThreshold = 1.8f;
    s.bloomKnee = 0.5f;
    s.vignette = 0.2f;
    s.fogDensityDay = 1.7f;
    s.haze = 0.8f;
    s.cloudCoverage = 0.07f;
    s.rim = 0.16f;
    s.rimColour = {1.0f, 0.88f, 0.70f};
    s.rimPower = 3.0f;
    return s;
}

std::string lowercase(std::string text) {
    for (char& c : text) c = char(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

bool within(float v, float lo, float hi) { return v >= lo && v <= hi; }
bool within(Vec3 v, float lo, float hi) { return within(v.x, lo, hi) && within(v.y, lo, hi) && within(v.z, lo, hi); }
bool isIdentity(Vec3 v, float one) { return v.x == one && v.y == one && v.z == one; }
bool hasText(const char* text) { return text && *text; }

float smoothstepf(float edge0, float edge1, float x) {
    const float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

}  // namespace

const std::vector<ArtStyle>& artStyles() {
    static const std::vector<ArtStyle> presets = {groundedStyle(), stylizedPbrStyle(), conceptStyle(), stylizedAtmosphericStyle(),
                                                  cyberpunkOverdriveStyle(), aetherhavenStyle(), brassEveningStyle(), handPaintedStyle()};
    return presets;
}

int artStyleCount() { return int(artStyles().size()); }

const ArtStyle& artStyle(int index) {
    const int n = artStyleCount();
    return artStyles()[size_t(((index % n) + n) % n)];
}

const ArtStyle& defaultArtStyle() { return artStyles().front(); }

int findArtStyle(const std::string& keyNameOrAlias) {
    const std::string wanted = lowercase(keyNameOrAlias);
    for (int i = 0; i < artStyleCount(); ++i) {
        const ArtStyle& s = artStyles()[size_t(i)];
        if (wanted == lowercase(s.key) || wanted == lowercase(s.name) || wanted == lowercase(s.alias)) return i;
    }
    return -1;
}

std::string validateArtStyle(const ArtStyle& s) {
    if (!hasText(s.key) || !hasText(s.name) || !hasText(s.alias) || !hasText(s.summary)) return "Schluessel, Name, Alias oder Beschreibung fehlt";
    struct Check {
        const char* field;
        bool ok;
    };
    const Check checks[] = {
        {"tonemapper", int(s.tonemapper) >= 0 && int(s.tonemapper) <= 2},
        {"exposure", within(s.exposure, 0.25f, 4.0f)},
        {"painterly", within(s.painterly, 0.0f, 1.0f)},
        {"outline", within(s.outline, 0.0f, 1.0f)},
        {"silhouetteGlow", within(s.silhouetteGlow, 0.0f, 2.0f)},
        {"glowColour", within(s.glowColour, 0.0f, 2.0f)},
        {"shafts", within(s.shafts, 0.0f, 2.0f)},
        {"bloomStrength", within(s.bloomStrength, 0.0f, 0.5f)},
        {"bloomThreshold", within(s.bloomThreshold, 0.5f, 4.0f)},
        {"bloomKnee", within(s.bloomKnee, 0.1f, s.bloomThreshold)},
        {"umberPull", within(s.umberPull, 0.0f, 1.0f)},
        {"saturation", within(s.saturation, 0.0f, 2.0f)},
        {"shadowTint", within(s.shadowTint, 0.5f, 1.5f)},
        {"highlightTint", within(s.highlightTint, 0.5f, 1.5f)},
        {"splitLow", within(s.splitLow, 0.0f, 1.0f)},
        {"splitHigh", within(s.splitHigh, s.splitLow + 0.05f, 1.0f)},
        {"lift", within(s.lift, -0.1f, 0.1f)},
        {"gamma", within(s.gamma, 0.5f, 2.0f)},
        {"gain", within(s.gain, 0.5f, 2.0f)},
        {"contrast", within(s.contrast, 0.5f, 2.0f)},
        {"vignette", within(s.vignette, 0.0f, 1.0f)},
        {"vignetteColour", within(s.vignetteColour, 0.0f, 1.0f)},
        {"vignetteInner", within(s.vignetteInner, 0.0f, 0.45f)},
        {"grain", within(s.grain, 0.0f, 0.2f)},
        {"fogDensityDay", within(s.fogDensityDay, 0.0f, 8.0f)},
        {"fogDensityNight", within(s.fogDensityNight, 0.0f, 8.0f)},
        {"fogTint", within(s.fogTint, 0.0f, 2.0f)},
        {"haze", within(s.haze, 0.0f, 6.0f)},
        {"hazeAdd", within(s.hazeAdd, 0.0f, 0.05f)},
        {"cloudCoverage", s.cloudCoverage == -1.0f || within(s.cloudCoverage, 0.0f, 1.0f)},
        {"albedoDetail", within(s.albedoDetail, 0.0f, 1.0f)},
        {"simplifyBias", within(s.simplifyBias, 0.0f, 6.0f)},
        {"normalStrength", within(s.normalStrength, 0.0f, 1.5f)},
        {"roughnessBias", within(s.roughnessBias, -0.3f, 0.3f)},
        {"ambient", within(s.ambient, 0.25f, 3.0f)},
        {"rim", within(s.rim, 0.0f, 3.0f)},
        {"rimColour", within(s.rimColour, 0.0f, 2.0f)},
        {"rimPower", within(s.rimPower, 1.0f, 8.0f)},
        {"rimFloor", within(s.rimFloor, 0.0f, 0.5f)},
        {"edgeWear", within(s.edgeWear, 0.0f, 2.0f)},
        {"facet", within(s.facet, 0.0f, 1.0f)},
        {"flatPaint", within(s.flatPaint, 0.0f, 1.0f)},
        {"lightSteps", within(s.lightSteps, 0.0f, 1.0f)},
        {"skySaturation", within(s.skySaturation, 0.0f, 2.0f)},
        {"skyHorizon", within(s.skyHorizon, 0.0f, 2.0f)},
        {"skyHorizonGlow", within(s.skyHorizonGlow, 0.0f, 1.0f)},
    };
    for (const Check& c : checks)
        if (!c.ok) return std::string(s.key) + ": " + c.field + " ausserhalb des Bereichs";
    return {};
}

bool hasToneCurve(const ArtStyle& s) {
    return !isIdentity(s.lift, 0.0f) || !isIdentity(s.gamma, 1.0f) || !isIdentity(s.gain, 1.0f) || s.contrast != 1.0f;
}

float styledFogDensity(const ArtStyle& s, float sunHeight) {
    const float day = smoothstepf(DAY_SUN_HEIGHT_START, DAY_SUN_HEIGHT_FULL, sunHeight);
    return s.fogDensityNight + (s.fogDensityDay - s.fogDensityNight) * day;
}

StyleUbo styleUniforms(const ArtStyle& s) {
    StyleUbo u{};
    u.rimColour = s.rimColour;
    u.rimPower = s.rimPower;
    u.glowColour = s.glowColour;
    u.silhouetteGlow = s.silhouetteGlow;
    u.skyHorizon = s.skyHorizon;
    u.skySaturation = s.skySaturation;
    u.shadowTint = s.shadowTint;
    u.saturation = s.saturation;
    u.highlightTint = s.highlightTint;
    u.grain = s.grain;
    u.lift = s.lift;
    u.contrast = s.contrast;
    u.gamma = s.gamma;
    u.vignette = s.vignette;
    u.gain = s.gain;
    u.vignetteInner = s.vignetteInner;
    u.vignetteColour = s.vignetteColour;
    u.umberPull = s.umberPull;
    u.facet = s.facet;
    u.flatPaint = s.flatPaint;
    u.lightSteps = s.lightSteps;
    u.paintedSky = s.paintedSky ? 1.0f : 0.0f;
    u.albedoDetail = s.albedoDetail;
    u.normalStrength = s.normalStrength;
    u.roughnessBias = s.roughnessBias;
    u.simplifyBias = s.simplifyBias;
    u.edgeWear = s.edgeWear;
    u.edgeCurvatureStart = EDGE_CURVATURE_START;
    u.edgeCurvatureFull = EDGE_CURVATURE_FULL;
    u.rimFloor = s.rimFloor;
    u.painterly = s.painterly;
    u.outline = s.outline;
    u.shafts = s.shafts;
    u.rim = s.rim;
    u.bloomStrength = s.bloomStrength;
    u.bloomThreshold = s.bloomThreshold;
    u.bloomKnee = s.bloomKnee;
    u.skyHorizonGlow = s.skyHorizonGlow;
    u.splitLow = s.splitLow;
    u.splitHigh = s.splitHigh;
    u.tonemapper = int(s.tonemapper);
    u.toneCurve = hasToneCurve(s) ? 1 : 0;
    return u;
}

}  // namespace mm
