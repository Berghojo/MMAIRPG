#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "engine/core/rng.hpp"
#include "engine/render/art_style.hpp"
#include "engine/gfx/image.hpp"
#include "engine/platform/failure_report.hpp"
#include "engine/platform/window.hpp"
#include "game/content/relic_looks.hpp"
#include "game/game.hpp"
#include "game/sim/hero_stats.hpp"

namespace {

struct Args {
    game::GameOptions game;
    int width = 1600, height = 900;
    std::string screenshot, frameLog;
    int frames = 60;
    int sequenceStep = 1;
    int stepsPerFrame = 1;
    game::MapId titanOf = game::MapId::Count;
    int sequence = 0;    // also save the last n frames as <stem>_NN.png (frame-to-frame stability checks)
    float orbit = 0;     // camera yaw change per frame in degrees (with --camera)
    bool hasTeleport = false;
    float tx = 0, tz = 0;
    float hours = -1;
    bool hasCamera = false;
    float yaw = 0, pitch = 15, dist = 4.6f;
    bool hasFlyCam = false;
    float flyDx = 0, flyAlt = 50, flyDz = 0, flyYaw = 0, flyPitch = -10, flyFov = 65;
    bool noHud = false, vsync = true, debugGl = false, profiler = false, fullscreen = false;
    std::string simulate;
    bool takeTurns = false, clearView = true;
    std::string enemy;
    std::string enemyMotion;
    std::string event, trace;
    float enemySeconds = -1;
    float warmUpSeconds = 0;
    bool visitPatrol = false;
    int allyReadiness = -1;
    bool selfPlay = false, fightInFlight = false;
    int raidBoss = -1;
    std::string ui;
    std::vector<game::ArmourChoice> armour;
    int showcase = -1;
    std::string assets;
    std::string dumpShaders;
    int travelLift = -1;
    std::optional<game::MapId> journey;
    int insideBuilding = -1;
    int upstairsBuilding = -1;
    std::string savePath;
    std::string districtPhase;
    float worldTempo = 1;
    float ruin = -1, smash = 0;
    bool rehearse = false, titanAlone = false;
    float rehearseYaw = 35, rehearseMetres = 200, rehearseRise = 0.06f;
    std::string rehearseStrike, rehearseMovement;
    bool noSave = false;
};

/** Baked textures: --assets, else next to the executable, else the build tree that produced it. */
std::string findAssets(const std::string& explicitDir, const char* argv0) {
    namespace fs = std::filesystem;
    std::error_code ec;
    if (!explicitDir.empty()) return explicitDir;
    const fs::path beside = fs::path(argv0).parent_path() / "assets" / "textures";
    if (fs::exists(beside / "terrain_albedo.dds", ec)) return beside.string();
#ifdef MM_ASSET_DIR
    if (fs::exists(fs::path(MM_ASSET_DIR) / "terrain_albedo.dds", ec)) return MM_ASSET_DIR;
#endif
    return {};
}

void usage() {
    std::puts(
        "mmairpg [optionen]\n"
        "  --seed <zahl|text>        Weltseed\n"
        "  --name <name>             Spielername\n"
        "  --spielstand <datei>      Fortschritt dort laden und speichern (Standard: Benutzerdatenordner)\n"
        "  --ohne-speichern          Fortschritt weder laden noch speichern\n"
        "  --class <klasse>          bollwerk|feldscher|klinge|schuetze|ronin (Standard klinge)\n"
        "  --geschlecht <m|w>        Geschlecht der Klassenfigur (Standard: Schuetze, Bollwerk m; Feldscher, Klinge w)\n"
        "  --figuren-lod <a,b>       Figuren-LOD nach Bildhoehe: LOD0 ab a px, LOD1 ab b px, darunter Proxy (Standard 320,55)\n"
        "  --figuren-budget <a,b,c>  Dreiecke je Figur in LOD0, LOD1, Proxy inkl. Waffen (Standard 420000,24000,2700)\n"
        "  --bots <0..9>             Bots in der Gruppe (Standard 0; --simulate: volle Gruppe)\n"
        "  --party-size <1..10>      Gruppengroesse inklusive Spieler, Rest Bots (Standard 1)\n"
        "  --stufe <1..60>           Mindeststufe beim Start (Standard 60, --simulate: 1); hebt auch den Spielstand an\n"
        "  --size <B>x<H>            Fenstergroesse (Standard 1600x900)\n"
        "  --fullscreen              Vollbild auf dem Hauptmonitor (im Spiel: F11)\n"
        "  --no-vsync                VSync aus (Benchmark)\n"
        "  --gl-debug                OpenGL-Debug-Ausgabe\n"
        "  --assets <verzeichnis>    gebackene Texturen (Standard: neben der Programmdatei)\n"
        "  --quality <stufe>         potato|low|medium|high|ultra (Standard high; potato/low fuer iGPUs)\n"
        "  --tex-budget <MB>         VRAM fuer Materialtexturen (Standard je Stufe; zu wenig -> kleinere Mips)\n"
        "  --lights-demo [anzahl]    Gaslaternen (Standard 48) und Dampfschlote um den Startpunkt (Test)\n"
        "  --no-audio                ohne Ton starten\n"
        "  --ohne-musik              Klaenge ja, Musik nein\n"
        "  --volume <0..1>           Lautstaerke (Standard 0.8; L stumm, +/- im Spiel)\n"
        "Headless / Tests / Benchmarks:\n"
        "  --screenshot <datei>      unsichtbar rendern, PNG speichern, beenden\n"
        "  --frames <n>              Frames vor dem Screenshot\n"
        "  --sequence <n>[,<m>]      zusaetzlich die letzten n Bilder als <name>_NN.png speichern, nur jedes m-te\n"
        "  --orbit <grad>            Kamera dreht sich pro Frame um <grad> (mit --camera)\n"
        "  --teleport <x>,<z>        Spielerposition\n"
        "  --map <bezirk>            Startbezirk (innenstadt|industriebezirk|hafenviertel|dietiefe|wissenschaftsbezirk|aussenbezirk)\n"
        "  --travel [index]          Aufzugfahrt am Bezirksaufzug ausloesen\n"
        "  --inside [index]          Spieler in begehbares Gebaeude setzen\n"
        "  --walker <sekunden>       Dampflaeufer auf diese Zeit setzen (Screenshots)\n"
        "  --time <stunden>          Tageszeit 0..24\n"
        "  --camera <yaw>,<pitch>,<abstand>\n"
        "  --flycam <dx>,<h>,<dz>,<yaw>,<pitch>[,<fov>]  Freie Flugkamera relativ zur Bezirksmitte\n"
        "  --dump-shaders <verz.>    alle Shader bauen, Quelltexte nach <verz.> schreiben, beenden (tools/check.sh --static)\n"
        "  --profile                 Profiler-Overlay einblenden und Zeiten ausgeben\n"
        "  --bildzeiten <datei>      zu jedem Bild Zeiten und laufende Faehigkeit mitschreiben (mit --screenshot)\n"
        "  --simulate <combat|dungeon|boss|town|gegner|abwurf|arena|arena-held|arena-titan|arena-angriffe>  Kampfdemo / Instanz / Bosskampf / Angriff auf dem Marktplatz\n"
        "                            abwurf = der Held faellt ueber dem naechsten Abwurfpunkt vom Himmel\n"
        "                            gegner = Kampf gegen den mit --gegner genannten Gegner\n"
        "  --gegner <id|fraktion|all>  Gegner ansehen (assets/enemies/*.json, mit --camera), z. B. scrap_baron\n"
        "  --gegner-animation <name>[,<sekunde>]  idle, walk, run, hit, death, streifen, todesstreifen, alert, spawn oder eine Faehigkeit des Gegners;\n"
        "                            alle = jede Bewegung nebeneinander, ohne Sekunde laeuft sie ab;\n"
        "                            streifen = jede Bewegung nacheinander, neun Augenblicke nebeneinander\n"
        "  --ereignisspur <art>      Was ein Ereignis hinterlaesst, neben den Helden legen (fest, feuer, lager, sporen ...)\n"
        "  --ereignis <id>           Ereignis (assets/events/*.json) am naechsten Ort starten und dorthin gehen\n"
        "  --verbuendete <0..3>      Verbuendete des Bezirks rufen, wie sie bei dieser Bereitschaft kaemen\n"
        "  --verbuendete-handeln     mit --showcase verbuendete: jede Figur zeigt ihre dritte Faehigkeit\n"
        "  --linse <element>         Haelt die Linse und die Aura dieses Elements fest (blitz, eis, feuer, wasser, ...)\n"
        "  --selbstkampf             Der Held kaempft allein und kann nicht fallen\n"
        "  --luftkampf               Wie --selbstkampf, aber im Flug\n"
        "  --bezirksphase <phase>    Bezirk in diese Phase setzen: normal|escalation|encounter|aftermath|reconstruction|restored\n"
        "  --wetter <art>            Wetter festhalten: klar|regen|nebel\n"
        "  --ladebild <png>          Ladebildschirm bei halbem Balken speichern\n"
        "  --reise <bezirk>          Gleich nach dem Start in einen anderen Bezirk reisen\n"
        "  --weltzeit <x>            Zeitraffer fuer den Lauf der Bezirke (1 = Echtzeit)\n"
        "  --zerschlagen <Meter>     Strasseninventar im Umkreis zerschlagen; Stadtbewohner flicken es\n"
        "  --titanprobe <grad>[,<meter>[,<hoehe 0..1>]]  Titan spielt alle Angriffe nacheinander, Kamera so weit um ihn gedreht (mit --bezirksphase encounter)\n"
        "  --titanbewegung <name>  mit --titanprobe: nur diese Bewegung (ruhe, gang, wut, tod, sieg ...) oder haltung = alle ausser den Angriffen\n"
        "  --titanbild               mit --titanprobe: der Titan allein vor einfarbigem Hintergrund\n"
        "  --titanschlag <angriff|alle>  mit --titanprobe: echte Angriffe mit Effekten und Warnflaechen statt der Bewegungen allein\n"
        "  --zerstoerung <0..1>      Bauwerke des Bezirks so weit beschaedigen (Vorschau)\n"
        "  --titan <bezirk>          mit --simulate arena-titan: der Titan dieses Bezirks statt des eigenen\n"
        "  --zeitraffer <n>          mit --screenshot: n Schritte der Simulation je Bild\n"
        "  --vorlauf <sekunden>      vor dem ersten Bild so lange nur simulieren\n"
        "  --streife                 nach dem Vorlauf hinter die naechste umherziehende Gegnergruppe stellen\n"
        "  --abwechselnd             Testarena: nur wenige Gegner greifen gleichzeitig an\n"
        "  --alle-effekte            Kaempfe mit allen Zahlen, Namen und vollen Effekten zeigen statt uebersichtlich\n"
        "  --ohne-kopfbedeckung      den eigenen Helden ohne Hut, Helm, Kapuze oder Maske zeigen\n"
        "  --raid-boss <0..2>        Ziel-Raidboss bei --simulate boss (0 Kernwaechter, 1 Dampfladung, 2 Geistermaschine)\n"
        "  --ui <menu|steuerung|klassen|gruppe|karte[,<markierungen>]|welt|held|farben|aussehen[,...]|entwicklung[,<1-5>[,<x>,<y>[,<zoom>[,<Knoten>]]]]|legenden[,<0-5>]>  Menue / Fenster geoeffnet zeigen (Screenshots der Oberflaeche)\n"
        "                            aussehen: dahinter Rasse (human|elf|dwarf|ratfolk|automaton), Ids aus assets/appearance,\n"
        "                            kopf (Nahansicht), hut (Kopfbedeckung zeigen), feld<n> (Zeile n oeffnen), wahl<n> (Wert n waehlen), z. B. aussehen,ratfolk,kopf\n"
        "  --entwicklung <a>/<b>/<c>  Raenge je Pfad (0-3) oder voll; fuer --faehigkeit, --bildfolge, --ui entwicklung, --simulate arena\n"
        "  --anlegen <platz>:<item>[:<kanal>:<farbe>]  Ruestung des Spielers tauschen (Platz 0-5 oder Name, Item 0 = leer, Kanal 0-3, Farbe 0 = Standard; mehrfach)\n"
        "  --npcs <n>                Stadtbewohner (Standard 500, 0 = keine)\n"
        "  --showcase <all|klassen|zivil|verbuendete|0..15>  Figurentypen ansehen (mit --camera; 0-9 die zehn Klassenfiguren, 10 Schrotthund,\n"
        "                           12 Boss, 13/14 Unterstadt-Gegner, 15 Grundfigur; klassen = alle zehn mit gezogener Waffe)\n"
        "  --kunststil <A..F>        Bildstil (im Spiel F4 schaltet weiter): A Grounded, B Stylized PBR,\n"
        "                            C Konzept (Malfilter, Konturen, Messing-Grading), D Stylized Atmospheric,\n"
        "                            E Cyberpunk Overdrive, F Aetherhaven (Standard: goldenes Licht, violette Schatten)\n"
        "  --style <standard|konzept> wie --kunststil A bzw. C\n"
        "  --look <hex|name>         Aussehen der Grundfigur (15): Hex-Code oder {mensch,elf,zwerg}-{w,m}, ratte, ratte-w, automat, automat-w\n"
        "                            (nackt); dahinter beliebig /FRISUR, /BART, /<Gesicht|Frisur|Bart|Kopf aus assets/appearance>,\n"
        "                            /bartfarbe=<n>, /haarfarbe=<n>, /haut=<n>\n"
        "  --zivil-tempo <m/s>       Zivilisten bei --showcase zivil gehen oder laufen auf der Stelle\n"
        "  --zivil <ab>[,<zahl>]     Zivilisten des Startbezirks bei --showcase zivil ab dieser Saat (oder 'benannt')\n"
        "  --lage <lage>             Weltlage festhalten: normal|awakening|encounter|aftermath|reconstruction|restored\n"
        "  --gezogen                 Figuren der Schau halten ihre Waffen in der Hand\n"
        "  --volk <name>             Klassenfiguren als dieses Volk (Namen wie bei --look), in ihrer Ausruestung\n"
        "  --ohne-figur              Showcase-Kamera ohne Figur (Hintergrund fuer tools/concept_compare.sh)\n"
        "  --belichtung <x>          feste Belichtung statt Augenanpassung (vergleichbare Bilder), 0 = automatisch\n"
        "  --licht <spieltest|voll>  Spieltest-Licht (Standard): nur Umgebungslicht und Albedo, ohne Sonne, Schatten, SSAO,\n"
        "                            Reflexionen, Gaslicht, Dunst und Bloom; voll = komplette Beleuchtung (im Spiel F12)\n"
        "  --studio                  neutrales Fotostudio: einfarbiger Hintergrund, festes Licht von der Kamera aus, ohne Gelaende,\n"
        "                            Stadt, Wasser, Nebel und Effekte (Figurenvergleich, tools/concept_compare.sh)\n"
        "  --glb-figuren             alte generierte glb-Figuren statt des modellierten Koerpers mit Blender-Ruestung\n"
        "  --miene <name>            haelt alle Gesichter: ruhig, blinzeln, laecheln, zorn, schmerz, reden, blick\n"
        "  --turnaround              Showcase-Figuren in der Pose der Konzeptblaetter: Arme ausgestreckt, ohne Waffen\n"
        "  --armwinkel <grad>        Turnaround-Pose: Arme so weit vom Koerper abgespreizt (Standard 43, T-Pose 90)\n"
        "  --beinwinkel <grad>       Turnaround-Pose: Beine so weit gespreizt (Standard 2.9)\n"
        "  --armvor <grad>           Turnaround-Pose: abgespreizte Arme so weit nach vorn geschwenkt (Standard 0)\n"
        "  --ellbogen <grad>         Turnaround-Pose: Ellbogen so weit gebeugt (Standard 0)\n"
        "  --neigung <grad>          Turnaround-Pose: ganze Figur um die Huefte nach vorn geneigt (Standard 0)\n"
        "  --schulter <grad>         Turnaround-Pose: Schultern so weit hochgezogen, Armwinkel bleibt (Standard 0)\n"
        "  --set <name>              Klassenruestung: messing|kupfer|koenigsgold|nachtstahl|rubinglut|herzbrecher\n"
        "  --atem <0-3>              Ronin beginnt mit so viel Atem, Bollwerk mit so viel Druck\n"
        "  --buffs <liste>           Werte neben der Leiste mit Buffs ansehen: kraft,dampf,tempo,heilung,schild,fluch oder alle\n"
        "  --beute <name>            Zum Ausprobieren: Start mit dem ganzen legendaeren Aussehen einer Boss-Sammlung\n"
        "  --legendaer <name>[,0..2] Boss-Sammlung: erzbischof|schmiedefuerst|admiral|schrottbaron|uhrwerkmonarch|hueter|reaktorkoloss|finsternis, mit Zier\n"
        "  --nackt                   Showcase-Figuren ohne Ausruestung (Koerpervergleich mit den Konzeptblaettern)\n"
        "  --faehigkeit <1..5>[,<s>] Showcase-Klassenfiguren mitten in ihrer Faehigkeit (Taste 1..5), <s> Sekunden nach dem\n"
        "                            Tastendruck (Standard: der Ausloesemoment)\n"
        "  --bildfolge               Die --showcase-Figur in allen fuenf Faehigkeiten, je vier Phasen (mit --studio)\n"
        "  --effekte voll|ruhig|aus  Uebersteigerte Kampfeffekte des eigenen Helden (Standard voll; ruhig ohne Blitzbilder)\n"
        "  --wuchtbild tempo|sammeln|stille  Tempolinien, Dunkel vor dem Schlag oder Stillstand festhalten (fuer Bildschirmfotos)\n"
        "  --faehigkeiten-debug      Wege, Trefferflaechen, Wirkradien und Zeitmarken laufender Faehigkeiten anzeigen\n"
        "  --no-hud");
}

std::filesystem::path savePathFor(const Args& args, bool headless) {
    if (args.noSave || args.game.studio) return {};
    if (!args.savePath.empty()) return args.savePath;
    const bool trial = headless || args.showcase >= 0 || !args.simulate.empty() || !args.enemy.empty() || !args.armour.empty();
    return trial ? std::filesystem::path() : game::defaultSavePath();
}

game::FacePose heldFace(const std::string& name) {
    if (name == "blinzeln") return {.blink = 1};
    if (name == "laecheln") return {.squint = 0.2f, .smile = 1, .browRaise = 0.3f};
    if (name == "zorn") return {.squint = 0.4f, .frown = 1};
    if (name == "schmerz") return {.squint = 0.95f, .jaw = 0.4f, .frown = 1};
    if (name == "reden") return {.jaw = 0.8f, .browRaise = 0.4f};
    if (name == "blick") return {.gazeYaw = 0.3f, .gazePitch = 0.1f};
    if (name != "ruhig") std::fprintf(stderr, "unbekannte Miene %s, nehme ruhig\n", name.c_str());
    return {};
}

Args parse(int argc, char** argv) {
    Args a;
    bool sexGiven = false;
    bool mapGiven = false;
    bool partyGiven = false, levelGiven = false;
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
        else if (k == "--spielstand") a.savePath = val();
        else if (k == "--ohne-speichern") a.noSave = true;
        else if (k == "--class") {
            const std::string v = val();
            if (!game::parseClass(v, a.game.playerClass)) {
                std::fprintf(stderr, "Unbekannte Klasse '%s' (bollwerk|feldscher|klinge|schuetze|ronin)\n", v.c_str());
                std::exit(2);
            }
            a.game.playerChosen = true;
        } else if (k == "--figuren-lod") {
            const std::string v = val();
            if (!game::parseLodPixels(v, a.game.characterLod)) {
                std::fprintf(stderr, "Ungueltige LOD-Schwellen '%s' (z. B. 320,55: Bildhoehe in px, absteigend)\n", v.c_str());
                std::exit(2);
            }
        } else if (k == "--figuren-budget") {
            const std::string v = val();
            if (!game::parseLodTriangles(v, a.game.characterLod)) {
                std::fprintf(stderr, "Ungueltiges Dreiecksbudget '%s' (z. B. 420000,24000,2700, absteigend)\n", v.c_str());
                std::exit(2);
            }
        } else if (k == "--geschlecht" || k == "--sex") {
            const std::string v = val();
            if (!game::parseSex(v, a.game.playerSex)) {
                std::fprintf(stderr, "Unbekanntes Geschlecht '%s' (m|w)\n", v.c_str());
                std::exit(2);
            }
            sexGiven = true;
            a.game.playerChosen = true;
        } else if (k == "--bots") {
            a.game.partySize = 1 + std::clamp(std::atoi(val().c_str()), 0, game::PARTY_SIZE - 1);
            partyGiven = true;
        } else if (k == "--party-size") {
            a.game.partySize = std::clamp(std::atoi(val().c_str()), 1, game::PARTY_SIZE);
            partyGiven = true;
        } else if (k == "--stufe") {
            a.game.startLevel = std::clamp(std::atoi(val().c_str()), 1, game::MAX_HERO_LEVEL);
            levelGiven = true;
        }
        else if (k == "--size") std::sscanf(val().c_str(), "%dx%d", &a.width, &a.height);
        else if (k == "--screenshot") a.screenshot = val();
        else if (k == "--frames") a.frames = std::atoi(val().c_str());
        else if (k == "--sequence") {
            const std::string wanted = val();
            a.sequence = std::atoi(wanted.c_str());
            if (const size_t comma = wanted.find(','); comma != std::string::npos) a.sequenceStep = std::max(1, std::atoi(wanted.c_str() + comma + 1));
        }
        else if (k == "--orbit") a.orbit = float(std::atof(val().c_str()));
        else if (k == "--walker") a.game.walkerStartSeconds = std::atof(val().c_str());
        else if (k == "--teleport") a.hasTeleport = std::sscanf(val().c_str(), "%f,%f", &a.tx, &a.tz) == 2;
        else if (k == "--time") a.hours = float(std::atof(val().c_str()));
        else if (k == "--camera") a.hasCamera = std::sscanf(val().c_str(), "%f,%f,%f", &a.yaw, &a.pitch, &a.dist) == 3;
        else if (k == "--flycam") {
            const int n = std::sscanf(val().c_str(), "%f,%f,%f,%f,%f,%f", &a.flyDx, &a.flyAlt, &a.flyDz, &a.flyYaw, &a.flyPitch, &a.flyFov);
            a.hasFlyCam = n >= 5;
            if (n == 5) a.flyFov = 65.0f;
        }
        else if (k == "--no-hud") a.noHud = true;
        else if (k == "--no-vsync") a.vsync = false;
        else if (k == "--fullscreen") a.fullscreen = true;
        else if (k == "--gl-debug") a.debugGl = true;
        else if (k == "--profile") a.profiler = true;
        else if (k == "--bildzeiten") a.frameLog = val();
        else if (k == "--simulate") a.simulate = val();
        else if (k == "--ohne-kopfbedeckung") a.game.headwear = false;
        else if (k == "--alle-effekte") a.clearView = false;
        else if (k == "--abwechselnd") a.takeTurns = true;
        else if (k == "--raid-boss") a.raidBoss = std::atoi(val().c_str());
        else if (k == "--ui") a.ui = val();
        else if (k == "--anlegen") {
            const std::string v = val();
            game::ArmourChoice choice;
            if (!game::parseArmourChoice(v, choice)) {
                std::fprintf(stderr, "Ungueltig: --anlegen '%s' (<platz>:<item>[:<kanal>:<farbe>])\n", v.c_str());
                std::exit(2);
            }
            a.armour.push_back(choice);
        }
        else if (k == "--npcs") a.game.npcs = std::max(0, std::atoi(val().c_str()));
        else if (k == "--gegner") a.enemy = val();
        else if (k == "--streife") a.visitPatrol = true;
        else if (k == "--ereignis") a.event = val();
        else if (k == "--ereignisspur") a.trace = val();
        else if (k == "--selbstkampf") a.selfPlay = true;
        else if (k == "--luftkampf") a.selfPlay = a.fightInFlight = true;
        else if (k == "--verbuendete") a.allyReadiness = std::clamp(std::atoi(val().c_str()), 0, 3);
        else if (k == "--verbuendete-handeln") a.game.alliesCasting = true;
        else if (k == "--bezirksphase") a.districtPhase = val();
        else if (k == "--ladebild") a.game.loadingPicture = val();
        else if (k == "--wetter") {
            a.game.weather = game::weatherByName(val());
            if (!a.game.weather) {
                std::fprintf(stderr, "Unbekanntes Wetter (klar|regen|nebel)\n");
                std::exit(2);
            }
        }
        else if (k == "--weltzeit") a.worldTempo = float(std::atof(val().c_str()));
        else if (k == "--zerschlagen") a.smash = float(std::atof(val().c_str()));
        else if (k == "--titanprobe") a.rehearse = std::sscanf(val().c_str(), "%f,%f,%f", &a.rehearseYaw, &a.rehearseMetres, &a.rehearseRise) >= 1;
        else if (k == "--titanbild") a.titanAlone = true;
        else if (k == "--titanschlag") a.rehearseStrike = val();
        else if (k == "--titanbewegung") a.rehearseMovement = val();
        else if (k == "--zerstoerung") a.ruin = float(std::atof(val().c_str()));
        else if (k == "--zeitraffer") a.stepsPerFrame = std::max(1, std::atoi(val().c_str()));
        else if (k == "--titan") {
            if (!game::parseMapId(val(), a.titanOf)) {
                std::fprintf(stderr, "Unbekannter Bezirk fuer --titan\n");
                std::exit(2);
            }
        }
        else if (k == "--vorlauf") a.warmUpSeconds = float(std::atof(val().c_str()));
        else if (k == "--gegner-animation") {
            const std::string v = val();
            const size_t comma = v.find(',');
            a.enemyMotion = v.substr(0, comma);
            if (comma != std::string::npos) a.enemySeconds = float(std::atof(v.c_str() + comma + 1));
        }
        else if (k == "--showcase") {
            const std::string v = val();
            a.game.civilianShowcase = v == "zivil" || v == "verbuendete";
            a.showcase = v == "all"     ? game::Game::SHOWCASE_ALL
                         : v == "klassen" ? game::Game::SHOWCASE_CLASSES
                         : v == "zivil" ? game::Game::SHOWCASE_CIVILIANS
                         : v == "verbuendete" ? game::Game::SHOWCASE_ALLIES
                                        : std::atoi(v.c_str());
        }
        else if (k == "--lage") {
            const std::string v = val();
            game::WorldPhase phase;
            if (!game::parseWorldPhase(v, phase)) {
                std::fprintf(stderr, "Unbekannte Weltlage '%s' (normal|awakening|encounter|aftermath|reconstruction|restored)\n", v.c_str());
                std::exit(2);
            }
            a.game.forcedPhase = phase;
        }
        else if (k == "--zivil") {
            const std::string v = val();
            a.game.civilianNamed = v == "benannt";
            if (!a.game.civilianNamed) std::sscanf(v.c_str(), "%d,%d", &a.game.civilianFirst, &a.game.civilianCount);
            a.game.civilianCount = std::clamp(a.game.civilianCount, 1, 24);
        }
        else if (k == "--zivil-tempo") a.game.civilianSpeed = std::clamp(float(std::atof(val().c_str())), 0.0f, 5.0f);
        else if (k == "--look") a.game.showcaseLook = val();
        else if (k == "--gezogen") a.game.showcaseDrawn = true;
        else if (k == "--volk") a.game.showcasePeople = val();
        else if (k == "--ohne-figur") a.game.showcaseHidden = true;
        else if (k == "--belichtung") a.game.fixedExposure = std::max(0.0f, float(std::atof(val().c_str())));
        else if (k == "--studio") a.game.studio = true;
        else if (k == "--licht" && i + 1 < argc) a.game.playtestLighting = std::string(argv[++i]) != "voll";
        else if (k == "--glb-figuren") a.game.glbCharacters = true;
        else if (k == "--miene") a.game.facePose = heldFace(val());
        else if (k == "--turnaround") a.game.turnaroundPose = true;
        else if (k == "--nackt") a.game.showcaseNaked = true;
        else if (k == "--set") {
            const std::string name = val();
            if (!game::parseClassSet(name, a.game.classSet)) std::fprintf(stderr, "Unbekanntes Set: %s\n", name.c_str());
        }
        else if (k == "--legendaer") {
            const std::string name = val();
            if (!game::parseRelicSet(name, a.game.relicCollection, a.game.relicOrnaments)) std::fprintf(stderr, "Unbekannte Sammlung: %s\n", name.c_str());
        }
        else if (k == "--atem") a.game.startBreath = std::clamp(std::atoi(val().c_str()), 0, game::MAX_BREATH);
        else if (k == "--buffs") {
            game::SkillEffects unused;
            a.game.previewEffects = val();
            if (!game::parseEffects(a.game.previewEffects, 1, unused)) {
                std::fprintf(stderr, "Unbekannter Buff in '%s' (kraft|dampf|tempo|heilung|schild|fluch|alle)\n", a.game.previewEffects.c_str());
                std::exit(2);
            }
        }
        else if (k == "--beute") {
            const std::string name = val();
            int unused = 0;
            if (!game::parseRelicSet(name, a.game.lootCollection, unused)) std::fprintf(stderr, "Unbekannte Sammlung: %s\n", name.c_str());
        }
        else if (k == "--ruestung") {
            const std::string v = val();
            if (v == "alt" || v == "alternativ") a.game.armorTier = 1;
            else if (v == "legendaer" || v == "legendary" || v == "leg") {
                a.game.armorTier = 2;
                a.game.showcaseLegendaryWeapons = true;
            } else {
                a.game.armorTier = 0;
            }
        }
        else if (k == "--waffe-legendaer") a.game.showcaseLegendaryWeapons = true;
        else if (k == "--bildfolge") a.game.abilityStoryboard = true;
        else if (k == "--linse") {
            const auto element = game::elementNamed(val());
            if (!element) std::fprintf(stderr, "--linse erwartet blitz|feuer|natur|schatten|eis|dampf|beben|heilig|blut|licht|technik|wind|wasser\n"), std::exit(2);
            a.game.heldElement = element;
        }
        else if (k == "--effekte") {
            game::DramaLevel level = game::DramaLevel::Full;
            if (!game::parseDrama(val(), level)) std::fprintf(stderr, "--effekte erwartet voll|ruhig|aus\n"), std::exit(2);
            a.game.drama = level;
        } else if (k == "--wuchtbild") {
            const std::string held = val();
            a.game.heldDrama = held == "sammeln" ? game::HeldDrama::Gather : held == "stille" ? game::HeldDrama::Still : game::HeldDrama::Rush;
        }
        else if (k == "--faehigkeiten-debug") a.game.abilityDebug = true;
        else if (k == "--entwicklung") {
            if (!game::parseBuild(val(), a.game.evolution)) std::fprintf(stderr, "--entwicklung erwartet a/b/c[+123K]\n");
        }
        else if (k == "--faehigkeit") {
            int key = 0;
            std::sscanf(val().c_str(), "%d,%f", &key, &a.game.showcaseSkillTime);
            a.game.showcaseSkill = std::clamp(key, 1, game::SKILL_SLOTS) - 1;
        }
        else if (k == "--armwinkel") a.game.turnaroundArmDegrees = std::stof(val());
        else if (k == "--beinwinkel") a.game.turnaroundLegDegrees = std::stof(val());
        else if (k == "--armvor") a.game.turnaroundArmForwardDegrees = std::stof(val());
        else if (k == "--ellbogen") a.game.turnaroundElbowDegrees = std::stof(val());
        else if (k == "--neigung") a.game.turnaroundLeanDegrees = std::stof(val());
        else if (k == "--schulter") a.game.turnaroundShrugDegrees = std::stof(val());
        else if (k == "--kunststil" || k == "--style") {
            const std::string v = val();
            const int style = mm::findArtStyle(v == "concept" ? "konzept" : v);
            if (style < 0) {
                std::fprintf(stderr, "Unbekannter Bildstil '%s' (A|B|C|D|E|F|G|H, standard|konzept|aetherhaven|messing|handgemalt)\n", v.c_str());
                std::exit(2);
            }
            a.game.artStyle = style;
        }
        else if (k == "--assets") a.assets = val();
        else if (k == "--quality") {
            if (!mm::parseQuality(val(), a.game.quality)) {
                usage();
                std::exit(2);
            }
        }
        else if (k == "--dump-shaders") a.dumpShaders = val();
        else if (k == "--lights-demo") {  // optional count
            a.game.lightsDemo = 48;
            if (i + 1 < argc && argv[i + 1][0] >= '0' && argv[i + 1][0] <= '9') a.game.lightsDemo = std::atoi(argv[++i]);
        }
        else if (k == "--tex-budget") a.game.textureBudgetMB = std::atoi(val().c_str());
        else if (k == "--no-audio") a.game.audio = false;
        else if (k == "--ohne-musik") a.game.music = false;
        else if (k == "--volume") a.game.volume = std::clamp(float(std::atof(val().c_str())), 0.0f, 1.0f);
        else if (k == "--reise") {
            game::MapId target;
            if (!game::parseMapId(val(), target)) {
                std::fprintf(stderr, "Unbekanntes Reiseziel\n");
                std::exit(2);
            }
            a.journey = target;
        }
        else if (k == "--map" || k == "--bezirk") {
            const std::string v = val();
            if (!game::parseMapId(v, a.game.startMap)) {
                std::fprintf(stderr, "Unbekannter Bezirk '%s'\n", v.c_str());
                std::exit(2);
            }
            mapGiven = true;
        } else if (k == "--travel") {
            a.travelLift = 0;
            if (i + 1 < argc && argv[i + 1][0] >= '0' && argv[i + 1][0] <= '9') a.travelLift = std::atoi(argv[++i]);
        } else if (k == "--inside") {
            a.insideBuilding = 0;
            if (i + 1 < argc && argv[i + 1][0] >= '0' && argv[i + 1][0] <= '9') a.insideBuilding = std::atoi(argv[++i]);
        } else if (k == "--upstairs") {
            a.upstairsBuilding = 0;
            if (i + 1 < argc && argv[i + 1][0] >= '0' && argv[i + 1][0] <= '9') a.upstairsBuilding = std::atoi(argv[++i]);
        } else {
            usage();
            std::exit(k == "--help" || k == "-h" ? 0 : 2);
        }
    }
    if ((a.simulate == "dungeon" || a.simulate == "boss") && !mapGiven) a.game.startMap = game::MapId::Industriebezirk;
    if (!a.simulate.empty()) {  // demo fights stay what they were: a full group of beginners
        if (!partyGiven) a.game.partySize = game::PARTY_SIZE;
        if (!levelGiven) a.game.startLevel = 1;
    }
    if (!sexGiven) a.game.playerSex = game::lookSex(game::classLook(a.game.playerClass));
    return a;
}

