import json, sys
R = json.load(open(sys.argv[1]))
SRC = {
 'impact-sounds/': ('Kenney "Impact Sounds"', 'https://kenney.nl/assets/impact-sounds', 'Kenney (kenney.nl)'),
 'rpg-audio/': ('Kenney "RPG Audio"', 'https://kenney.nl/assets/rpg-audio', 'Kenney (kenney.nl)'),
 'ui-audio/': ('Kenney "UI Audio"', 'https://kenney.nl/assets/ui-audio', 'Kenney (kenney.nl)'),
 'swishes/': ('"Swishes Sound Pack"', 'https://opengameart.org/content/swishes-sound-pack', 'artisticdude'),
 'melee/': ('"3 melee sounds"', 'https://opengameart.org/content/3-melee-sounds', 'remaxim, nach qubodup'),
 'kurtguns/': ('"Gunshots"', 'https://opengameart.org/content/gunshots', 'kurt'),
 'bangs/': ('"25 CC0 bang / firework SFX"', 'https://opengameart.org/node/92774', 'rubberduck'),
 'misc/NenadSimic': ('"Muffled Distant Explosion"', 'https://opengameart.org/content/muffled-distant-explosion', 'NenadSimic'),
}
def src(p):
    for k, v in SRC.items():
        if p.startswith(k): return v
    raise KeyError(p)
for name, spec in R.items():
    parts = []; urls = []; authors = []
    for L in spec['layers']:
        t, u, a = src(L['src'])
        f = L['src'].split('/')[-1]
        if 'start' in L: f += f' {L["start"]:.2f}-{L["end"]:.2f} s'
        if L.get('pitch', 1) != 1: f += f' x{L["pitch"]:g}'
        parts.append(f'{t}: {f}')
        if u not in urls: urls.append(u)
        if a not in authors: authors.append(a)
    print(f'| {name}.wav | {" + ".join(parts)} ({", ".join(urls)}) | {", ".join(authors)} | CC0 1.0 |')
