#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <string>

#include "engine/core/rng.hpp"
#include "engine/gfx/image.hpp"
#include "engine/platform/window.hpp"
#include "game/game.hpp"

namespace {

struct Args {
    game::GameOptions game;
    int width = 1280, height = 720;
    std::string screenshot;
    int frames = 120;
    bool hasTeleport = false;
    int tx = 0, ty = 0;
    double timeOfDay = -1;
    bool noHud = false;
    bool hasCamera = false;
    float yaw = 0, distance = 15;
    bool vsync = true;
};

void usage() {
    std::puts(
        "mmairpg [optionen]\n"
        "  --seed <zahl|text>     Weltseed (Standard 1337)\n"
        "  --name <name>          Spielername\n"
        "  --size <B>x<H>         Fenstergroesse (Standard 1280x720)\n"
        "  --camera <yaw>,<dist>  Kamerawinkel (Grad) und Abstand\n"
        "  --no-vsync             VSync aus (Benchmark)\n"
        "Headless / Tests:\n"
        "  --screenshot <datei>   unsichtbar rendern, PNG speichern, beenden\n"
        "  --frames <n>           Frames vor dem Screenshot (Standard 120)\n"
        "  --teleport <x>,<y>     Spieler an Tile-Position setzen\n"
        "  --time <0..1>          Tageszeit (0 Mitternacht, 0.5 Mittag)\n"
        "  --no-hud               HUD ausblenden");
}

Args parse(int argc, char** argv) {
    Args a;
    a.game.name = "Held" + std::to_string(100 + std::rand() % 900);
    for (int i = 1; i < argc; ++i) {
        const std::string k = argv[i];
        auto val = [&]() -> std::string {
            if (i + 1 >= argc) {
                usage();
                std::exit(2);
            }
            return argv[++i];
        };
        if (k == "--seed") {
            const std::string v = val();
            char* end = nullptr;
            const unsigned long n = std::strtoul(v.c_str(), &end, 10);
            a.game.seed = (end && *end == 0) ? uint32_t(n) : mm::hashString(v);
        } else if (k == "--name") a.game.name = val();
        else if (k == "--size") std::sscanf(val().c_str(), "%dx%d", &a.width, &a.height);
        else if (k == "--camera") a.hasCamera = std::sscanf(val().c_str(), "%f,%f", &a.yaw, &a.distance) == 2;
        else if (k == "--screenshot") a.screenshot = val();
        else if (k == "--frames") a.frames = std::atoi(val().c_str());
        else if (k == "--teleport") a.hasTeleport = std::sscanf(val().c_str(), "%d,%d", &a.tx, &a.ty) == 2;
        else if (k == "--time") a.timeOfDay = std::atof(val().c_str());
        else if (k == "--no-hud") a.noHud = true;
        else if (k == "--no-vsync") a.vsync = false;
        else {
            usage();
            std::exit(k == "--help" || k == "-h" ? 0 : 2);
        }
    }
    return a;
}

}  // namespace

int main(int argc, char** argv) {
    const Args args = parse(argc, argv);
    const bool headless = !args.screenshot.empty();
    try {
        mm::Window window({args.width, args.height, "MMAIRPG", !headless, args.vsync && !headless});
        std::printf("OpenGL: %s\n", window.glInfo().c_str());
        game::Game game(window, args.game);
        if (args.hasTeleport) game.teleport(args.tx, args.ty);
        if (args.timeOfDay >= 0) game.setTimeOfDay(args.timeOfDay);
        if (args.noHud) game.hud().visible = false;
        if (args.hasCamera) game.setCamera(args.yaw, args.distance);

        constexpr double STEP = 1.0 / 60;
        if (headless) {
            // deterministic fixed-step run, then read back the final frame
            double renderMs = 0;
            for (int f = 0; f < args.frames; ++f) {
                window.pollEvents();
                game.update(STEP);
                const auto t0 = std::chrono::steady_clock::now();
                game.render(STEP);
                renderMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
                if (f + 1 < args.frames) window.swap();
            }
            int w, h;
            const auto px = window.readPixels(w, h);
            if (!mm::writePng(args.screenshot, w, h, px)) throw std::runtime_error("PNG konnte nicht geschrieben werden");
            std::printf("Screenshot %s (%dx%d), CPU+GPU-Submit im Mittel %.2f ms/Frame\n", args.screenshot.c_str(), w, h, renderMs / args.frames);
            return 0;
        }

        double last = window.time(), acc = 0;
        while (!window.shouldClose()) {
            window.pollEvents();
            const double now = window.time();
            double dt = std::min(0.25, now - last);
            last = now;
            acc += dt;
            for (int steps = 0; acc >= STEP && steps < 8; ++steps) {
                game.update(STEP);
                acc -= STEP;
            }
            game.render(dt);
            window.swap();
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Fehler: %s\n", e.what());
        return 1;
    }
    return 0;
}
