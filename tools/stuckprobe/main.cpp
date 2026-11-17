// mm_stuckprobe: headless stuck diagnostic (no GPU). Runs the steam city's townsfolk and the hostiles of the
// open world and the Undercity for a few simulated minutes and lists everyone who wanted to move but stayed
// within a metre of one spot for longer than the threshold, with position, goal and reason.
//
//   mm_stuckprobe [--scenario all|stadt-tag|stadt-abend|stadt-kampf|mauer-jagd|dungeon-leine]
//                 [--seed 1337] [--npcs 260] [--seconds 180] [--threshold 8] [--list 20]
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "engine/core/jobs.hpp"
#include "game/sim/stuck_probe.hpp"

int main(int argc, char** argv) {
    game::StuckProbeConfig base;
    std::string which = "all";
    int list = 20;
    for (int i = 1; i < argc; ++i) {
        const std::string k = argv[i];
        auto val = [&]() -> const char* {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "%s braucht einen Wert\n", k.c_str());
                std::exit(2);
            }
            return argv[++i];
        };
        if (k == "--scenario") which = val();
        else if (k == "--seed") base.seed = uint32_t(std::strtoul(val(), nullptr, 10));
        else if (k == "--npcs") base.npcs = std::atoi(val());
        else if (k == "--seconds") base.seconds = float(std::atof(val()));
        else if (k == "--threshold") base.threshold = float(std::atof(val()));
        else if (k == "--list") list = std::atoi(val());
        else if (k == "--trace") base.trace = std::atoi(val());
        else {
            std::fprintf(stderr, "mm_stuckprobe [--scenario all|stadt-tag|stadt-abend|stadt-kampf|mauer-jagd|dungeon-leine] [--seed n]\n"
                                 "              [--npcs n] [--seconds s] [--threshold s] [--list n]\n");
            return k == "-h" || k == "--help" ? 0 : 2;
        }
    }
    mm::JobSystem jobs;
    int total = 0;
    bool any = false;
    for (int s = 0; s < int(game::StuckScenario::Count); ++s) {
        game::StuckProbeConfig cfg = base;
        cfg.scenario = game::StuckScenario(s);
        if (which != "all" && which != game::stuckScenarioName(cfg.scenario)) continue;
        any = true;
        const game::StuckReport r = game::runStuckProbe(cfg, &jobs);
        std::printf("== %s (Seed %u, %.0f s, Schwelle %.0f s): %d beobachtet | NPCs: %d festgesteckt (%d Episoden, %.0f s) | "
                    "Gegner: %d (%d Episoden, %.0f s) | NPC-Tick %.3f ms\n",
                    game::stuckScenarioName(cfg.scenario), cfg.seed, double(cfg.seconds), double(cfg.threshold), r.watched, r.npcActors,
                    r.npcEpisodes, double(r.npcSeconds), r.hostileActors, r.hostileEpisodes, double(r.hostileSeconds), r.msPerTick);
        std::printf("   Gruende:");
        for (int k = 0; k < int(game::StuckReason::Count); ++k)
            if (r.byReason[size_t(k)]) std::printf(" %s %d,", game::stuckReasonName(game::StuckReason(k)), r.byReason[size_t(k)]);
        std::printf("\n   Entklemmen (Stufe 1-5: seitlich, andere Seite, neuer Weg, neues Ziel, Schubs):");
        for (int k = 1; k < 6; ++k) std::printf(" %d", r.unstickStages[size_t(k)]);
        std::printf("\n");
        int shown = 0;
        for (const game::StuckCase& c : r.cases) {
            if (shown++ >= list) break;
            std::printf("   %s #%d %-28s bei (%.1f, %.1f) Ziel (%.1f, %.1f) %5.1f s  %s  LOD %d\n", c.npc ? "NPC" : "Gegner", c.id, c.what.c_str(),
                        double(c.pos.x), double(c.pos.y), double(c.goal.x), double(c.goal.y), double(c.seconds), game::stuckReasonName(c.reason), c.lod);
        }
        total += r.npcEpisodes + r.hostileEpisodes;
    }
    if (!any) {
        std::fprintf(stderr, "unbekanntes Szenario: %s\n", which.c_str());
        return 2;
    }
    std::printf("Summe: %d Episoden\n", total);
    return 0;
}
