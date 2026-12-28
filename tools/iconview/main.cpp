// mm_icons: writes the painted ability icons (assets/abilities/icons.png in the frame of game/content/skill_icons.*) as PNG for review, without a GPU.
//
//   mm_icons [--cell <px>] [--flat] --out <file.png>
//
// --flat composites the icons over the HUD's dark panel colour (easier to judge than straight alpha).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "engine/gfx/image.hpp"
#include "game/content/skill_icons.hpp"

int main(int argc, char** argv) {
    int cell = 64;
    bool flat = false;
    std::string out;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--cell") && i + 1 < argc) cell = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--flat")) flat = true;
        else if (!std::strcmp(argv[i], "--out") && i + 1 < argc) out = argv[++i];
        else {
            std::fprintf(stderr, "Aufruf: mm_icons [--cell <px>] [--flat] --out <datei.png>\n");
            return 2;
        }
    }
    if (out.empty()) {
        std::fprintf(stderr, "Aufruf: mm_icons [--cell <px>] [--flat] --out <datei.png>\n");
        return 2;
    }
    game::IconAtlas a = game::buildSkillIcons(cell);
    if (flat)
        for (size_t i = 0; i + 3 < a.rgba.size(); i += 4) {
            const int al = a.rgba[i + 3];
            const int bg[3] = {22, 20, 26};
            for (int k = 0; k < 3; ++k) a.rgba[i + size_t(k)] = uint8_t((a.rgba[i + size_t(k)] * al + bg[k] * (255 - al)) / 255);
            a.rgba[i + 3] = 255;
        }
    if (!mm::writePng(out, a.width(), a.height(), a.rgba)) {
        std::fprintf(stderr, "Schreiben fehlgeschlagen: %s\n", out.c_str());
        return 1;
    }
    std::printf("%s: %d x %d (%d Symbole a %d px)\n", out.c_str(), a.width(), a.height(), a.cols * a.rows, a.cell);
    return 0;
}
