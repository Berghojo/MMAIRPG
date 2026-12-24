#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "engine/terrain/heightfield.hpp"
#include "game/sim/ability_composer.hpp"
#include "game/sim/training_arena.hpp"

namespace {
using namespace game;

constexpr const char* HELP =
    "mm_abilities - zeigt zusammengesetzte Faehigkeiten\n"
    "  mm_abilities                         alle Faehigkeiten und ihre Richtungen\n"
    "  mm_abilities <id> [a/b/c]            Definition, Reihenfolge der Modifikatoren, Zeitplan (Raenge je Richtung)\n"
    "  --probe                              dazu einen Durchlauf auf dem Uebungsplatz: Weg, Ausloeser, Treffer\n"
    "  --alle                               alle 64 Raenge-Kombinationen der Faehigkeit als Tabelle\n"
    "  --pruefen                            prueft die Dateien in assets/abilities\n";

struct Options {
    std::string ability;
    AbilityBuild build;
    bool probe = false, all = false, check = false;
};

bool parseBuild(const std::string& text, AbilityBuild& out) {
    int a = 0, b = 0, c = 0;
    if (std::sscanf(text.c_str(), "%d/%d/%d", &a, &b, &c) != 3) return false;
    for (const int rank : {a, b, c})
        if (rank < 0 || rank > EVOLUTION_RANKS) return false;
    out = buildOf(a, b, c);
    return true;
}

ArenaReport rehearsed(const AbilityDefinition& ability, AbilityBuild build) {
    constexpr float LONGEST_SECONDS = 20;
    const mm::Heightfield ground = levelTrainingGround();
    TrainingArena arena(ground, [](float, float, float, std::vector<mm::Collider>&) {}, ClassId(ability.classIndex), Sex::Female, {{0, 0}, 0, {}, {}});
    arena.start(ability.slot, build);
    arena.rehearse(1, LONGEST_SECONDS);
    return arena.report();
}

void listAbilities() {
    for (const auto& a : abilityLibrary().abilities) {
        std::printf("%-22s %-22s", a->id.c_str(), a->name.c_str());
        for (const EvolutionDefinition& d : a->directions) std::printf("  %s", d.name.c_str());
        std::printf("\n");
    }
}

void printProbe(const AbilityDefinition& ability, AbilityBuild build) {
    const ArenaReport report = rehearsed(ability, build);
    const SkillDef& def = abilityDef(ability.base.id, build);
    std::printf("\nUebungsplatz: %.2f m Weg, %.0f Schaden, %.0f Heilung, hoechstens %zu Geschosse und %zu Zonen\n", double(report.travelled), double(report.damage), double(report.healing),
                report.mostProjectiles, report.mostZones);
    for (int k = 0; k < def.triggerCount; ++k) {
        const AbilityTrigger& t = def.triggers[size_t(k)];
        std::printf("  %-10s -> %-10s %3d mal\n", triggerEventName(t.on), triggerEffectName(t.effect), report.triggered[size_t(k)]);
    }
    const mm::Vec3 start = report.path.empty() ? mm::Vec3{} : report.path.front();
    for (size_t k = 0; k < report.path.size(); k += 6)
        std::printf("  Weg %5.2f s: %+5.2f %+5.2f %+5.2f\n", double(float(k) / 60), double(report.path[k].x - start.x), double(report.path[k].y - start.y), double(report.path[k].z - start.z));
}

void printAbility(const AbilityDefinition& ability, AbilityBuild build, bool probe) {
    const ComposedAbility& composed = composedAbility(ability.base.id, build);
    std::printf("%s %d/%d/%d  Pruefsumme %016llx\n%s\n", ability.name.c_str(), build.rank(0), build.rank(1), build.rank(2), static_cast<unsigned long long>(abilityDigest(composed.def)),
                movementSummary(composed.def).c_str());
    for (const std::string& line : effectSummary(composed.def)) std::printf("  - %s\n", line.c_str());
    std::printf("\nModifikatoren in Reihenfolge\n");
    for (const ModifierTrace& trace : composed.trace) {
        std::printf("  %4d %-34s %-12s %-10s %-10s %s\n", trace.modifier->priority, trace.modifier->id.c_str(), categoryName(trace.modifier->category), phaseName(trace.modifier->phase),
                    overlapName(trace.modifier->overlap), rankTooltip(composed, *trace.rank).c_str());
        for (const std::string& step : trace.steps) std::printf("         %s\n", step.c_str());
    }
    std::printf("\nDefinition\n");
    for (const std::string& line : describeAbility(composed.def)) std::printf("  %s\n", line.c_str());
    if (probe) printProbe(ability, build);
}

void printAll(const AbilityDefinition& ability) {
    std::printf("Raenge  Abkl.  Aether  Weg    Dauer  Etappen  Ausloeser  Schaden  Heilung  Geschosse  Zonen\n");
    for (int code = 0; code < EVOLUTION_BUILDS; ++code) {
        const AbilityBuild build{uint8_t(code)};
        const SkillDef& def = abilityDef(ability.base.id, build);
        const ArenaReport r = rehearsed(ability, build);
        std::printf("%d/%d/%d   %5.1f  %6.0f  %5.1f  %5.2f  %7d  %9d  %7.0f  %7.0f  %9zu  %5zu\n", build.rank(0), build.rank(1), build.rank(2), double(def.cooldown), double(def.cost),
                    double(totalDistance(def)), double(def.length), def.stageCount, def.triggerCount, double(r.damage), double(r.healing), r.mostProjectiles, r.mostZones);
    }
}

int checkFiles() {
    std::vector<std::string> problems = compositionProblems(abilityLibrary());
    for (const std::string& p : problems) std::printf("%s\n", p.c_str());
    std::printf("%zu Faehigkeiten, %zu Probleme, Pruefsumme %016llx\n", abilityLibrary().abilities.size(), problems.size(), static_cast<unsigned long long>(abilityLibrary().fingerprint));
    return problems.empty() ? 0 : 1;
}
}  // namespace

int main(int argc, char** argv) {
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string word = argv[i];
        if (word == "--probe") options.probe = true;
        else if (word == "--alle") options.all = true;
        else if (word == "--pruefen") options.check = true;
        else if (options.ability.empty() && word[0] != '-') options.ability = word;
        else if (!parseBuild(word, options.build)) {
            std::fputs(HELP, stderr);
            return 2;
        }
    }
    if (options.check) return checkFiles();
    if (options.ability.empty()) {
        listAbilities();
        return 0;
    }
    const AbilityDefinition* ability = abilityLibrary().find(options.ability);
    if (!ability) {
        std::fprintf(stderr, "Unbekannte Faehigkeit: %s\n", options.ability.c_str());
        return 2;
    }
    if (options.all) printAll(*ability);
    else printAbility(*ability, options.build, options.probe);
    return 0;
}
