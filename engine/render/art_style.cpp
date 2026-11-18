#include "engine/render/art_style.hpp"

#include <cctype>

namespace mm {

namespace {

std::vector<ArtStyle> buildPresets() {
    std::vector<ArtStyle> v;

    // A: the current game. Every field keeps the default (the constants the tonemap and bloom shaders had).
    {
        ArtStyle s;
        s.key = "A";
        s.name = "Grounded";
        s.summary = "Realistisches PBR, Foto-Detail, neutrales ACES (aktueller Stand)";
        v.push_back(s);
    }

    // B: Unreal-style stylised PBR. Clean albedo in value groups, softer relief, rim light and worn edges,
    // richer colour with a warm/teal split, soft bloom. Lighting stays physical.
    {
        ArtStyle s;
        s.key = "B";
        s.name = "Stylized PBR";
        s.summary = "Saubere Materialien, Randlicht, Kantenabrieb, satte Farben, weiches Bloom";
        s.tonemapper = Tonemapper::Aces;
        s.exposure = 1.12f;
        s.lift = {0.004f, 0.008f, 0.012f};
        s.contrast = 1.1f;
        s.saturation = 1.28f;
        s.shadowTint = {0.93f, 0.99f, 1.07f};
        s.highlightTint = {1.07f, 1.0f, 0.91f};
        s.vignette = 0.3f;
        s.bloomStrength = 0.13f;
        s.bloomThreshold = 1.1f;
        s.fogDensity = 1.2f;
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
        v.push_back(s);
    }

    // C: the concept art's mood. Amber light against teal shadow, dense haze and sun shafts, glows that keep
    // their hue, high value contrast, bright brass edges, ink silhouettes and an oil-paint filter on top.
    {
        ArtStyle s;
        s.key = "C";
        s.name = "Painted Concept";
        s.summary = "Bernstein gegen Tuerkis, dichter Dunst, Lichtstrahlen, Konturen, Oelfarbfilter";
        s.tonemapper = Tonemapper::Painted;
        s.exposure = 1.05f;
        s.lift = {0.0f, 0.012f, 0.018f};
        s.gamma = {1.0f, 1.0f, 1.02f};
        s.gain = {1.06f, 1.0f, 0.9f};
        s.contrast = 1.32f;
        s.saturation = 1.22f;
        s.shadowTint = {0.8f, 1.0f, 1.1f};
        s.highlightTint = {1.18f, 1.0f, 0.76f};
        s.vignette = 0.55f;
        s.bloomStrength = 0.22f;
        s.bloomThreshold = 0.9f;
        s.fogDensity = 3.0f;
        s.fogTint = {1.1f, 0.94f, 0.8f};
        s.haze = 2.6f;
        s.shafts = 0.6f;
        s.albedoDetail = 0.45f;
        s.simplifyBias = 2.0f;
        s.normalStrength = 0.8f;
        s.roughnessBias = 0.04f;
        s.ambient = 1.0f;
        s.rim = 1.0f;
        s.rimColour = {1.0f, 0.72f, 0.42f};
        s.rimPower = 3.0f;
        s.rimFloor = 0.05f;
        s.edgeWear = 1.0f;
        s.outline = 0.45f;
        s.painterly = 1.0f;
        s.skySaturation = 1.3f;
        s.skyHorizon = {1.0f, 0.55f, 0.25f};
        s.skyHorizonGlow = 0.35f;
        v.push_back(s);
    }

    // D: B's clean stylised materials under C's light and air, without the filters: the concept's mood with
    // a crisp, readable game image (no oil smear, no ink).
    {
        ArtStyle s = v[2];
        s.key = "D";
        s.name = "Stylized Atmospheric";
        s.summary = "Stilisierte Materialien von B mit Licht und Luft von C, ohne Filter";
        s.tonemapper = Tonemapper::Painted;
        s.exposure = 1.08f;
        s.contrast = 1.2f;
        s.saturation = 1.25f;
        s.shadowTint = {0.86f, 1.0f, 1.08f};
        s.highlightTint = {1.12f, 1.0f, 0.84f};
        s.vignette = 0.42f;
        s.bloomStrength = 0.17f;
        s.bloomThreshold = 1.0f;
        s.fogDensity = 2.2f;
        s.haze = 2.0f;
        s.shafts = 0.4f;
        s.albedoDetail = 0.3f;
        s.simplifyBias = 2.5f;
        s.normalStrength = 0.6f;
        s.roughnessBias = 0.06f;
        s.ambient = 1.1f;
        s.rim = 0.85f;
        s.edgeWear = 0.9f;
        s.outline = 0.0f;
        s.painterly = 0.0f;
        s.skyHorizonGlow = 0.25f;
        v.push_back(s);
    }
    return v;
}

bool in(float v, float lo, float hi) { return v >= lo && v <= hi; }  // false for NaN
bool in3(Vec3 v, float lo, float hi) { return in(v.x, lo, hi) && in(v.y, lo, hi) && in(v.z, lo, hi); }

}  // namespace

const std::vector<ArtStyle>& artStyles() {
    static const std::vector<ArtStyle> presets = buildPresets();
    return presets;
}

const ArtStyle& artStyle(int index) {
    const int n = artStyleCount();
    return artStyles()[size_t(((index % n) + n) % n)];
}

int findArtStyle(const std::string& keyOrName) {
    auto lower = [](std::string s) {
        for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
        return s;
    };
    const std::string q = lower(keyOrName);
    for (int i = 0; i < artStyleCount(); ++i)
        if (q == lower(artStyles()[size_t(i)].key) || q == lower(artStyles()[size_t(i)].name)) return i;
    return -1;
}

std::string validateArtStyle(const ArtStyle& s) {
    struct Range {
        const char* name;
        bool ok;
    };
    const Range checks[] = {
        {"tonemapper", int(s.tonemapper) >= 0 && int(s.tonemapper) <= 2},
        {"exposure", in(s.exposure, 0.25f, 4.0f)},
        {"lift", in3(s.lift, -0.1f, 0.1f)},
        {"gamma", in3(s.gamma, 0.5f, 2.0f)},
        {"gain", in3(s.gain, 0.5f, 2.0f)},
        {"contrast", in(s.contrast, 0.5f, 2.0f)},
        {"saturation", in(s.saturation, 0.0f, 2.0f)},
        {"shadowTint", in3(s.shadowTint, 0.5f, 1.5f)},
        {"highlightTint", in3(s.highlightTint, 0.5f, 1.5f)},
        {"vignette", in(s.vignette, 0.0f, 1.0f)},
        {"bloomStrength", in(s.bloomStrength, 0.0f, 0.5f)},
        {"bloomThreshold", in(s.bloomThreshold, 0.6f, 4.0f)},  // the soft knee starts 0.5 below: must stay > 0
        {"fogDensity", in(s.fogDensity, 0.0f, 8.0f)},
        {"fogTint", in3(s.fogTint, 0.0f, 2.0f)},
        {"haze", in(s.haze, 0.0f, 6.0f)},
        {"shafts", in(s.shafts, 0.0f, 2.0f)},
        {"albedoDetail", in(s.albedoDetail, 0.0f, 1.0f)},
        {"simplifyBias", in(s.simplifyBias, 0.0f, 6.0f)},
        {"normalStrength", in(s.normalStrength, 0.0f, 1.5f)},
        {"roughnessBias", in(s.roughnessBias, -0.3f, 0.3f)},
        {"ambient", in(s.ambient, 0.25f, 3.0f)},
        {"rim", in(s.rim, 0.0f, 3.0f)},
        {"rimColour", in3(s.rimColour, 0.0f, 2.0f)},
        {"rimPower", in(s.rimPower, 1.0f, 8.0f)},
        {"rimFloor", in(s.rimFloor, 0.0f, 0.5f)},
        {"edgeWear", in(s.edgeWear, 0.0f, 2.0f)},
        {"outline", in(s.outline, 0.0f, 1.0f)},
        {"painterly", in(s.painterly, 0.0f, 1.0f)},
        {"skySaturation", in(s.skySaturation, 0.0f, 2.0f)},
        {"skyHorizon", in3(s.skyHorizon, 0.0f, 2.0f)},
        {"skyHorizonGlow", in(s.skyHorizonGlow, 0.0f, 1.0f)},
    };
    for (const Range& r : checks)
        if (!r.ok) return std::string(s.key ? s.key : "?") + ": " + r.name + " ausserhalb des Bereichs";
    if (!s.key || !*s.key || !s.name || !*s.name || !s.summary) return "Schluessel, Name oder Beschreibung fehlt";
    return {};
}

}  // namespace mm
