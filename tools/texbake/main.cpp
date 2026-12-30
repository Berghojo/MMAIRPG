// mm_texbake: offline material baker. Synthesises every terrain, vegetation, character and city material at high
// resolution, builds mip chains and block-compresses them into DDS texture arrays that the client
// loads directly (no generation at startup, ~2.7x less GPU memory and bandwidth than RGBA8).
//
//   mm_texbake --out <dir> [--size 1024] [--seed 1337] [--preview]
//
// --preview additionally writes <dir>/preview/<material>_{albedo,normal,aux}.png of the top level;
// --set terrain|vegetation|character|city bakes only that set (quick iteration on recipes).
//
//   mm_texbake --rgba <in.rgba> --dds <out.dds>
//
// compresses raw layers ("MMRA" u32 size, size, layers, RGBA8 rows; e.g. tools/bake_human_skin.py) into a
// BC7 sRGB array with mips.
//
//   mm_texbake --rgba-normal <in.rgba> --dds <out.dds>
//
// compresses raw tangent-space normal layers (same container, rgb = normal * 0.5 + 0.5) into a BC5 (xy)
// array; every mip averages and renormalises the normals of the level above.
//
//   mm_texbake --scans <dir> --out <dir> [--size 2048] [--set terrain|vegetation|character|city|undercity]
//
// bakes photo-scanned layers (<dir>/<set>_<layer>.mmsc from tools/fetch_textures.py) into
// <out>/scan_<set>_{albedo,normal,aux}.dds: scanned layers replace the recipe of the same name, layers without a
// scan keep their recipe (the undercity set has no recipes and needs every layer; character scans become
// modulation layers, see game::CHARACTER_SCAN). Larger scans are box-filtered down
// to --size. <out>/scan_<set>_tiles.txt lists the real-world tile size per layer in metres (0 = recipe default).
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include "engine/core/jobs.hpp"
#include "engine/gfx/image.hpp"
#include "engine/render/texcodec.hpp"
#include "engine/render/scan_material.hpp"
#include "engine/render/texgen.hpp"
#include "game/content/materials.hpp"