void logFrame(std::ofstream& out, int frame, std::chrono::steady_clock::time_point simStart, std::chrono::steady_clock::time_point renderStart, double frameMs, const game::Game& client) {
    const auto milliseconds = [](auto from, auto to) { return std::chrono::duration<double, std::milli>(to - from).count(); };
    out << frame << ';' << frameMs << ';' << milliseconds(simStart, renderStart) << ';' << milliseconds(renderStart, std::chrono::steady_clock::now()) << ';' << client.frameTrace() << '\n';
}

double steadyFrameMs(std::vector<double> frameMs) {
    frameMs.erase(frameMs.begin(), frameMs.begin() + std::ptrdiff_t(frameMs.size() / 2));
    if (frameMs.empty()) return 0;
    const auto middle = frameMs.begin() + std::ptrdiff_t(frameMs.size() / 2);
    std::nth_element(frameMs.begin(), middle, frameMs.end());
    return *middle;
}

}  // namespace

int main(int argc, char** argv) {
    Args args = parse(argc, argv);
    args.game.assetDir = findAssets(args.assets, argv[0]);
    const bool headless = !args.screenshot.empty() || !args.dumpShaders.empty();
    if (!headless) mm::watchForFailures((game::defaultSavePath().parent_path() / "fehler.log").string(), true);
    if (args.game.lootCollection < 0) args.game.savePath = savePathFor(args, headless);
    if (!args.dumpShaders.empty()) {  // read by every Shader constructor (engine/gfx/shader.cpp)
        std::filesystem::create_directories(args.dumpShaders);
#ifdef _WIN32
        _putenv_s("MM_DUMP_SHADERS", args.dumpShaders.c_str());
#else
        setenv("MM_DUMP_SHADERS", args.dumpShaders.c_str(), 1);
#endif
    }
    if (headless) args.game.audio = false;  // screenshots, smoke test, bench, shader dump: silent
    try {
        mm::WindowConfig wc;
        wc.width = args.width;
        wc.height = args.height;
        wc.title = "MMAIRPG";
        wc.visible = !headless;
        wc.vsync = args.vsync && !headless;
        wc.debugGl = args.debugGl;
        wc.fullscreen = args.fullscreen && !headless;
        mm::Window window(wc);
        std::printf("OpenGL: %s\n", window.glInfo().c_str());
        game::Game game(window, args.game);
        if (args.hasTeleport) game.teleport(args.tx, args.tz);
        if (args.insideBuilding >= 0) game.teleportInsideBuilding(args.insideBuilding);
        if (args.upstairsBuilding >= 0) game.teleportUpstairs(args.upstairsBuilding);
        if (args.journey && !game.travelTo(*args.journey)) std::fprintf(stderr, "Reise nicht moeglich: Ziel ist der Startbezirk\n");
        if (args.travelLift >= 0) game.triggerElevator(args.travelLift);
        if (args.hours >= 0) game.setTimeOfDay(args.hours);
        if (args.hasCamera) game.setCamera(args.yaw, args.pitch, args.dist);
        if (args.hasFlyCam) game.setFlyCamera(args.flyDx, args.flyAlt, args.flyDz, args.flyYaw, args.flyPitch, args.flyFov);
        if (args.noHud) game.setHud(false);
        game.showProfiler(args.profiler);
        if (!args.armour.empty() && !game.wearArmourNow(args.armour)) return 2;
        if (!args.ui.empty()) game.showUi(args.ui);
        if (args.simulate == "combat") game.debugCombat(true);
        if (args.simulate == "flight") game.debugFlight(true), game.adoptGivenPath();
        if (args.simulate == "town") game.townFight();
        if (args.simulate == "abwurf") game.dropFromSky();
        game.showClearly(args.clearView);
        if (args.simulate.starts_with("arena")) game.adoptGivenPath(), game.letFoesTakeTurns(args.takeTurns);
        if (args.simulate == "arena") game.summonHorde();
        if (args.simulate == "arena-held") game.summonRivals();
        if (args.titanOf != game::MapId::Count) game.chooseArenaTitan(args.titanOf);
        if (args.simulate == "arena-titan") game.summonTitan();
        game.showcase(args.showcase);
        const bool enemyFight = args.simulate == "gegner", foeRehearsal = args.simulate == "arena-angriffe";
        if (!args.enemy.empty() && !(enemyFight ? game.startEnemyFight(args.enemy) : foeRehearsal ? game.rehearseFoe(args.enemy) : game.previewEnemies(args.enemy, args.enemyMotion, args.enemySeconds))) {
            std::fprintf(stderr, "Unbekannter Gegner '%s' oder Animation '%s'\n", args.enemy.c_str(), args.enemyMotion.c_str());
            return 2;
        }
        if (enemyFight) game.autoplay(true);
        game.setWorldTempo(args.worldTempo);
        if (args.smash > 0) game.smashGoodsAround(args.smash);
        if (args.ruin >= 0) game.setStructureDamage(args.ruin);
        if (!args.rehearseStrike.empty()) game.sim().keepHeroUnharmed(true), game.rehearseStrikes(args.rehearseStrike);
        if (args.rehearse) game.rehearseTitan(args.rehearseYaw, args.rehearseMetres, args.rehearseRise), game.rehearseMovement(args.rehearseMovement);
        if (args.titanAlone) game.portrayTitan();
        if (!args.districtPhase.empty() && !game.showDistrictPhase(args.districtPhase)) {
            std::fprintf(stderr, "Unbekannte Bezirksphase '%s' (normal|escalation|encounter|aftermath|reconstruction|restored)\n", args.districtPhase.c_str());
            return 2;
        }
        if (!args.event.empty() && !game.startEventNearby(args.event)) {
            std::fprintf(stderr, "Unbekanntes Ereignis '%s' auf dieser Karte\n", args.event.c_str());
            return 2;
        }
        if (!args.trace.empty() && !game.leaveTraceNearby(args.trace)) {
            std::fprintf(stderr, "Unbekannte Ereignisspur '%s'\n", args.trace.c_str());
            return 2;
        }
        if (args.selfPlay) game.sim().keepHeroUnharmed(true), game.autoplay(true), game.fightInFlight(args.fightInFlight);
        if (args.allyReadiness >= 0 && !game.callAllies(args.allyReadiness)) std::fprintf(stderr, "Kein Platz fuer Verbuendete\n");
        if (!args.event.empty() && args.hasCamera) game.setCamera(args.yaw, args.pitch, args.dist);
        if (args.simulate == "dungeon" || args.simulate == "boss") {
            game.startDungeon(args.simulate == "boss", args.raidBoss);
            game.autoplay(true);
        }
        if (!args.dumpShaders.empty()) {  // all programs are built while loading; no frame needed
            std::printf("Shader nach %s geschrieben\n", args.dumpShaders.c_str());
            return 0;
        }

        constexpr float STEP = 1.0f / 60.0f;
        game.simulateAhead(args.warmUpSeconds, STEP);
        if (args.visitPatrol && !game.visitPatrol()) std::fprintf(stderr, "Keine ziehende Streife in der Naehe; laengeren --vorlauf versuchen\n");
        if (headless) {
            double cpuMs = 0;
            std::vector<double> frameMs;
            frameMs.reserve(size_t(std::max(args.frames, 0)));
            auto lastFrame = std::chrono::steady_clock::now();
            std::ofstream frameLog;
            if (!args.frameLog.empty()) frameLog.open(args.frameLog);
            const std::string stem = args.screenshot.size() > 4 ? args.screenshot.substr(0, args.screenshot.size() - 4) : args.screenshot;
            for (int f = 0; f < args.frames; ++f) {
                window.pollEvents();
                if (args.hasCamera && args.orbit != 0) game.setCamera(args.yaw + args.orbit * float(f), args.pitch, args.dist);
                if (args.hasFlyCam && args.orbit != 0) game.setFlyCamera(args.flyDx, args.flyAlt, args.flyDz, args.flyYaw + args.orbit * float(f), args.flyPitch, args.flyFov);
                if (f + 1 == args.frames) game.finishTextureStreaming();  // the screenshot shows final texture resolution
                const auto simStart = std::chrono::steady_clock::now();
                for (int step = 0; step < args.stepsPerFrame; ++step) game.update(STEP);
                const auto t0 = std::chrono::steady_clock::now();
                frameMs.push_back(std::chrono::duration<double, std::milli>(t0 - lastFrame).count());
                lastFrame = t0;
                game.render(STEP * float(args.stepsPerFrame));
                cpuMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
                if (const int k = f - (args.frames - args.sequence); k >= 0 && f + 1 < args.frames && k % args.sequenceStep == 0) {
                    int sw, sh;
                    const auto spx = window.readPixels(sw, sh);
                    char name[16];
                    std::snprintf(name, sizeof name, "_%02d.png", k);
                    if (!mm::writePng(stem + name, sw, sh, spx)) throw std::runtime_error("PNG konnte nicht geschrieben werden");
                }
                if (frameLog) logFrame(frameLog, f, simStart, t0, frameMs.back(), game);
                if (f + 1 < args.frames) window.swap();
            }
            int w, h;
            const auto px = window.readPixels(w, h);
            if (!mm::writePng(args.screenshot, w, h, px)) throw std::runtime_error("PNG konnte nicht geschrieben werden");
            std::printf("Screenshot %s (%dx%d), %.1f ms/Frame (Software-GL)\n", args.screenshot.c_str(), w, h, cpuMs / args.frames);
            if (args.profiler) std::printf("Bildabstand %.2f ms (Median der letzten Haelfte)\n%s", steadyFrameMs(frameMs), game.profileReport().c_str());
            return 0;
        }

        double last = window.time(), acc = 0;
        while (!window.shouldClose()) {
            window.pollEvents();
            const double now = window.time();
            const double dt = std::min(0.1, now - last);
            last = now;
            acc += dt;
            int steps = 0;
            while (acc >= STEP && steps++ < 5) {
                game.update(STEP);
                acc -= STEP;
            }
            game.render(float(dt));
            window.swap();
        }
    } catch (const std::exception& e) {
        mm::reportFailure(e.what());
        return 1;
    }
    return 0;
}
