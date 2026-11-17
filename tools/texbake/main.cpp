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
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include "engine/core/jobs.hpp"
#include "engine/gfx/image.hpp"
#include "engine/render/texcodec.hpp"
#include "engine/render/texgen.hpp"
#include "game/content/materials.hpp"

namespace {

void usage() {
    std::puts("mm_texbake --out <verzeichnis> [--size <2er-Potenz, Standard 1024>] [--seed <zahl>] [--preview] [--set <name>]\n"
              "mm_texbake --rgba <rohdatei> --dds <ausgabe.dds>\n"
              "mm_texbake --rgba-normal <rohdatei> --dds <ausgabe.dds>   (Normalen -> BC5)");
}

int convertRgba(const std::string& in, const std::string& out, bool normals) {
    std::ifstream f(in, std::ios::binary);
    char magic[4] = {};
    uint32_t hdr[3] = {};
    f.read(magic, 4);
    f.read(reinterpret_cast<char*>(hdr), sizeof(hdr));
    const uint32_t size = hdr[0];
    if (!f || std::string(magic, 4) != "MMRA" || size != hdr[1] || size < 4 || size > 8192 || (size & (size - 1)) != 0 || hdr[2] == 0 ||
        hdr[2] > 64) {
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
    const mm::tex::DdsTexture t = normals ? mm::tex::bakeBC5NormalArray(px.data(), int(size), int(hdr[2]), &jobs)
                                           : mm::tex::bakeBC7Array(px.data(), int(size), int(hdr[2]), &jobs);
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

bool bakeSet(mm::JobSystem& jobs, const std::string& out, const char* prefix, const std::vector<mm::MaterialSpec>& specs, int size,
             bool preview) {
    std::vector<mm::MaterialField> fields;
    for (const mm::MaterialSpec& s : specs) {
        fields.push_back(mm::synthesizeField(jobs, size, s));
        if (preview) writePreview(out + "/preview", s.name, fields.back());
    }
    const mm::BakedMaterialArrays b = mm::bakeMaterialArrays(jobs, fields);
    const std::string base = out + "/" + prefix;
    // write to temporaries and rename, so an interrupted bake never leaves a half-written set behind
    const std::pair<const mm::tex::DdsTexture*, const char*> files[3] = {{&b.albedo, "_albedo.dds"}, {&b.normal, "_normal.dds"}, {&b.aux, "_aux.dds"}};
    for (const auto& [tex, suffix] : files)
        if (!mm::tex::writeDds(base + suffix + ".tmp", *tex)) return false;
    for (const auto& [tex, suffix] : files) std::filesystem::rename(base + suffix + ".tmp", base + suffix);
    std::printf("  %-10s %zu Ebenen, %d px, %d Mips, %.1f MB\n", prefix, specs.size(), size, b.albedo.mips,
                double(b.albedo.data.size() + b.normal.data.size() + b.aux.data.size()) / (1024.0 * 1024.0));
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    std::string out, rgbaIn, ddsOut, only;
    int size = 1024;
    uint32_t seed = 1337;
    bool preview = false, normals = false;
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
        else if (k == "--rgba-normal") rgbaIn = val(), normals = true;
        else if (k == "--dds") ddsOut = val();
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
        return convertRgba(rgbaIn, ddsOut, normals);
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