namespace {

void usage() {
    std::puts("mm_texbake --out <verzeichnis> [--size <2er-Potenz, Standard 1024>] [--seed <zahl>] [--preview] [--set <name>]\n"
              "mm_texbake --rgba <rohdatei> --dds <ausgabe.dds>\n"
              "mm_texbake --rgba-normal <rohdatei> --dds <ausgabe.dds>   (Normalen -> BC5)\n"
              "mm_texbake --rgba-masks <rohdatei> --dds <ausgabe.dds>   (zwei Masken r, g -> BC5)\n"
              "mm_texbake --scans <verzeichnis> --out <verzeichnis> [--size <px>] [--set terrain|vegetation|character|city|undercity]   (Fotoscans)");
}

constexpr uint32_t MOST_LAYERS = 2048;  // every OpenGL 4.5 driver takes an array this deep

enum class RawLayers { Colour, Normals, Masks };

mm::tex::DdsTexture bakeRawLayers(RawLayers kind, const uint8_t* px, int size, int layers, mm::JobSystem& jobs) {
    if (kind == RawLayers::Normals) return mm::tex::bakeBC5NormalArray(px, size, layers, &jobs);
    if (kind == RawLayers::Masks) return mm::tex::bakeBC5MaskArray(px, size, layers, &jobs);
    return mm::tex::bakeBC7Array(px, size, layers, &jobs);
}

int convertRgba(const std::string& in, const std::string& out, RawLayers kind) {
    std::ifstream f(in, std::ios::binary);
    char magic[4] = {};
    uint32_t hdr[3] = {};
    f.read(magic, 4);
    f.read(reinterpret_cast<char*>(hdr), sizeof(hdr));
    const uint32_t size = hdr[0];
    if (!f || std::string(magic, 4) != "MMRA" || size != hdr[1] || size < 4 || size > 8192 || (size & (size - 1)) != 0 || hdr[2] == 0 ||
        hdr[2] > MOST_LAYERS) {
        std::fprintf(stderr, "Fehler: %s ist keine gueltige MMRA-Datei\n", in.c_str());
        return 1;
    }
    std::vector<uint8_t> px(size_t(size) * size * 4 * hdr[2]);
    f.read(reinterpret_cast<char*>(px.data()), std::streamsize(px.size()));
    if (!f) {
        std::fprintf(stderr, "Fehler: %s ist zu kurz\n", in.c_str());
        return 1;
    }
    mm::JobSystem jobs;
    const mm::tex::DdsTexture t = bakeRawLayers(kind, px.data(), int(size), int(hdr[2]), jobs);
    if (!mm::tex::writeDds(out + ".tmp", t)) {
        std::fprintf(stderr, "Fehler: konnte %s nicht schreiben\n", out.c_str());
        return 1;
    }
    std::filesystem::rename(out + ".tmp", out);
    std::printf("mm_texbake: %s (%u Ebenen, %u px, %d Mips, %.1f MB)\n", out.c_str(), hdr[2], size, t.mips, double(t.data.size()) / (1024.0 * 1024.0));
    return 0;
}

void writePreview(const std::string& dir, const char* name, const mm::MaterialField& f) {
    const mm::MaterialPixels p = mm::toPixels(f);
    const size_t n = size_t(f.size) * size_t(f.size);
    std::vector<uint8_t> albedo(p.albedo), normal(n * 4), aux(n * 4);
    for (size_t i = 0; i < n; ++i) {
        albedo[i * 4 + 3] = 255;  // alpha holds roughness/opacity; show colour only
        normal[i * 4] = p.normal[i * 4], normal[i * 4 + 1] = p.normal[i * 4 + 1], normal[i * 4 + 2] = 255, normal[i * 4 + 3] = 255;
        // aux: R = ao, G = height, B = roughness|opacity
        aux[i * 4] = p.normal[i * 4 + 2], aux[i * 4 + 1] = p.normal[i * 4 + 3], aux[i * 4 + 2] = p.albedo[i * 4 + 3], aux[i * 4 + 3] = 255;
    }
    const std::string base = dir + "/" + name;
    mm::writePng(base + "_albedo.png", f.size, f.size, albedo);
    mm::writePng(base + "_normal.png", f.size, f.size, normal);
    mm::writePng(base + "_aux.png", f.size, f.size, aux);
}

/** How far scans are pulled to the recipes' mean colour (0 = raw photo colours, 1 = recipe palette). */
constexpr float SCAN_PALETTE_MATCH = 0.30f;

/** Layer source of a bake: a recipe, or a scan file that replaces it. */
struct LayerSource {
    const mm::MaterialSpec* spec = nullptr;
    std::string name, scan;
};

bool bakeFields(mm::JobSystem& jobs, const std::string& out, const std::string& prefix, const std::vector<mm::MaterialField>& fields, int size,
                size_t layerCount);

template <size_t N>
std::vector<LayerSource> scanOnlyLayers(const char* const (&names)[N]) {
    std::vector<LayerSource> layers;
    for (const char* name : names) layers.push_back({nullptr, name, name});
    return layers;
}

bool bakeSet(mm::JobSystem& jobs, const std::string& out, const char* prefix, const std::vector<mm::MaterialSpec>& specs, int size,
             bool preview) {
    std::vector<mm::MaterialField> fields;
    for (const mm::MaterialSpec& s : specs) {
        fields.push_back(mm::synthesizeField(jobs, size, s));
        if (preview) writePreview(out + "/preview", s.name, fields.back());
    }
    return bakeFields(jobs, out, prefix, std::move(fields), size, specs.size());
}

std::string scanPath(const std::string& scans, const std::string& set, const LayerSource& l) {
    return scans + "/" + set + "_" + (l.scan.empty() ? l.name : l.scan) + ".mmsc";
}

int reportMissingScans(const std::string& scans, const std::string& set, const std::vector<LayerSource>& layers) {
    std::vector<std::string> missing;
    size_t scanOnly = 0;
    for (const LayerSource& l : layers) {
        if (l.spec) continue;
        ++scanOnly;
        if (const std::string path = scanPath(scans, set, l); !std::filesystem::exists(path)) missing.push_back(path);
    }
    if (scanOnly > 0 && missing.size() == scanOnly) return -1;
    for (const std::string& path : missing) std::fprintf(stderr, "Fehler: %s fehlt (der Satz %s hat keine Rezepte)\n", path.c_str(), set.c_str());
    return int(missing.size());
}

/** Scanned layers (+ recipes for the rest) -> scan_<set>_*.dds and scan_<set>_tiles.txt. Returns 0 ok, 1 error, 2 nothing to do. */
int bakeScans(mm::JobSystem& jobs, const std::string& scans, const std::string& out, const std::string& set, const std::vector<LayerSource>& layers,
              int size, bool preview) {
    if (const int missing = reportMissingScans(scans, set, layers); missing < 0) return 2;
    else if (missing > 0) return 1;
    std::vector<mm::MaterialField> fields;
    std::vector<float> tiles;
    int found = 0;
    for (const LayerSource& l : layers) {
        const std::string path = scanPath(scans, set, l);
        mm::scan::ScanLayer layer;
        std::string err;
        if (std::filesystem::exists(path)) {
            if (!mm::scan::readScanLayer(path, layer, err)) {
                std::fprintf(stderr, "Fehler: %s\n", err.c_str());
                return 1;
            }
            if (layer.size < size) {
                std::fprintf(stderr, "Fehler: %s hat %d px, gebraucht werden %d\n", path.c_str(), layer.size, size);
                return 1;
            }
            mm::MaterialField f = mm::scan::toField(layer);
            while (f.size > size) f = mm::downsampleField(jobs, f);
            if (l.spec && l.spec->modulation) {
                mm::scan::toModulation(f, mm::synthesizeField(jobs, 128, *l.spec), game::CHARACTER_SCAN.bake);
                std::printf("  %s/%s: als Modulation (Multiplikator + Rauheitsversatz)\n", set.c_str(), l.name.c_str());
            } else if (l.spec) {  // keep the world's palette: pull the scan's mean colour towards the recipe it replaces
                const std::array<float, 3> g = mm::scan::matchAlbedoMean(f, mm::synthesizeField(jobs, 128, *l.spec), SCAN_PALETTE_MATCH);
                std::printf("  %s/%s: Farbabgleich x%.2f %.2f %.2f\n", set.c_str(), l.name.c_str(), double(g[0]), double(g[1]), double(g[2]));
            }
            fields.push_back(std::move(f));
            tiles.push_back(layer.tileMetres);
            ++found;
        } else if (l.spec) {
            fields.push_back(mm::synthesizeField(jobs, size, *l.spec));
            tiles.push_back(0);
        } else {
            return 1;
        }
        if (preview) writePreview(out + "/preview", ("scan_" + set + "_" + l.name).c_str(), fields.back());
    }
    if (found == 0) return 2;
    if (!bakeFields(jobs, out, "scan_" + set, std::move(fields), size, layers.size())) return 1;
    std::ofstream t(out + "/scan_" + set + "_tiles.txt");
    for (float v : tiles) t << v << "\n";
    return t ? 0 : 1;
}

bool bakeFields(mm::JobSystem& jobs, const std::string& out, const std::string& prefix, const std::vector<mm::MaterialField>& fields, int size,
                size_t layerCount) {
    const mm::BakedMaterialArrays b = mm::bakeMaterialArrays(jobs, fields);
    const std::string base = out + "/" + prefix;
    // write to temporaries and rename, so an interrupted bake never leaves a half-written set behind
    const std::pair<const mm::tex::DdsTexture*, const char*> files[3] = {{&b.albedo, "_albedo.dds"}, {&b.normal, "_normal.dds"}, {&b.aux, "_aux.dds"}};
    for (const auto& [tex, suffix] : files)
        if (!mm::tex::writeDds(base + suffix + ".tmp", *tex)) return false;
    for (const auto& [tex, suffix] : files) std::filesystem::rename(base + suffix + ".tmp", base + suffix);
    std::printf("  %-10s %zu Ebenen, %d px, %d Mips, %.1f MB\n", prefix.c_str(), layerCount, size, b.albedo.mips,
                double(b.albedo.data.size() + b.normal.data.size() + b.aux.data.size()) / (1024.0 * 1024.0));
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    std::string out, rgbaIn, ddsOut, only, scans;
    int size = 1024;
    uint32_t seed = 1337;
    bool preview = false;
    RawLayers rawKind = RawLayers::Colour;
    for (int i = 1; i < argc; ++i) {
        const std::string k = argv[i];
        auto val = [&]() -> std::string {
            if (i + 1 >= argc) {
                usage();
                std::exit(2);
            }
            return argv[++i];
        };
        if (k == "--out") out = val();
        else if (k == "--size") size = std::atoi(val().c_str());
        else if (k == "--seed") seed = uint32_t(std::strtoul(val().c_str(), nullptr, 10));
        else if (k == "--preview") preview = true;
        else if (k == "--set") only = val();
        else if (k == "--rgba") rgbaIn = val();
        else if (k == "--rgba-normal") rgbaIn = val(), rawKind = RawLayers::Normals;
        else if (k == "--rgba-masks") rgbaIn = val(), rawKind = RawLayers::Masks;
        else if (k == "--dds") ddsOut = val();
        else if (k == "--scans") scans = val();
        else {
            usage();
            return k == "--help" || k == "-h" ? 0 : 2;
        }
    }
    if (!rgbaIn.empty() || !ddsOut.empty()) {
        if (rgbaIn.empty() || ddsOut.empty()) {
            usage();
            return 2;
        }
        return convertRgba(rgbaIn, ddsOut, rawKind);
    }
    if (out.empty() || size < 16 || size > 8192 || (size & (size - 1)) != 0) {
        usage();
        return 2;
    }
    std::error_code ec;
    std::filesystem::create_directories(preview ? out + "/preview" : out, ec);
    if (ec) {
        std::fprintf(stderr, "Fehler: %s: %s\n", out.c_str(), ec.message().c_str());
        return 1;
    }
    const auto t0 = std::chrono::steady_clock::now();
    mm::JobSystem jobs;
    std::printf("mm_texbake: %s (%u Threads)\n", out.c_str(), jobs.workerCount());
    const std::pair<const char*, std::vector<mm::MaterialSpec>> sets[] = {{"terrain", game::terrainMaterialSpecs(seed)},
                                                                           {"vegetation", game::vegetationMaterialSpecs(seed)},
                                                                           {"character", game::characterMaterialSpecs(seed)},
                                                                           {"city", game::cityMaterialSpecs(seed)}};
    if (!scans.empty()) {
        std::vector<std::pair<std::string, std::vector<LayerSource>>> scanSets;
        for (const auto& [name, specs] : sets) {
            std::vector<LayerSource> l;
            const bool city = std::string(name) == "city";  // INTEGRATION: scans named by CITY_SCAN_NAMES, recipes for the rest
            for (size_t i = 0; i < specs.size(); ++i)
                l.push_back({&specs[i], specs[i].name, city ? game::CITY_SCAN_NAMES[i] : specs[i].name});
            scanSets.emplace_back(name, std::move(l));
        }
        scanSets.emplace_back("undercity", scanOnlyLayers(game::UNDERCITY_SCAN_NAMES));
        int baked = 0;
        for (const auto& [name, layers] : scanSets) {
            if (!only.empty() && only != name) continue;
            const int r = bakeScans(jobs, scans, out, name, layers, size, preview);
            if (r == 1) return 1;
            baked += r == 0;
        }
        std::printf("  %d Scan-Saetze, fertig in %.1f s\n", baked, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
        return 0;
    }
    bool ok = true;
    for (const auto& [name, specs] : sets)
        if (only.empty() || only == name) ok = ok && bakeSet(jobs, out, name, specs, size, preview);
    if (!ok) {
        std::fprintf(stderr, "Fehler: konnte nicht nach %s schreiben\n", out.c_str());
        return 1;
    }
    std::printf("  fertig in %.1f s\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
    return 0;
}
