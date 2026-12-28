import json
import os
import sys

import numpy as np
import soundfile as sf
from scipy.signal import butter, resample_poly, sosfilt

SR = 48000
PEAK_CEILING = 0.89
LOUDNESS_WINDOW = 0.05
AUDIBLE_FROM_HZ = 200.0
DRIVE_LIMIT_DB = 6.0
ATTACK_SHARE = 0.3
ATTACK_LEAD_SECONDS = 0.004
VOICE_SHARE = 0.12
SUB_BASS_HZ = 50.0
TITAN_BASS_HZ = 25.0
LOOP_RMS = 0.1
FUSE_RMS = 0.12
LOOP_PEAK = 0.8
STRUCK = ('boom', 'dull', 'blast', 'muffled', 'hits', 'splat', 'bfh', 'mw/metal_hit', 'mw/metal_slam', 'mw/hammer', 'clash', 'tiny/apple', 'tiny/metal-hammer', 'gear/boots', 'gear/sword', 'bang', 'rifle', 'powder', 'chunky', 'sea', 'foot', 'plate', 'sfx1/slam', 'metal-impact', 'mw/wood', 'bfh/wood', 'wet/splash', 'tiny/soil', 'tiny/mud')
SPOKEN = ('him', 'her', 'strain', 'cr2/human', 'goblin')
OPENGAMEART = 'https://opengameart.org/content/'

PACKS = {
    'hits': ('37-hitspunches', 'hits__hit{}.mp3.flac', '37 hits/punches', 'Independent.nu'),
    'splat': ('8-wet-squish-slurp-impacts', 'impsplat__impactsplat{}.mp3.flac', '8 wet squish, slurp impacts', 'Independent.nu'),
    'bfh': ('75-cc0-breaking-falling-hit-sfx', 'bfh1_{}.ogg', '75 CC0 breaking / falling / hit sfx', 'rubberduck'),
    'mw': ('100-cc0-metal-and-wood-sfx', '{}.ogg', '100 CC0 metal and wood SFX', 'rubberduck'),
    'rpg80': ('80-cc0-rpg-sfx', '{}.ogg', '80 CC0 RPG SFX', 'rubberduck'),
    'cr1': ('80-cc0-creature-sfx', '{}.ogg', '80 CC0 creature SFX', 'rubberduck'),
    'cr2': ('80-cc0-creture-sfx-2', '{}.ogg', '80 CC0 creture SFX #2', 'rubberduck'),
    'sfx1': ('100-cc0-sfx', '{}.ogg', '100 CC0 SFX', 'rubberduck'),
    'sfx2': ('100-cc0-sfx-2', 'sfx100v2_{}.ogg', '100 CC0 SFX #2', 'rubberduck'),
    'scifi': ('60-cc0-sci-fi-sfx', 'sfx_{}.ogg', '60 CC0 Sci-Fi SFX', 'rubberduck'),
    'bang': ('25-cc0-bang-firework-sfx', '{}.ogg', '25 CC0 bang / firework SFX', 'rubberduck'),
    'sword': ('20-sword-sound-effects-attacks-and-clashes', 'sword - StarNinjas__sword.{}.ogg', '20 Sword Sound Effects', 'StarNinjas'),
    'clash': ('20-sword-sound-effects-attacks-and-clashes', 'sword_clash.{}.ogg', '20 Sword Sound Effects', 'StarNinjas'),
    'growl': ('16-monster-growls', 'monster.{}.ogg', '16 Monster Growls', 'StarNinjas'),
    'steel': ('medieval-sound-effects-weapon-impacts', '{}.wav', 'Medieval sound effects - Weapon impacts', 'Ben Jaszczak & Brian Nelson'),
    'arms': ('medieval-sound-effects-weapon-textures', '{}.wav', 'Medieval sound effects - Weapon Textures', 'Ben Jaszczak & Brian Nelson'),
    'tiny': ('fantasy-sound-effects-tinysized-sfx', 'sfx-cc0__{}.wav', 'Fantasy Sound Effects (Tinysized SFX)', 'Vehicle'),
    'gear': ('fantasy-weapons-and-apparel-sfx-library', 'sfx__{}.wav', 'Fantasy Weapons and Apparel SFX Library', 'Vehicle'),
    'swish': ('swishes-sound-pack', 'swishes__swish-{}.wav', 'Swishes Sound Pack', 'artisticdude'),
    'bamboo': ('swish-bamboo-stick-weapon-swhoshes', 'swosh-{}.flac', 'Swish - bamboo stick weapon swhoshes', 'qubodup'),
    'rpg': ('rpg-sound-pack', 'RPG Sound Pack__{}.wav', 'RPG Sound Pack', 'artisticdude'),
    'goblin': ('goblins-sound-pack', 'goblins__goblin-{}.wav', 'Goblins Sound Pack', 'artisticdude'),
    'monster': ('monster-sound-pack-volume-1', 'Monster-Sounds-Volume-2__{}.wav', 'Monster Sound Pack, Volume 1', 'Ogrebane'),
    'foot': ('fantozzis-footsteps-grasssand-stone', 'Fantozzi-footsteps__flac__Fantozzi-{}.flac', "Fantozzi's Footsteps", 'Fantozzi'),
    'plate': ('metal-footsteps-on-concrete', 'metal_steps_{}.wav', 'Metal footsteps on concrete', 'Thimras'),
    'steam': ('steam-release-sounds', 'steam hisses - Marker #{}.wav', 'Steam release sounds', 'bart'),
    'whistle': ('steam-whistle', '{}.wav', 'Steam whistle', 'bart'),
    'winch': ('chain-winch-sounds', 'winch - Marker #{}.wav', 'Chain winch sounds', 'bart'),
    'boiler': ('steam-boiler-sound-loop', '{}.wav', 'Steam boiler sound loop', 'bart'),
    'gust': ('air-whoosh', '{}.wav', 'Air whoosh', 'pyranostudios'),
    'bell': ('bell-dingschimes', 'bell_ding{}.wav', 'Bell dings/chimes', 'PWL'),
    'magic': ('magic-spell-sfx', '{}.wav', 'Magic Spell SFX', 'JaggedStone'),
    'ghost': ('ghost-monster-voice-moaning-growling', 'qubodup-GhostMoans__wav__qubodup-GhostMoan{}.wav', 'Ghost Monster Voice Moaning & Growling', 'qubodup'),
    'troll': ('big-scary-troll-sounds', '{}.ogg', 'Big scary troll sounds', 'Darsycho'),
    'worm': ('cc0-deep-monster-roar', '{}.wav', 'CC0 Deep Monster Roar', 'trazzz123'),
    'him': ('voice-clip-pack-male-adventurer-rpg', 'RPG Male Adventurer__{}.wav', 'Voice Clip Pack - Male Adventurer RPG', 'wolfwoot'),
    'her': ('female-rpg-voice-starter-pack', 'RPG Voice Starter Pack__{}.wav', 'Female RPG Voice Starter Pack', 'cicifyre'),
    'hergroan': ('female-hurt-grunts-groans', '{}.ogg', 'Female Hurt Grunts & Groans', 'Nocturnal_Vanguard'),
    'strain': ('15-vocal-male-strainhurtpainjump-sounds', 'slightscream-{}.flac', '15 vocal male strain/hurt/pain/jump sounds', 'qubodup'),
    'dying': ('grunts-male-death-and-pain', '{}.wav', 'grunts of male death and pain', 'thebardofblasphemy'),
    'metal-impact': ('metal-impact-sounds', '{}.wav', 'Metal Impact Sounds', 'BMacZero'),
    'gull': ('solo-seagull-sound-effects', 'Seagull {}.wav', 'Solo Seagull Sound Effects', 'Rango Mango'),
    'beach': ('beach-ocean-waves', 'wave_0{}_cc0-18363__jasinski__alkaibeach.flac', 'Beach Ocean Waves', 'jasinski'),
    'river': ('sea-and-river-wave-sounds', '{}.mp3', 'Sea and river wave sounds', 'RandomMind'),
    'smith': ('blacksmiths-hammer', '{}.wav', "Blacksmith's Hammer", 'VishwaJai'),
    'arc': ('electricity-game-sound-pack', '{}.wav', 'Electricity Game Sound Pack', 'faxcorp'),
    'tick': ('ticking-clock', '{}.wav', 'Ticking clock.', 'bart'),
    'windup': ('clock-wind-sounds', '{}.wav', 'Clock Wind Sounds', 'BMacZero'),
    'crows': ('crows-singing', '{}.ogg', 'Crows singing', 'IgnasD'),
    'dog': ('dog-sounds', '{}.mp3', 'Dog sounds', 'pauliuw'),
    'cat': ('cat-purr-meow', 'cat_{}.wav', 'Cat Purr & Meow', 'Kerzoven'),
    'rat': ('squeaky-rat', '{}.ogg', 'Squeaky Rat', 'qubodup'),
    'cough': ('old-man-cough', '{}.flac', 'Old Man Cough', 'AntumDeluge'),
    'frog': ('frog-croaks', '{}.mp3', 'Frog Croaks', 'EZduzziteh'),
    'owl': ('birdcricketfrog-and-mosquito-sounds', '{}.ogg', 'Bird,cricket,frog and mosquito sounds', 'Aj_'),
    'yak': ('yak-imitation', '{}.flac', 'Yak Imitation', 'AntumDeluge'),
    'sheep': ('sheep-baa', '{}.flac', 'Sheep Baa', 'AntumDeluge'),
    'storm': ('rain-long-thunder', '{}.ogg', 'Rain + Long Thunder', 'WuxiaScrub'),
    'bubble': ('bubble-sound-effects', '{}.wav', 'Bubble Sound Effects', 'BMacZero'),
    'birds': ('ambient-bird-sounds', '{}.ogg', 'Ambient Bird Sounds', 'isaiah658'),
    'morning': ('amb-morning-sounds-perfect-loop', '{}.wav', 'AMB Morning Sounds (Perfect Loop)', 'Kresiek The Furry'),
    'crickets': ('crickets-ambient-noise-loopable', '{}.mp3', 'Crickets Ambient Noise - loopable', 'Wolfgang_'),
    'wet': ('40-cc0-water-splash-slime-sfx', '{}.ogg', '40 CC0 water / splash / slime SFX', 'rubberduck'),
    'loops': ('30-cc0-sfx-loops', '{}.ogg', '30 CC0 SFX loops', 'rubberduck'),
    'rain': ('amb-rain-loop-1', '{}.ogg', 'AMB Rain Loop 1', 'Kresiek The Furry'),
    'windy': ('windy-ambient-noise', '{}.ogg', 'windy ambient noise', 'Some Weirdo'),
    'wind': ('wind1', '{}.wav', 'wind1', 'Luke.RUSTLTD'),
    'dungeon': ('loopable-dungeon-ambience', '{}.ogg', 'Loopable Dungeon Ambience', 'IgnasD'),
    'rumble': ('low-rumbling', '{}.mp3', 'Low Rumbling', 'Musheran'),
    'crowd': ('crowd-shoutingspeaking-ambience', '{}.ogg', 'Crowd Shouting/Speaking Ambience', 'StarNinjas'),
    'boat': ('steamboat-engine-sound', '{}.wav', 'Steamboat Engine Sound', 'aryansihan2004'),
    'purse': ('fantasy-accessory-sfx-library', 'sfx__{}.wav', 'Fantasy Accessory SFX Library', 'Vehicle'),
    'gold': ('sack-of-gold', '{}.wav', 'Sack of Gold', 'Amarikah'),
    'chest': ('open-chest-sfx', '{}.wav', 'open chest SFX', 'Oiboo'),
    'page': ('10-book-page-flips', 'book_flip.{}.ogg', '10 Book Page Flips', 'StarNinjas'),
    'reload': ('gun-reload-sounds', '{}.wav', 'Gun reload sounds', 'SpringySpringo'),
    'rifle': ('gunshot-sounds', 'sounds__{}.wav', 'Gunshot Sounds', 'Tabasco'),
    'sea': ('battle-at-sea', '{}.ogg', 'Battle at sea', 'Thimras'),
    'chunky': ('chunky-explosion', '{}.mp3', 'Chunky Explosion', 'Joth'),
    'horn': ('their-coming-generic-horn-sound', '{}.ogg', 'Their Coming (generic horn sound)', 'StumpyStrust'),
    'fuse': ('simple-fuse-sound', '{}.ogg', 'Simple Fuse Sound', 'themightyglider'),
    'staff': ('fire-staff-sound-effects', 'LEGIT Audio_FIRE STAFF - FREE__Wavs__LEGIT_FIR_Fire_Staff {}-Audio.wav', 'Fire Staff Sound Effects', 'LEGIT Audio'),
    'flare': ('flare-ignition', '{}.flac', 'Flare ignition', 'qubodup'),
    'flame': ('catching-fire', '{}.ogg', 'Catching fire', 'themightyglider'),
    'blaze': ('fire-crackling', '{}.wav', 'Fire Crackling', 'AntumDeluge'),
    'boom': ('explosions-4', '{}.ogg', 'Explosions', 'EZduzziteh'),
    'dull': ('dull-explosion', '{}.flac', 'Dull explosion', 'qubodup'),
    'blast': ('explosion-8', '{}.wav', 'Explosion', 'Kutejnikov'),
    'muffled': ('muffled-distant-explosion', '{}.wav', 'Muffled Distant Explosion', 'NenadSimic'),
    'powder': ('gunshots', '{}.wav', 'Gunshots', 'kurt'),
}


def layer(source, gain=0.0, pitch=1.0, delay=0.0, hp=0.0, lp=0.0, start=0.0, length=None, event=None, fade=0.03, swell=None):
    return dict(source=source, gain=gain, pitch=pitch, delay=delay, hp=hp, lp=lp, start=start, length=length, event=event, fade=fade, swell=swell)


def air(centre, length, gain=0.0, delay=0.0, peak_at=0.45, start=0.1):
    return layer('steam/5', gain=gain, delay=delay, start=start, length=length, hp=centre * 0.45, lp=centre * 1.9, swell=peak_at)


RECIPES = {}
LOOPS = {}


def sound(name, loudness, takes, longest=2.0, fade=0.06, floor=SUB_BASS_HZ):
    for index, layers in enumerate(takes):
        RECIPES[f'{name}_{index}'] = dict(loudness=loudness, layers=layers, longest=longest, fade=fade, floor=floor)


def loop(name, seconds, crossfade, layers, hp=30.0, evened=False):
    LOOPS[f'{name}_0'] = dict(seconds=seconds, crossfade=crossfade, layers=layers, hp=hp, evened=evened)


def two(number):
    return f'{number:02d}'


def author_swings():
    sound('swing1', -19, [[air(c, 0.20, -2), layer(f'swish/{s}', -4)] for c, s in [(1900, 10), (2200, 11), (1700, 12), (2050, 13)]])
    sound('swing2', -18, [[air(c, 0.24, -2), layer(f'swish/{s}', -2)] for c, s in [(1500, 1), (1300, 6), (1650, 9), (1400, 5)]])
    sound('swing3', -17, [[air(c, 0.32, -2), layer(f'swish/{s}', 0, 0.9), layer(f'bamboo/{b}', -8, 0.8)] for c, s, b in [(1100, 3, 15), (1000, 7, 16), (1200, 8, 17)]])
    sound('swing_sabre', -19, [[air(c, 0.19, -2, peak_at=0.4), layer(f'swish/{s}', -5), layer(f'sword/{b}', -15, 1.1, length=0.3)]
                               for c, s, b in [(2700, 13, 3), (3000, 5, 6), (2500, 2, 4), (2850, 4, 7)]], longest=0.35)
    sound('swing_cleaver', -18, [[air(c, 0.21, -2), layer(f'swish/{s}', -2, 0.95), layer(f'rpg80/blade_0{b}', -14, 0.85)]
                                 for c, s, b in [(1700, 3, 1), (1500, 7, 2), (1850, 8, 3), (1600, 9, 1)]], longest=0.4)
    sound('swing_staff', -19, [[air(c, 0.28, -4), layer(f'bamboo/{b}', 0), layer(f'mw/keys_0{k}', -20, 0.8, 0.05)]
                               for c, b, k in [(1200, 17, 1), (1050, 16, 2), (1350, 15, 3), (1150, 11, 4)]], longest=0.45)
    sound('cleaver_finisher', -16, [[air(1500, 0.24, -1), air(2100, 0.26, -2, 0.07), layer(f'swish/{s}', 0, 0.85), layer(f'sword/{a}', -9, 0.8), layer(f'gear/sword-knife-clash-{c}', -10, 0.9, 0.08)]
                                    for s, a, c in [(3, 8, '05'), (7, 5, '12'), (8, 6, '21')]], longest=0.7)
    sound('dodge', -20, [[air(c, 0.30, -2, peak_at=0.3), layer(f'tiny/cloth-pouch-shake-0{k}', -4), layer(f'gear/boots-leather-step-0{b}', -3)]
                         for c, k, b in [(900, 1, 1), (1050, 2, 2), (800, 1, 3), (950, 2, 4)]], longest=0.45)


def author_struck_materials():
    sound('hit_wood', -14, [[layer(f'mw/wood_hit_0{w}', 0), layer(f'bfh/wood_hit_0{k}', -4), layer(f'hits/{two(h)}', -8, 0.9), layer(f'mw/wood_cracking_0{c}', -11, delay=0.02, length=0.3)]
                            for w, k, h, c in [(1, 1, 21, 1), (3, 2, 22, 2), (5, 3, 27, 3), (7, 1, 28, 4), (9, 2, 24, 1)]], longest=0.6, fade=0.2)
    sound('hit_plant', -14, [[layer(f'hits/{two(h)}', 0, 0.9), layer(f'tiny/wood-twigs-break-0{t}', -5, length=0.35), layer(f'tiny/apple-cut-0{a}', -4, 0.85), layer(f'wet/slime_{two(w)}', -10)]
                             for h, t, a, w in [(12, 1, 1, 2), (13, 2, 2, 5), (16, 1, 3, 8), (18, 2, 1, 11), (15, 1, 2, 14)]], longest=0.5, fade=0.15)
    sound('hit_stone', -14, [[layer('bfh/rock_hit_01', 0, p), layer(f'hits/{two(h)}', -6, 0.8), layer(f'bfh/rock_falling_0{f}', -9, delay=0.05, length=0.45)]
                             for p, h, f in [(1.0, 21, 1), (0.88, 22, 3), (1.12, 27, 5), (0.94, 28, 7), (1.06, 24, 9)]], longest=0.7, fade=0.25)
    sound('hit_spirit', -15, [[layer(f'bfh/glass_hit_0{g}', 0, p), layer(f'tiny/paralyzer-discharge-0{d}', -13, 1.4, length=0.18), layer(f'bfh/glass_falling_0{f}', -10, 1.3, delay=0.04, length=0.4), layer(f'hits/{two(h)}', -9)]
                              for g, p, d, f, h in [(1, 0.8, 1, 1, 14), (2, 0.8, 2, 2, 10), (1, 0.95, 1, 3, 17), (2, 0.92, 2, 4, 23), (1, 0.7, 2, 1, 28)]], longest=0.7, fade=0.3)
    sound('hit_hull', -13, [[layer('mw/metal_slam_01', 0, p), layer(f'bfh/metal_hit_0{m}', -3, 0.6), layer(f'mw/metal_sheet_0{t}', -10, 0.7, delay=0.02, length=0.6), layer(f'hits/{two(h)}', -4, 0.75)]
                            for p, m, t, h in [(0.62, 1, 1, 19), (0.7, 3, 2, 22), (0.56, 5, 3, 20), (0.66, 6, 4, 24), (0.75, 2, 5, 21)]], longest=1.0, fade=0.45)
    sound('hit_glass', -15, [[layer(f'bfh/glass_breaking_0{b}', 0), layer(f'bfh/glass_hit_0{g}', -4), layer(f'bfh/glass_falling_0{f}', -8, delay=0.08)]
                             for b, g, f in [(1, 1, 1), (3, 2, 2), (4, 1, 3), (6, 2, 4)]], longest=0.9, fade=0.3)
    sound('hit_earth', -16, [[layer(f'hits/{two(h)}', 0, 0.7), layer('tiny/soil-steps-01', -3, p, length=0.3), layer(f'bfh/rock_falling_0{f}', -13, 1.3, delay=0.04, length=0.3)]
                             for h, p, f in [(21, 1.0, 2), (22, 0.88, 4), (27, 1.14, 6), (28, 0.94, 8)]], longest=0.5, fade=0.2)


def author_hits():
    sound('hit_flesh', -13, [[layer(f'hits/{two(h)}', 0), layer(f'bfh/hit_{two(c)}', -7, hp=900), layer(f'splat/{two(w)}', -13, hp=300)]
                             for h, c, w in [(12, 4, 1), (13, 9, 2), (16, 3, 3), (18, 5, 4), (15, 8, 5), (11, 4, 6)]], longest=0.45)
    sound('hit_blade', -13, [[layer(f'hits/{two(h)}', -2), layer(f'rpg80/blade_0{b}', -5, delay=0.0), layer(f'tiny/apple-cut-0{a}', -2), layer(f'splat/{two(w)}', -9, hp=250)]
                             for h, b, a, w in [(14, 1, 1, 2), (10, 2, 2, 4), (17, 3, 3, 5), (23, 1, 2, 7), (28, 2, 1, 8), (12, 3, 2, 1)]], longest=0.5)
    sound('hit_critical', -13, [[layer(f'hits/{two(h)}', 0, 0.8), layer(f'clash/{c}', -6), layer(f'bfh/{m}', -4), layer('sfx1/slam_02', -5, 0.8)]
                                for h, c, m in [(19, 1, 'metal_hit_02'), (22, 9, 'metal_hit_04'), (24, 10, 'hit_01')]], longest=0.8, fade=0.2)
    sound('hit_metal', -14, [[layer(f'steel/{s}', 0, event=e, length=0.55), layer(f'metal-impact/{t}', -5), layer(f'hits/{two(h)}', -6)]
                             for s, e, t, h in [('Sabre Norse Sword Blade on Blade', 0, 'thud3', 22), ('Mace Norse Sword Blade', 1, 'thud2', 27), ('Mace Katana Blade', 2, 'thud3', 28),
                                                ('Norse Sword Katana Blade on Blade', 1, 'thud2', 29), ('Mace Sabre Blade', 0, 'thud3', 21)]], longest=0.6, fade=0.2)
    sound('hit_automaton', -14, [[layer(f'tiny/metal-hammer-hit-0{h}', 0, p, length=0.6), layer(f'bfh/metal_hit_0{m}', -3), layer(f'hits/{two(b)}', -5, 0.9), layer('steam/2', -20, delay=0.03, length=0.25)]
                                 for h, p, m, b in [(1, 0.9, 2, 21), (2, 1.05, 4, 22), (1, 1.05, 5, 27), (2, 0.9, 1, 28), (1, 0.8, 3, 24)]], longest=0.65, fade=0.25)
    author_struck_materials()
    sound('cleaver_second_hit', -14, [[layer(f'hits/{two(h)}', 0, delay=0.07), layer(f'tiny/apple-cut-0{a}', -1, delay=0.07), layer(f'rpg80/blade_0{b}', -7, delay=0.07)]
                                      for h, a, b in [(14, 2, 2), (16, 3, 1), (10, 1, 3), (13, 2, 1)]], longest=0.55)
    sound('shield_bash', -13, [[layer(f'tiny/metal-hammer-hit-0{h}', -2, 0.75, length=0.5), layer(f'hits/{two(b)}', 0, 0.85), layer(f'mw/metal_slam_01', -3, p)]
                               for h, b, p in [(2, 19, 1.0), (1, 22, 0.9), (2, 24, 1.1), (1, 20, 0.95)]], longest=0.6, fade=0.2)
    sound('kill', -15, [[layer(f'hits/{two(h)}', 0, 0.75), layer(f'gear/boots-leather-jump-0{j}', -4, 0.8, 0.22), layer('rpg/inventory__cloth-heavy', -7, 0.9, 0.18), layer('rpg/inventory__armor-light', -12, 0.85, 0.24)]
                        for h, j in [(20, 1), (19, 3), (24, 1), (21, 3)]], longest=0.9, fade=0.2)
    sound('land', -18, [[layer(f'gear/boots-leather-jump-0{j}', 0, 0.9), layer(f'foot/Stone{f}', -4, 0.85), layer(f'hits/{two(h)}', -9, 0.7)]
                        for j, f, h in [(1, 'L1', 20), (3, 'R1', 21), (1, 'L3', 22)]], longest=0.45)
    sound('shield_absorb', -19, [[layer(f'bfh/glass_hit_0{g}', -4, 0.7), layer(f'mw/hammer_0{h}', -10, 0.6), layer(f'scifi/{s}', -6, 0.7)]
                                 for g, h, s in [(1, 2, '10a'), (2, 3, '10b'), (1, 4, '10c')]], longest=0.5)
    sound('perfect_dodge', -18, [[air(2600, 0.34, -3, peak_at=0.7), layer('rpg/inventory__metal-ringing', -3, p, 0.18), layer(f'bell/{b}', -9, 1.6, 0.18)]
                                 for p, b in [(1.0, 1), (1.12, 2), (0.9, 1)]], longest=0.9, fade=0.3)
    sound('interrupt', -14, [[layer('gear/sword-thermos-hit-01', 0, p), layer(f'steam/{s}', -9, 1.2, 0.02, length=0.4), layer(f'hits/{two(h)}', -3)]
                             for p, s, h in [(0.8, 1, 24), (0.9, 3, 26), (0.72, 4, 19)]], longest=0.7, fade=0.2)
    sound('zone_tick', -22, [[layer(f'scifi/{s}', 0, 0.8), layer(f'bfh/hit_{two(h)}', -6)] for s, h in [('14a', 5), ('14b', 9), ('14c', 11)]], longest=0.4)


def author_steps():
    sound('step_cobble', -25, [[layer(f'foot/Stone{s}', 0, trim), layer(f'gear/boots-leather-step-0{b}', -3)]
                               for s, trim, b in [('L1', 1.0, 1), ('R1', 1.0, 2), ('L2', 1.0, 3), ('R2', 1.0, 4), ('L3', 0.96, 1), ('R3', 0.96, 2)]], longest=0.32)
    sound('step_grass', -26, [[layer(f'foot/Sand{s}', 0, 0.9, lp=6500), layer(f'gear/boots-leather-step-0{b}', -2, 0.9)]
                              for s, b in [('L1', 3), ('R1', 4), ('L2', 1), ('R2', 2), ('L3', 3), ('R3', 4)]], longest=0.34)
    sound('step_grate', -25, [[layer(f'plate/{p}', 0), layer(f'gear/boots-leather-step-0{b}', -3), layer(f'mw/{m}', -13, 0.8, 0.01)]
                              for p, b, m in [('03', 1, 'metal_sheet_01'), ('08', 2, 'metal_sheet_02'), ('17', 3, 'keys_01'), ('21', 4, 'metal_sheet_01'), ('24', 1, 'metal_sheet_02')]], longest=0.35)


def author_abilities():
    sound('cast_twin_arc', -17, [[layer(f'rpg/battle__sword-unsheathe{u}', -4), air(1700, 0.24, -1, 0.05), air(2300, 0.26, -1, 0.22), layer('swish/7', 0, 0.9, 0.05), layer('swish/9', 0, 0.9, 0.22)] for u in (2, 4, 5)], fade=0.15)
    sound('cast_shadowstep', -17, [[layer(f'rpg/NPC__shade__shade{s}', -5, 0.8), air(700, 0.45, 0, peak_at=0.75), layer(f'scifi/{z}', -10, 0.5)] for s, z in [(1, '08a'), (3, '08b'), (14, '08a')]], longest=0.9, fade=0.2)
    sound('skill_spin', -17, [[air(1300, 0.26, 0), air(1500, 0.26, 0, 0.17), air(1400, 0.26, 0, 0.34), air(1700, 0.30, 0, 0.51), layer(f'swish/{s}', -2, 0.8), layer('swish/8', -3, 0.8, 0.34), layer(f'sword/{b}', -13, 0.7)]
                              for s, b in [(3, 8), (7, 5), (9, 10)]], longest=1.0, fade=0.15)
    sound('cast_phantom_guard', -17, [[layer('arms/Dagger Draw Fast', -2, event=e, length=0.5), layer(f'rpg/NPC__shade__shade{s}', -8, 1.1), air(1500, 0.3, -5)] for e, s in [(0, 2), (1, 4), (2, 5)]], longest=0.9, fade=0.2)
    sound('cast_eclipse_dance', -16, [[layer(f'rpg/battle__spell', -2, p, length=1.4), layer(f'rpg/battle__sword-unsheathe{u}', -5, 0.8), layer('sfx1/gong_02', -6, 0.7)] for p, u in [(1.0, ''), (0.92, 3), (1.08, 4)]], longest=1.5, fade=0.4)
    sound('skill_charge', -16, [[layer(f'steam/{s}', -7, 1.1, length=0.35), layer('sfx1/slam_06', -2, 0.8, 0.12), air(900, 0.34, 0, 0.1), layer('winch/7', -10, 1.2, start=0.3, length=0.35)] for s in (1, 3, 4)], longest=0.9, fade=0.2)
    sound('skill_guard', -16, [[layer(f'mw/metal_close_01', 0, p), layer('tiny/metal-hammer-hit-02', -4, 0.6, 0.05, length=0.9), layer('rpg80/chain_02', -13, 0.8)] for p in (0.8, 0.72, 0.88)], longest=1.1, fade=0.4)
    sound('skill_vent', -17, [[layer(f'steam/{s}', 0, 0.75, length=0.9), layer('boiler/generator_loop', -4, 1.4, start=st, length=0.8, fade=0.3), layer('sfx1/slam_02', -4, 0.9)] for s, st in [(2, 2.0), (4, 6.0), (5, 11.0)]], longest=1.2, fade=0.4)
    sound('skill_leap', -17, [[layer(f'steam/{s}', -5, 0.9, length=0.4), air(650, 0.5, 0, 0.04, 0.35), layer('sfx1/slam_03', -4, 0.7), layer('rpg/inventory__chainmail2', -12)] for s in (1, 2, 5)], longest=0.8, fade=0.2)
    sound('skill_empower', -16, [[layer('winch/8', -3, 1.1, start=st, length=0.9), layer('sfx1/gong_02', -1, p), layer('steam/3', -10, 0.7, 0.35, length=0.8), layer('mw/metal_slam_01', -3, 0.7, 0.4)] for st, p in [(0.2, 0.7), (0.8, 0.62), (1.4, 0.78)]], longest=1.5, fade=0.5)
    sound('skill_heal', -18, [[layer(f'rpg/battle__magic1', 0, p), layer(f'bell/{b}', -8, 1.5), layer('scifi/22b', -16, 0.8, 0.1)] for p, b in [(1.0, 2), (1.1, 3), (0.92, 4)]], longest=1.2, fade=0.4)
    sound('cast_aether_infusion', -18, [[layer(f'rpg80/spell_01', -2, p), layer('rpg/battle__magic1', -6, 1.35 * p, 0.08), layer('rpg/inventory__bubble3', -9, 1.2)] for p in (1.0, 1.1, 0.9)], longest=1.0, fade=0.3)
    sound('cast_beacon', -18, [[layer(f'bell/{b}', 0, p), layer('mw/lock_open_01', -10, 1.0), layer('tiny/match-light-01', -7, 0.9, 0.12, length=0.6), layer('rpg/battle__magic1', -8, 0.75, 0.15)] for b, p in [(4, 1.0), (2, 0.9), (4, 1.12)]], longest=1.5, fade=0.5)
    sound('cast_ward', -17, [[layer('bfh/glass_hit_02', -9, 0.6), layer(f'rpg80/spell_02', -3, p), layer('sfx1/gong_01', -8, 1.3), air(1000, 0.4, -4)] for p in (0.7, 0.78, 0.62)], longest=1.1, fade=0.4)
    sound('skill_heal_area', -17, [[layer('rpg/battle__spell', -5, 1.5), layer('rpg/battle__magic1', 0, p), layer('rpg/battle__magic1', -4, p * 1.5, 0.16), layer(f'bell/{b}', -5, 1.2, 0.05)] for p, b in [(0.8, 4), (0.72, 2), (0.86, 3)]], longest=1.7, fade=0.5)
    sound('skill_shot', -14, [[layer(f'bang/{c}', 0), layer(f'scifi/{z}', -7, 0.8), layer('steam/1', -14, 1.3, 0.04, length=0.45), layer(f'bang/shot_0{k}', -3)] for c, z, k in [('cannon_03', '22a', 1), ('cannon_05', '22b', 2), ('cannon_01', '22a', 3)]], longest=0.95, fade=0.3)
    sound('cast_drone', -19, [[layer('gear/belt-buckle-01', -8), layer(f'mw/keys_0{k}', -8, 0.9), layer('winch/2', -2, 1.5, 0.1, length=0.6), layer('scifi/16a', -8, 1.2, 0.2, start=0.4, length=0.9)] for k in (2, 3, 6)], longest=1.2, fade=0.35)
    sound('skill_backjump', -18, [[layer(f'steam/{s}', -4, 1.2, length=0.4), air(1200, 0.42, 0, 0.02, 0.35), layer(f'gear/boots-leather-jump-0{j}', -5)] for s, j in [(1, 1), (4, 3), (3, 1)]], longest=0.65, fade=0.15)
    sound('cast_concussive', -15, [[layer('sfx1/slam_02', 0, p), layer('scifi/15b', -3, 0.6), layer('steam/2', -10, 0.6, 0.05, length=0.7), layer('sfx2/thunder_01', -5, 1.3, start=0.2, length=1.0)] for p in (0.7, 0.62, 0.78)], longest=1.2, fade=0.4)
    sound('cast_barrage', -16, [[layer('winch/9', -3, 1.6, start=st, length=0.5), layer('steam/5', -6, 1.4, 0.2, length=0.5), layer(f'bang/shot_0{k}', 0, 0.9, 0.42)] for st, k in [(0.3, 1), (0.9, 3), (1.6, 2)]], longest=0.95, fade=0.2)
    sound('cast_great_arc', -16, [[layer('arms/Katana Draw Fast', -4, event=e, length=0.7), air(850, 0.42, 0, 0.12), air(1900, 0.30, -5, 0.2), layer('swish/7', 0, 0.65, 0.14)] for e in (0, 1, 2)], longest=0.95, fade=0.2)
    sound('cast_spirit_call', -16, [[layer('troll/troll-roars_0', -7, 0.55, event=e, length=0.9, lp=1800), layer('rpg/battle__spell', -3, p, length=1.2), air(700, 0.8, -4, peak_at=0.6), layer('sfx1/gong_01', -9, 0.5, 0.12)] for e, p in [(0, 0.7), (1, 0.64), (2, 0.76)]], longest=1.5, fade=0.5)
    sound('cast_iron_stance', -18, [[layer('arms/Katana Sheath Fast', 0, event=e, length=0.6), layer('sfx1/gong_01', -8, 0.55, 0.2)] for e in (0, 1, 2)], longest=1.4, fade=0.6)
    sound('cast_cloud_path', -17, [[layer('gust/whoosh2_0', -1, p, start=st, length=0.6, swell=0.4), layer(f'steam/{s}', -6, 0.8, length=0.4), air(1500, 0.34, -2, 0.16), layer('swish/7', 0, 0.7, 0.18), layer(f'sword/{b}', -8, 0.75, 0.24, length=0.5)] for p, st, s, b in [(1.2, 0.8, 1, 8), (1.35, 1.6, 3, 10), (1.1, 2.4, 4, 5)]], longest=0.85, fade=0.25)
    sound('cast_sky_seal', -16, [[layer(f'steam/{s}', 0, 0.6, length=0.9), layer('gust/whoosh2_0', -2, p, start=st, length=0.7, swell=0.5), layer('arms/Katana Draw Fast', -5, event=e, delay=0.12, length=0.6), layer('sfx1/slam_02', -6, 0.7), layer('rpg/battle__spell', -9, 0.7, length=1.0)] for s, p, st, e in [(1, 0.9, 0.8, 0), (3, 1.0, 1.6, 1), (4, 0.84, 2.4, 2)]], longest=1.3, fade=0.4)
    sound('impact_blade', -15, [[air(1900, 0.22, 0), layer(f'swish/{s}', 0, 0.85), layer(f'gear/sword-knife-clash-{c}', -8, 0.8, 0.06), layer(f'hits/{two(h)}', -5, 0.85, 0.06)] for s, c, h in [(3, '08', 14), (7, '16', 16), (8, '27', 23), (9, '33', 28)]], longest=0.6, fade=0.15)
    sound('impact_hammer', -12, [[layer(f'tiny/metal-hammer-hit-0{h}', 0, 0.55, length=0.9), layer(f'hits/{two(b)}', 0, 0.65), layer(f'steam/{s}', -13, 0.9, 0.04, length=0.5), layer(f'bfh/rock_breaking_0{r}', -8)] for h, b, s, r in [(2, 19, 1, 1), (1, 22, 3, 3), (2, 24, 4, 1)]], longest=1.0, fade=0.35)
    sound('impact_quake', -12, [[layer(f'bang/{c}', 0, 0.55), layer(f'bfh/rock_breaking_0{r}', -4, 0.8, 0.03), layer(f'bfh/rock_falling_0{f}', -8, 0.9, 0.22), layer('sfx2/thunder_01', -5, 1.0, start=0.2, length=1.5)] for c, r, f in [('cannon_01', 1, 1), ('cannon_04', 2, 3), ('cannon_05', 3, 9)]], longest=1.8, fade=0.7)
    sound('impact_shield', -16, [[layer('sfx1/gong_02', -1, p), layer('bfh/glass_hit_01', -9, 0.6), layer('tiny/metal-hammer-hit-02', -7, 0.7, length=0.7)] for p in (0.9, 0.82, 1.0)], longest=1.0, fade=0.4)
    sound('impact_aether', -15, [[layer(f'scifi/{s}', -4, 0.7), layer(f'bang/{b}', 0), layer(f'rpg80/spell_fire_07', -6, 0.9)] for s, b in [('15a', 'bang_05'), ('15c', 'bang_02'), ('08a', 'bang_01')]], longest=0.9, fade=0.35)
    sound('impact_mending', -19, [[layer('rpg/battle__magic1', 0, p), layer(f'rpg/inventory__coin{c}', -18, 0.7, 0.05)] for p, c in [(1.25, 3), (1.4, ''), (1.12, 3)]], longest=0.9, fade=0.35)


def author_voices():
    voice = dict(hp=90)
    sound('voice_male_effort', -19, [[layer(f'him/attack{k}', **voice)] for k in (0, 1, 2, 3, 4, 5, 7, 8)], longest=0.6)
    sound('voice_male_shout', -17, [[layer(f'him/attackbig{k}', **voice)] for k in (2, 3, 4, 5)], longest=0.9, fade=0.12)
    sound('voice_male_pain', -18, [[layer(f'him/hurt{k}', **voice)] for k in (0, 1, 2, 3, 4, 6, 8, 9)], longest=0.6)
    sound('voice_male_death', -17, [[layer('him/death1', **voice)], [layer('him/death0', length=1.6, **voice)], [layer('strain/15', 0, 0.95, **voice)]], longest=1.8, fade=0.3)
    sound('voice_female_effort', -19, [[layer(f'her/Type {t}__{n}', **voice)] for t, n in [(2, 'attack1'), (2, 'attack2'), (2, 'attack3'), (2, 'jump1'), (2, 'jump2'), (2, 'jump3')]], longest=0.6)
    sound('voice_female_shout', -17, [[layer(f'her/Type 3__attack{k}', **voice)] for k in (1, 2, 3)], longest=1.0, fade=0.12)
    sound('voice_female_pain', -18, [[layer(f'her/Type {t}__damaged{k}', **voice)] for t in (2, 3) for k in (1, 2, 3)], longest=0.7)
    sound('voice_female_death', -17, [[layer('her/Type 2__damaged3', 0, 0.86, **voice)], [layer('her/Type 3__damaged2', 0, 0.86, **voice)], [layer('her/Type 3__damaged1', 0, 0.82, **voice)]], longest=1.4, fade=0.3)


def foe(name, attack, pain, death, longest=1.0):
    sound(f'foe_{name}_attack', -18, attack, longest=longest, fade=0.12)
    sound(f'foe_{name}_pain', -19, pain, longest=0.7, fade=0.1)
    sound(f'foe_{name}_death', -17, death, longest=1.6, fade=0.3)


def author_foes():
    foe('ash',
        [[layer(f'growl/{g}', -2, 0.62, lp=3500), layer(f'steam/{s}', -10, 0.9, length=0.5), layer('winch/7', -10, 0.9, start=st, length=0.5)] for g, s, st in [(3, 1, 0.3), (5, 2, 0.7), (8, 4, 1.0)]],
        [[layer(f'mw/metal_hit_0{m}', -2, 0.7), layer(f'steam/{s}', -5, 1.3, length=0.3), layer(f'growl/{g}', -7, 0.7)] for m, s, g in [(1, 1, 1), (3, 3, 2), (5, 4, 4)]],
        [[layer(f'bfh/metal_falling_0{m}', 0, 0.75, 0.1), layer(f'steam/{s}', -3, 0.6, length=1.1), layer(f'growl/{g}', -4, 0.55)] for m, s, g in [(1, 2, 8), (2, 4, 7), (1, 5, 6)]])
    foe('covenant',
        [[layer(f'strain/{two(k)}', 0, 0.82), layer(f'rpg/NPC__shade__shade{s}', -9, 0.8)] for k, s in [(5, 2), (4, 4), (10, 14)]],
        [[layer(f'strain/{two(k)}', 0, 0.86)] for k in (1, 6, 8, 12)],
        [[layer(f'strain/{two(k)}', 0, 0.75), layer(f'rpg/NPC__shade__shade{s}', -5, 0.8, 0.12)] for k, s in [(15, 11), (13, 13), (9, 12)]])
    foe('chrono',
        [[layer(f'rpg/NPC__shade__shade{s}', 0, 0.9), layer(f'scifi/{z}', -12, 0.7)] for s, z in [(1, '02a'), (3, '02c'), (5, '02d')]],
        [[layer(f'rpg/NPC__shade__shade{s}', 0, 1.2), layer(f'bfh/glass_hit_0{g}', -12, 0.8)] for s, g in [(2, 1), (4, 2), (14, 1)]],
        [[layer(f'rpg/NPC__shade__shade{s}', 0, 0.8), layer(f'bfh/glass_breaking_0{g}', -9, 0.7), layer('ghost/05', -6)] for s, g in [(11, 1), (12, 3), (13, 6)]])
    foe('mire',
        [[layer(f'rpg/NPC__gutteral beast__mnstr{m}', 0, 0.85), layer(f'cr2/slime_0{s}', -9, 0.8)] for m, s in [(4, 1), (6, 2), (9, 4), (13, 7)]],
        [[layer(f'rpg/NPC__gutteral beast__mnstr{m}', 0, 1.0), layer(f'cr2/slime_0{s}', -7)] for m, s in [(1, 3), (3, 1), (15, 4)]],
        [[layer(f'rpg/NPC__gutteral beast__mnstr{m}', 0, 0.72), layer(f'splat/{two(s)}', -5, 0.7, 0.1), layer('rpg/inventory__bubble3', -8, 0.7, 0.3)] for m, s in [(5, 2), (11, 5), (14, 7)]])
    foe('rust',
        [[layer(f'goblin/{g}', 0, 0.85)] for g in (3, 4, 12, 15)],
        [[layer(f'goblin/{g}', 0, 0.92)] for g in (1, 5, 6, 7, 11)],
        [[layer(f'goblin/{g}', 0, 0.75), layer('rpg/inventory__armor-light', -9, 0.8, 0.2)] for g in (9, 4, 12)])
    foe('sky',
        [[layer(f'cr2/human_0{h}', 0, 0.95)] for h in (1, 3, 4, 7)],
        [[layer(f'strain/{two(k)}', 0, 1.08)] for k in (2, 7, 11, 3)],
        [[layer(f'strain/{two(k)}', 0, 0.98), layer('rpg/inventory__cloth-heavy', -6, 0.8, 0.25)] for k in (10, 5, 13)])
    sound('titan_roar', -12, [[layer('worm/monster_roar', 0, p, length=3.6), layer('troll/troll-roars_0', -4, 0.5 * p, event=e, length=1.7), layer('whistle/steam_whistle', -10, 0.45, length=1.6), layer('boiler/generator_loop', -5, 0.8, start=4, length=3.0, fade=0.8)] for p, e in [(1.0, 0), (0.88, 2), (1.1, 3)]], longest=3.8, fade=1.2, floor=TITAN_BASS_HZ)
    sound('titan_step', -12, [[layer(f'bang/{c}', 0, 0.42), layer('mw/metal_slam_01', -4, 0.45, 0.02), layer(f'bfh/rock_falling_0{r}', -8, 0.8, 0.15), layer('winch/5', -13, 0.6, 0.25, length=0.9)] for c, r in [('cannon_01', 1), ('cannon_04', 3), ('cannon_02', 9)]], longest=2.0, fade=0.8, floor=TITAN_BASS_HZ)
    sound('titan_break', -12, [[layer(f'bfh/metal_falling_01', 0, p), layer('mw/metal_falling_01', -5, 0.8, 0.15), layer('bang/cannon_01', 0, 0.6), layer('steam/4', -8, 0.6, 0.1, length=1.4)] for p in (0.6, 0.52, 0.68)], longest=2.4, fade=0.8, floor=TITAN_BASS_HZ)
    sound('quest_done', -18, [[layer('bell/4', 0, 1.0), layer('bell/2', -3, 1.26, 0.12), layer('bell/3', -3, 1.5, 0.24)], [layer('bell/4', 0, 0.94), layer('bell/2', -3, 1.18, 0.12), layer('bell/3', -3, 1.41, 0.24)], [layer('bell/4', 0, 1.06), layer('bell/2', -3, 1.34, 0.12), layer('bell/3', -3, 1.59, 0.24)]], longest=2.0, fade=0.7)
    sound('level_up', -16, [[layer('sfx1/gong_01', -3, 0.8), layer('rpg/battle__magic1', -4, p), layer('bell/4', -3, p, 0.1), layer('bell/2', -4, 1.5 * p, 0.25), layer('steam/3', -14, 0.7, 0.1, length=0.9)] for p in (1.0, 0.94, 1.06)], longest=2.2, fade=0.8)


def author_ground():
    sound('step_wood', -25, [[layer(f'mw/wood_hit_{two(w)}', -2, p, lp=3800, length=0.16), layer(f'gear/boots-leather-step-0{b}', 0), layer(f'foot/Stone{f}', -9, 0.75, lp=2500)]
                             for w, p, b, f in [(1, 0.70, 1, 'L1'), (3, 0.75, 2, 'R1'), (4, 0.68, 3, 'L2'), (6, 0.72, 4, 'R2'), (8, 0.78, 1, 'L3'), (9, 0.66, 2, 'R3')]], longest=0.32)
    sound('step_dirt', -25, [[layer(f'foot/Sand{s}', 0), layer(f'foot/Stone{s}', -8, 0.85), layer(f'gear/boots-leather-step-0{b}', -4, 0.95)]
                             for s, b in [('L1', 1), ('R1', 2), ('L2', 3), ('R2', 4), ('L3', 2), ('R3', 1)]], longest=0.34)
    sound('step_water', -23, [[layer(f'wet/splash_{two(w)}', 0, p, length=0.42), layer(f'tiny/mud-steps-0{m}', -7, 1.0, length=0.35), layer(f'gear/boots-leather-step-0{b}', -10)]
                              for w, p, m, b in [(6, 1.0, 1, 1), (8, 1.1, 2, 2), (15, 1.0, 3, 3), (14, 1.05, 4, 4), (13, 1.15, 5, 1)]], longest=0.45, fade=0.12)
    sound('step_automaton', -23, [[layer(f'plate/{p}', 0, 0.62), layer(f'mw/hammer_0{h}', -5, 0.55, length=0.3), layer(f'steam/{s}', -17, 1.4, 0.05, length=0.16), layer('mw/keys_01', -18, 0.7, 0.03)]
                                  for p, h, s in [('09', 1, 1), ('10', 2, 3), ('11', 3, 4), ('23', 4, 1), ('25', 2, 5)]], longest=0.42, fade=0.1)
    sound('walker_step', -13, [[layer(f'bang/{c}', 0, 0.5, lp=2500), layer('mw/metal_slam_01', -3, p, 0.015), layer(f'winch/{w}', -11, 0.7, 0.18, start=0.2, length=0.8), layer(f'steam/{s}', -9, 0.75, 0.2, length=0.8)]
                               for c, p, w, s in [('cannon_01', 0.6, 5, 2), ('cannon_02', 0.55, 6, 4), ('cannon_04', 0.65, 7, 3)]], longest=1.6, fade=0.4, floor=35.0)


def author_guns():
    sound('rifle_shot', -15, [[layer('rifle/mosin', -2, p, start=st, length=0.5, hp=90, fade=0.25), layer(f'bang/shot_0{k}', -3), layer(f'hits/{two(h)}', -7, 0.8), layer('steam/1', -17, 1.5, 0.03, length=0.2), layer('mw/lock_open_01', -17, 1.2, 0.16, length=0.12)]
                              for p, st, k, h in [(1.0, 0.2, 1, 19), (1.05, 3.45, 2, 22), (0.97, 5.95, 3, 24), (1.03, 8.7, 1, 26), (0.94, 3.45, 3, 20)]], longest=0.42, fade=0.15)
    sound('rifle_vent', -20, [[layer('reload/assaultriflereload1_0', 0, p, length=0.5), layer(f'steam/{s}', -8, 0.9, 0.06, length=0.45, lp=7000)] for p, s in [(1.0, 1), (0.93, 3), (1.07, 4)]], longest=0.65, fade=0.2)
    sound('grenade_blast', -11, [[layer('chunky/Chunky Explosion', -4, p, length=2.0, hp=90, fade=0.8), layer(f'bang/{c}', 0), layer(f'bang/{c}', 0, 1.5, hp=1200), layer('steam/2', -7, 0.6, 0.02, length=0.9, lp=6000), layer(f'bfh/rock_breaking_0{b}', -3, 0.9, 0.03, hp=300), layer(f'bfh/rock_falling_0{r}', -5, 1.0, 0.25, hp=300), layer(f'bfh/metal_falling_0{m}', -11, 1.2, 0.35)]
                                 for p, c, b, r, m in [(1.0, 'cannon_03', 1, 1, 2), (0.9, 'cannon_05', 2, 4, 4), (1.1, 'cannon_02', 3, 6, 5)]], longest=2.1, fade=0.8)
    loop('grenade_fuse_loop', 1.2, 0.15, [layer('bang/fw_loop', 0, 0.8, start=2.0, length=2.0, hp=500, lp=7000), layer('fuse/fuse', -6, 0.6, hp=700, lp=6000)], hp=300.0)


def author_warnings():
    sound('telegraph_warn', -17, [[layer('winch/3', -5, 0.7 * p, start=0.3, length=0.6, lp=6000), layer(f'steam/{s}', -5, 0.8, 0.1, length=0.55, lp=4500, swell=0.8), layer('sfx1/gong_02', -1, 1.2 * p, length=0.6)] for p, s in [(1.3, 2), (1.4, 4), (1.2, 5)]], longest=0.8, fade=0.2)
    sound('telegraph_boss', -13, [[layer('horn/theircoming3', 0, p, length=1.8, hp=350, fade=0.6), layer('horn/theircoming3', -8, p, length=1.8, fade=0.6), layer('whistle/steam_whistle', -3, 0.5 * p, length=1.5, lp=5000, fade=0.5), layer('sfx1/gong_01', -5, 0.6), layer('winch/5', -12, 0.8, start=0.2, length=1.0)] for p in (1.35, 1.25, 1.45)], longest=1.9, fade=0.6)
    sound('warn_charge', -16, [[layer('winch/9', -3, 1.5, start=st, length=0.55), layer(f'steam/{s}', -4, 0.7, 0.08, length=0.6, lp=4500, swell=0.85), layer(f'plate/{a}', -5, 0.6), layer(f'plate/{b}', -4, 0.6, 0.22)] for st, s, a, b in [(0.3, 2, '09', '10'), (0.9, 4, '11', '23'), (1.6, 5, '25', '09')]], longest=0.8, fade=0.12)
    sound('warn_leap', -17, [[layer(f'gear/quiver-leather-squeeze-{two(q)}', -4, 0.7), layer(f'steam/{s}', -7, 1.0, 0.15, length=0.3, lp=6000), air(1000, 0.55, 0, 0.18, 0.4)] for q, s in [(3, 1), (7, 3), (11, 4)]], longest=0.75, fade=0.15)
    sound('warn_trap', -19, [[layer(f'winch/{w}', -3, 1.7, start=0.2, length=0.4), layer('tiny/handcuffs-metal-lock-01', 0, p, 0.32), layer('mw/metal_close_01', -7, 1.3, 0.34)] for w, p in [(7, 0.8), (8, 0.7), (9, 0.9)]], longest=0.75, fade=0.15)
    sound('warn_blink', -18, [[layer(f'scifi/{z}', -3, 0.7), layer(f'rpg/NPC__shade__shade{s}', -7, 1.3), air(1700, 0.5, -3, 0.0, 0.85)] for z, s in [('08a', 2), ('08b', 4), ('16b', 5)]], longest=0.8, fade=0.12)
    sound('warn_summon', -16, [[layer('horn/theircoming3', 0, p, length=0.9, hp=400, fade=0.4), layer(f'mw/hammer_0{h}', -5, 0.6), layer(f'mw/hammer_0{h}', -5, 0.6, 0.25)] for p, h in [(2.0, 1), (1.85, 2), (2.15, 3)]], longest=1.1, fade=0.35)
    sound('warn_barrage', -17, [[layer(f'bang/{f}', 0, p, length=0.8), layer('winch/2', -9, 1.6, length=0.35), layer('tiny/tin-whistle-whoosh-01', -9, 0.8, 0.1)] for f, p in [('fw_01', 1.0), ('fw_03', 1.0), ('fw_05', 0.9)]], longest=0.95, fade=0.3)
    sound('warn_rally', -17, [[layer(f'tiny/metal-hammer-hit-0{h}', 0, 0.7, length=0.4), layer(f'tiny/metal-hammer-hit-0{h}', -1, 0.75, 0.2, length=0.4), layer('arms/Dagger Draw Fast', -9, length=0.4)] for h in (1, 2)] + [[layer('sfx1/gong_02', 0, 1.1, length=0.8), layer('tiny/metal-hammer-hit-02', -4, 0.8, 0.2, length=0.4)]], longest=0.8, fade=0.2)
    sound('warn_mend', -20, [[layer('wet/bubble_01', 0, p), layer(f'steam/{s}', -9, 0.8, 0.1, length=0.6), layer(f'bell/{b}', -10, 0.8, 0.1)] for p, s, b in [(1.0, 1, 1), (0.85, 3, 2), (1.15, 4, 3)]], longest=0.9, fade=0.3)
    sound('foe_slam', -14, [[layer(f'bang/{c}', -1, 0.75), layer(f'steam/{s}', -5, 0.8, 0.02, length=0.7), layer(f'bfh/rock_breaking_0{r}', -4, 0.9, 0.01), layer(f'hits/{two(h)}', -2, 0.65)] for c, s, r, h in [('cannon_01', 2, 1, 19), ('cannon_02', 4, 2, 22), ('cannon_04', 5, 3, 24)]], longest=1.1, fade=0.35)
    sound('foe_blink', -17, [[air(1500, 0.3, 0, 0.0, 0.15), layer(f'scifi/{z}', -5, 0.8), layer(f'bang/{b}', -7, 0.8)] for z, b in [('15a', 'bang_01'), ('15c', 'bang_02'), ('10b', 'bang_05')]], longest=0.7, fade=0.25)


def author_rewards():
    sound('coins', -23, [[layer(f'purse/coins-shake-0{c}', -5, 0.8, lp=9000), layer(f'rpg80/item_coins_0{k}', 0)] for c, k in [(1, 1), (3, 3), (4, 2), (7, 1), (8, 3)]], longest=0.6, fade=0.2)
    sound('item_gained', -22, [[layer('rpg/inventory__cloth', -3), layer(f'gear/belt-buckle-0{b}', -2, 1.0, 0.09), layer(f'bell/{d}', -12, 1.3, 0.12)] for b, d in [(1, 1), (3, 2), (5, 3)]], longest=0.75, fade=0.3)
    sound('legendary_found', -16, [[layer('sfx1/gong_01', -2, p), layer('rpg/battle__spell', -7, 1.2 * p, 0.05, length=1.6), layer('bell/4', -4, p, 0.15), layer('bell/2', -5, 1.33 * p, 0.32), layer('bell/3', -4, 2.0 * p, 0.5), layer('gold/gold_sack', -14, 0.9, 0.2)] for p in (1.0, 0.94, 1.06)], longest=2.4, fade=1.0)
    sound('chest_open', -18, [[layer('chest/open chest_0', 0, p, length=1.7), layer('gold/gold_sack', -7, 0.9, 0.7, length=1.2), layer('steam/3', -13, 0.9, 0.05, length=0.6)] for p in (1.0, 0.92, 1.08)], longest=2.1, fade=0.5)
    sound('quest_started', -20, [[layer(f'page/{k}', 0), layer('bell/4', -8, p, 0.2), layer('bell/2', -9, 1.2 * p, 0.38)] for k, p in [(4, 1.0), (8, 0.95), (6, 1.05)]], longest=1.3, fade=0.5)
    sound('event_started', -17, [[layer('horn/theircoming3', -2, p, length=1.1, hp=350, fade=0.5), layer('sfx1/bell_01', -3, 0.8), layer('sfx1/bell_01', -5, 0.8, 0.45)] for p in (1.6, 1.5, 1.7)], longest=1.7, fade=0.6)
    sound('event_failed', -17, [[layer('sfx1/gong_01', 0, p), layer('horn/theircoming3', -5, 0.8 * p, length=1.5, fade=0.8), layer('steam/2', -13, 0.5, 0.2, length=1.2)] for p in (0.55, 0.5, 0.6)], longest=2.2, fade=0.9)


def author_titan_events():
    sound('titan_kneel', -11, [[layer('bang/cannon_01', 0, 0.38 * p), layer(f'bfh/rock_breaking_0{r}', -3, 0.5 * p, 0.02), layer('mw/metal_slam_01', -4, 0.34 * p, 0.05), layer(f'bfh/metal_falling_0{m}', -7, 0.6 * p, 0.22), layer(f'bfh/rock_falling_0{f}', -8, 0.7, 0.4)] for p, r, m, f in [(1.0, 1, 2, 1), (0.9, 2, 4, 2), (1.1, 1, 1, 9)]], longest=3.2, fade=1.0, floor=TITAN_BASS_HZ)
    sound('titan_rise', -13, [[layer('winch/5', -4, 0.45 * p, length=2.0, fade=0.5), layer('boiler/generator_loop', -6, 0.7 * p, start=4, length=2.6, fade=0.8), layer('steam/4', -6, 0.55, 0.9, length=1.6), layer('troll/troll-roars_0', -3, 0.55 * p, 1.1, event=e, length=1.5), layer('mw/metal_slam_01', -8, 0.45, 1.6)] for p, e in [(1.0, 0), (0.9, 2), (1.1, 3)]], longest=3.4, fade=0.9, floor=TITAN_BASS_HZ)
    sound('trial_success', -15, [[layer('bang/cannon_01', -6, 0.6), layer('bell/4', -2, p), layer('bell/2', -3, 1.26 * p, 0.14), layer('bell/3', -2, 1.5 * p, 0.28), layer('bell/4', 0, 2.0 * p, 0.44), layer('sfx1/bell_01', -6, 1.2 * p, 0.3), layer('sfx1/gong_01', -9, 1.4 * p, 0.44)] for p in (1.0, 0.94, 1.06)], longest=2.6, fade=1.0)
    sound('trial_failure', -15, [[layer('sfx1/gong_01', 0, 0.5 * p), layer('sfx1/bell_01', -5, 0.5 * p), layer('sfx1/gong_01', -2, 0.38 * p, 0.55), layer('bfh/rock_breaking_01', -10, 0.5, 0.55), layer('steam/2', -12, 0.45, 0.6, length=1.4)] for p in (1.0, 0.93, 1.07)], longest=2.8, fade=1.1)


def author_interface():
    sound('ui_menu_open', -25, [[layer(f'page/{k}', 0, start=st), layer('mw/lock_open_01', -8, 1.1)] for k, st in [(8, 0.12), (4, 0.06), (2, 0.0)]], longest=0.6, fade=0.2)
    sound('ui_menu_close', -26, [[layer(f'page/{k}', 0, 1.1), layer(f'rpg80/book_0{b}', -6, 1.1)] for k, b in [(6, 1), (5, 2), (4, 3)]], longest=0.5, fade=0.2)
    sound('ui_unlock', -21, [[layer('tiny/keyhole-lockbox-turn-01', 0, p), layer('winch/2', -8, 1.8, length=0.3), layer('bell/3', -8, p, 0.18), layer(f'steam/{s}', -18, 1.4, 0.15, length=0.3)] for p, s in [(1.0, 1), (0.93, 3), (1.07, 4)]], longest=0.9, fade=0.4)


def author_surroundings():
    loop('loop_world', 32.0, 2.5, [layer('windy/windy_ambiance_0', 0, start=40.0, length=36.0, hp=90), layer('wind/wind2', -3, start=8.0, length=27.0, hp=500), layer('wind/wind4', -3, 1.5, start=20.0, length=23.0, hp=900)])
    loop('loop_city', 32.0, 2.0, [layer('crowd/crowd_shouting_0', -2, 0.92, start=1.0, length=26.0, hp=150, lp=5000), layer('boat/steamboat_engine', -9, start=0.3, length=6.5), layer('boiler/generator_loop', -8, start=2.0, length=19.0), layer('loops/machine_08', -13), layer('windy/windy_ambiance_0', -9, start=100.0, length=36.0)], hp=60.0)
    loop('loop_undercity', 32.0, 2.5, [layer('dungeon/dungeon_ambient_1_0', 0, start=54.0, length=37.0, lp=5000), layer('loops/water_flowing', -12, 0.8), layer('rumble/low-rumbling-176033', -20, start=2.0, length=19.0, hp=60), layer('boiler/generator_loop', -14, 0.7, start=4.0, length=21.0)], hp=40.0)
    loop('loop_rain', 24.0, 2.0, [layer('rain/amb_rain_loop_1', 0, start=10.0, length=28.0, hp=150), layer('loops/rain', -9, 0.9, hp=1200)], hp=100.0)


def author_townlife():
    sound('forge_hammer', -20, [[layer('smith/blacksmithhammer', 0, p), layer('smith/blacksmithhammer', g, p * 1.02, 0.42), layer('smith/blacksmithhammer', -3, p * 0.99, 0.84)] for p, g in [(0.9, -2), (0.82, -4), (0.97, -1), (0.87, -3)]], longest=1.5, fade=0.4)
    sound('steam_hammer', -18, [[layer('mw/metal_slam_01', -2, p, 0.12), layer(f'bang/{c}', -4, 0.6, 0.12, lp=1800), layer(f'steam/{s}', -8, 0.7, 0.22, length=0.9, lp=5000)] for p, c, s in [(0.55, 'cannon_01', 2), (0.6, 'cannon_02', 4), (0.5, 'cannon_04', 5)]], longest=1.6, fade=0.5)
    sound('shift_whistle', -17, [[layer('whistle/steam_whistle', 0, p), layer('whistle/steamwhistle_0', -4, p * 0.8)] for p in (0.62, 0.58, 0.66)], longest=3.4, fade=0.7)
    sound('tower_bell', -16, [[layer('sfx1/bell_01', 0, p, lp=2600), layer('sfx1/bell_01', -4, 1.5 * p, lp=2600), layer('sfx1/gong_01', -4, 1.6 * p, hp=120)] for p in (0.32, 0.315, 0.325)], longest=3.4, fade=1.6)
    sound('electric_arc', -21, [[layer('arc/snaploop', 0, p, start=st, length=0.9), layer(f'arc/{n}', -5, 0.9, 0.1, length=0.8, hp=300)] for p, st, n in [(1.0, 0.2, 'hit'), (0.85, 1.4, 'groundhit'), (1.1, 2.6, 'shieldhit'), (0.92, 3.6, 'teleport_1')]], longest=1.2, fade=0.35)
    sound('clockwork', -25, [[layer('tick/ticking_clock', 0, p, start=st, length=2.4), layer(f'windup/{w}', -6, 1.0, 0.5)] for p, st, w in [(1.0, 0.3, 'multiwind1'), (0.8, 2.6, 'multiwind2'), (1.25, 4.4, 'multiwind1')]], longest=2.6, fade=0.3)
    sound('town_cough', -23, [[layer('cough/old-man-cough', 0, p, start=st, length=ln, lp=6000)] for p, st, ln in [(1.0, 0.0, 1.1), (1.12, 1.15, 1.0), (0.9, 2.5, 0.9)]], longest=1.3, fade=0.2)


def author_animals():
    sound('gull_call', -20, [[layer(f'gull/{g}', 0, p, hp=700, lp=9000)] for g, p in [('Ambient 1', 0.95), ('Ambient 5', 0.95), ('Ambient 6', 0.92), ('Big Ambient 2', 0.95), ('Ambient 4', 0.9)]], longest=3.6, fade=0.4)
    sound('crow_call', -21, [[layer('crows/Crows', 0, p, start=st, length=1.6, hp=400)] for p, st in [(1.0, 0.0), (0.94, 3.0), (1.04, 5.0), (0.97, 7.0)]], longest=1.7, fade=0.4)
    sound('dog_bark', -20, [[layer('dog/montageAudio-20120706_125721', 0, p, start=st, length=ln, hp=150, lp=6000)] for p, st, ln in [(1.0, 5.9, 2.0), (0.93, 15.9, 1.1), (1.05, 16.9, 1.9), (0.97, 24.9, 1.2)]], longest=2.1, fade=0.3)
    sound('cat_meow', -24, [[layer(f'cat/{c}', 0, 1.0, hp=300)] for c in ('mewfood', 'softmew', 'mewpurr')], longest=1.8, fade=0.3)
    sound('rat_squeak', -27, [[layer('rat/montage-sfx-20130922_153659', 0, p, start=st, length=ln, lp=8000)] for p, st, ln in [(1.0, 0.45, 0.3), (1.05, 1.1, 0.6), (0.95, 1.95, 0.35)]], longest=0.7, fade=0.08)
    sound('frog_croak', -25, [[layer(f'frog/croak_0{f}', 0, p, hp=200)] for f, p in [(1, 1.0), (3, 0.95), (4, 1.0), (1, 0.85)]], longest=1.3, fade=0.2)
    sound('owl_call', -26, [[layer('owl/birdNight', 0, p, lp=1200), layer('owl/birdNight', -3, p * 0.97, 1.1, lp=1200)] for p in (0.5, 0.46, 0.53)], longest=2.6, fade=0.5)
    sound('cattle_low', -21, [[layer('yak/yak', 0, p, lp=3000)] for p in (0.5, 0.44, 0.56)], longest=1.3, fade=0.3)
    sound('sheep_bleat', -23, [[layer('sheep/sheep_baa', 0, p)] for p in (1.0, 0.88, 1.12)], longest=1.1, fade=0.2)


def author_elements():
    sound('ship_horn', -16, [[layer('horn/theircoming3', 0, p, length=2.6, hp=220, fade=1.0), layer('horn/theircoming3', -1, 1.26 * p, length=2.8, hp=300, fade=1.0), layer('horn/theircoming3', -9, p, length=2.6, fade=1.0), layer('whistle/steam_whistle', -14, 0.4, length=2.4, lp=2500, fade=0.8)] for p in (1.05, 0.98, 1.12)], longest=3.2, fade=1.2)
    sound('ship_creak', -26, [[layer(f'mw/{q}', 0, p), layer(f'winch/{w}', -12, 0.5, 0.2, start=0.2, length=0.9, lp=3000)] for q, p, w in [('wood_squeak_01', 0.6, 2), ('wood_squeak_02', 0.5, 3), ('wood_squeak_01', 0.75, 5)]], longest=1.6, fade=0.4)
    sound('thunder', -15, [[layer('storm/rain-thunder', 0, p, start=st, length=ln, hp=130, lp=4500, fade=2.0), layer('storm/rain-thunder', -9, p, start=st, length=ln, lp=200, fade=2.0), layer('sfx2/thunder_01', -8, 0.7, lp=2500)] for p, st, ln in [(1.0, 21.0, 5.0), (0.85, 24.5, 5.0), (0.92, 28.0, 5.0)]], longest=5.5, fade=2.2)
    sound('toxic_bubbles', -25, [[layer('bubble/bubbles-loop2-amp', 0, p, start=st, length=1.6), layer(f'wet/bubble_0{b}', -3, 0.6, 0.2)] for p, st, b in [(0.7, 0.2, 1), (0.6, 2.2, 2), (0.8, 4.3, 3)]], longest=2.2, fade=0.4)
    loop('loop_murmur', 24.0, 2.0, [layer('crowd/crowd_shouting_0', 0, 0.95, start=1.0, length=26.0, hp=180, lp=2600), layer('crowd/crowd_shouting_0', -3, 0.86, start=9.0, length=17.0, hp=180, lp=2000)], hp=150.0)
    loop('loop_waves', 30.0, 2.5, [layer('river/VistulaShort', -4, start=30.0, length=34.0, hp=150), *[layer(f'beach/{b}', -2, 0.8, hp=150) for b in (1, 4)]], hp=100.0)
    loop('loop_birds', 26.0, 2.0, [layer('morning/amb_morning', 0, start=2.0, length=29.0, hp=1100), layer('birds/birds-isaiah658', -8, start=1.0, length=28.5, hp=1500)], hp=900.0, evened=True)
    loop('loop_crickets', 22.0, 1.5, [layer('crickets/crickets_1', 0, start=0.2, length=11.0, hp=1500), layer('crickets/crickets_1', -6, 0.85, start=3.0, length=8.0, hp=1500)], hp=1000.0)


def author_blows():
    sound('blow_gather', -20, [[air(500, 0.5, 0, 0, 0.93), air(1800, 0.42, -4, 0.08, 0.95), layer('gust/whoosh2_0', -3, p, start=st, length=0.48, swell=0.95), layer('rpg/battle__spell', -10, 1.4 * p, start=0.1, length=0.46, swell=0.95)] for p, st in [(1.0, 0.8), (0.92, 1.6), (1.08, 2.4)]], longest=0.52, fade=0.01)
    sound('blow_finisher', -12, [[layer(f'gear/sword-knife-clash-{c}', -3, 0.7), layer(f'hits/{two(h)}', -1, 0.6), layer('sfx1/slam_02', -2, 0.7), layer('bang/cannon_01', -5, 0.8, lp=2500), air(1200, 0.5, -7, 0.14), layer('sfx1/gong_02', -12, 1.6, 0.02, length=1.0)] for c, h in [('08', 14), ('16', 16), ('27', 23)]], longest=1.3, fade=0.6)
    sound('blow_ultimate', -9, [[layer('bang/cannon_01', 0, 0.55 * p), layer('sfx1/slam_02', -2, 0.55 * p), layer(f'gear/sword-knife-clash-{c}', -5, 0.6), layer(f'bfh/{m}', -5, 0.7), layer('sfx1/gong_01', -9, 0.8 * p, length=2.2), layer('sfx2/thunder_01', -8, 0.9 * p, 0.3, hp=120, length=2.0), layer('bfh/metal_falling_01', -14, 0.8, 0.34)] for p, c, m in [(1.0, '08', 'metal_hit_01'), (0.93, '27', 'metal_hit_02'), (1.07, '33', 'metal_hit_03')]], longest=2.6, fade=1.2)


_decoded = {}


def author_paths():
    sound('blade_launch', -14, [[layer(f'swish/{s}', 0, 0.6), air(1100, 0.5, -1), layer(f'sword/{b}', -5, 0.65, length=0.8), layer('sfx1/slam_02', -7, 0.6), layer('gust/whoosh2_0', -5, 0.9, 0.08, start=1.6, length=0.7, swell=0.3)] for s, b in [(3, 8), (7, 10), (8, 5)]], longest=1.0, fade=0.4)
    sound('spirit_armor', -14, [[layer('sfx1/gong_02', -4, 0.55 * p), layer('rpg/battle__spell', -4, 0.85 * p, length=1.2), layer('sfx1/slam_06', -2, 0.55), layer('troll/troll-roars_0', -12, 0.5, 0.05, event=e, length=0.9, lp=1500), air(900, 0.6, -5, peak_at=0.25)] for p, e in [(1.0, 1), (0.93, 2), (1.07, 0)]], longest=1.6, fade=0.7)
    sound('parry_wave', -11, [[layer(f'clash/{c}', 0, 0.85), layer(f'gear/sword-knife-clash-{k}', -3, 0.75), layer('blast/explosion_1', -5, 0.7, 0.04, lp=4000), air(1000, 0.6, -4, 0.05, 0.2), layer('sfx1/gong_02', -9, 1.4, 0.02, length=1.0)] for c, k in [(1, '08'), (9, '16'), (10, '27')]], longest=1.4, fade=0.6)
    sound('storm_cut', -17, [[air(c, 0.17, -1, peak_at=0.35), layer(f'swish/{s}', -2, 1.1), layer(f'sword/{b}', -9, 1.15, length=0.25)] for c, s, b in [(2400, 13, 3), (2800, 5, 6), (2150, 2, 4), (2600, 4, 7)]], longest=0.36, fade=0.1)
    sound('steam_burst', -15, [[layer(f'steam/{s}', 0, 0.55, length=0.8), layer(f'steam/{z}', -5, 0.9, 0.05, length=0.5), layer('sfx1/slam_02', -4, 0.7), air(800, 0.45, -3, peak_at=0.15)] for s, z in [(1, 3), (2, 4), (3, 1)]], longest=1.1, fade=0.45)
    sound('steam_mark', -23, [[layer(f'steam/{s}', 0, 0.9, length=0.24, lp=6500), layer(f'rpg80/lock_0{k}', -10, 1.1)] for s, k in [(1, 1), (2, 2), (4, 3)]], longest=0.32, fade=0.12)
    sound('steam_mark_burst', -13, [[layer(f'bang/{b}', -1, 0.85), layer(f'steam/{s}', 0, 0.65, 0.01, length=0.8), layer('mw/metal_hit_04', -13, 0.6), air(1300, 0.4, -4, 0.02, 0.2)] for b, s in [('bang_03', 2), ('bang_07', 3), ('bang_01', 4)]], longest=1.2, fade=0.5)
    sound('suction', -17, [[layer('gust/whoosh2_0', 0, 0.6 * p, start=st, length=1.7, swell=0.8), air(450, 0.85, -2, 0.1, 0.9), air(900, 0.85, -3, 0.75, 0.9), layer('loops/noise_01', -9, 0.5, start=0.5, length=1.7, swell=0.85, lp=1400), layer('rpg/battle__spell', -14, 0.5, length=1.4, swell=0.8)] for p, st in [(1.0, 0.8), (0.92, 1.6), (1.1, 2.2)]], longest=1.9, fade=0.25)
    sound('steam_cloud', -18, [[layer(f'steam/{s}', 0, 0.45, length=1.7), layer(f'steam/{z}', -4, 0.55, 0.3, length=1.4), layer('boiler/generator_loop', -8, 1.3, start=st, length=1.7, hp=200, swell=0.3), layer('sfx1/slam_02', -8, 0.6)] for s, z, st in [(1, 4, 2.0), (2, 3, 6.0), (4, 1, 11.0)]], longest=2.1, fade=0.9)
    sound('fire_ignite', -19, [[layer(f'staff/{n}', 0), layer('flare/ignition', -8, p, start=0.25, length=0.7), layer('flame/flame_0', -6, 0.8, hp=80)] for n, p in [(11, 1.0), (8, 0.9), (20, 1.1)]], longest=0.8, fade=0.3)
    sound('fire_consume', -14, [[air(700, 0.3, -5, peak_at=0.9), layer(f'staff/{n}', 0, 0.9, 0.14), layer('boom/explosion2', -5, 0.9, 0.15), layer('sfx1/slam_02', -4, 0.75, 0.14)] for n in (1, 3, 9)], longest=1.1, fade=0.45)
    sound('fire_overheat', -18, [[layer('staff/5', 0, p, start=1.2, length=1.5, swell=0.93), air(1500, 0.85, -5, 0.6, 0.93), layer('flare/ignition', -8, 0.6 * p, start=0.2, length=1.4, swell=0.93), layer(f'staff/{n}', -10, 1.1)] for p, n in [(1.0, 7), (1.12, 6), (0.9, 8)]], longest=1.5, fade=0.04)
    sound('fire_blast', -11, [[layer(f'staff/{n}', 0, 0.85), layer('boom/explosions4', -2, 0.7), layer('dull/explosion_dull', -3, 0.6), layer(f'bang/{c}', -4, 0.65), layer('blaze/fire-1', -14, 1.0, 0.25, length=1.3, hp=300)] for n, c in [(17, 'cannon_01'), (19, 'cannon_04'), (13, 'cannon_02')]], longest=1.8, fade=0.9)
    sound('magma_open', -16, [[layer(f'bfh/rock_breaking_0{r}', -4, 0.5), layer('staff/25', 0, p, start=st, length=1.9, swell=0.25), layer(f'wet/bubble_0{b}', -5, 0.5, 0.25), layer('bubble/bubbles-loop1-amp', -5, 0.6, 0.45, start=3.2, length=1.5), layer('loops/water_boiling', -10, 0.5, 0.2, length=2.0)] for r, p, st, b in [(1, 0.8, 0.5, 1), (2, 0.72, 3.0, 2), (3, 0.88, 5.0, 3)]], longest=2.6, fade=1.1)
    sound('rift_tear', -12, [[layer('swish/7', -2, 0.55), layer(f'sword/{b}', -7, 0.6, length=0.7), layer(f'bfh/rock_breaking_0{r}', 0, 0.45, 0.06), layer(f'bfh/rock_falling_0{r}', -4, 0.5, 0.25), layer('sfx2/thunder_01', -5, 0.6 * p, 0.05, length=1.6), layer('staff/5', -3, 0.7 * p, 0.1, start=0.6, length=1.5, swell=0.93), layer('rumble/low-rumbling-176033', -9, 1.5, length=1.6, swell=0.8)] for b, r, p in [(8, 1, 1.0), (10, 2, 0.93), (5, 3, 1.07)]], longest=1.7, fade=0.1, floor=35.0)
    sound('rift_blast', -8, [[layer('muffled/NenadSimic - Muffled Distant Explosion', -1, 1.2 * p, length=2.5), layer('bang/cannon_01', -1, 0.45 * p), layer(f'staff/{n}', 0, 0.6), layer('blast/explosion_1', -3, 0.55 * p), layer('chunky/Chunky Explosion', -4, 0.8 * p), layer('staff/10', -7, 0.6, 0.35), layer(f'bfh/rock_falling_0{r}', -11, 0.5, 0.6), layer('blaze/fire-1', -16, 0.8, 0.9, length=2.2, hp=250)] for p, n, r in [(1.0, 17, 1), (0.92, 19, 3), (1.08, 13, 9)]], longest=4.0, fade=2.0, floor=32.0)
    sound('frost_burst', -14, [[layer(f'bfh/glass_breaking_0{g}', 0, 0.65), air(2600, 0.45, -5, peak_at=0.15), layer('sfx1/slam_02', -4, 0.7), layer(f'bell/{b}', -15, 1.8, length=0.8)] for g, b in [(1, 1), (4, 2), (6, 3)]], longest=1.2, fade=0.5)
    sound('ice_wall', -14, [[layer(f'bfh/glass_breaking_0{g}', -2, 0.45), layer(f'bfh/rock_breaking_0{r}', -3, 0.7), layer('sfx1/slam_06', 0, 0.5), layer(f'bfh/glass_falling_0{r}', -9, 0.7, 0.2), layer(f'mw/wood_cracking_0{r}', -8, 1.3)] for g, r in [(3, 1), (4, 2), (6, 3)]], longest=1.4, fade=0.5)
    sound('ice_freeze', -16, [[layer(f'mw/wood_cracking_0{c}', 0, 2.1), layer(f'mw/wood_cracking_0{c}', -4, 1.6, 0.11), layer(f'bfh/glass_hit_0{h}', -6, 0.8, 0.05), air(4200, 0.5, -6, peak_at=0.75), layer(f'bfh/glass_falling_0{c}', -12, 1.5, 0.18)] for c, h in [(1, 1), (2, 2), (3, 1)]], longest=0.9, fade=0.35)
    sound('ice_shatter', -13, [[layer(f'bfh/glass_breaking_0{g}', 0, 0.9), layer(f'bfh/glass_falling_0{f}', -3, 1.15, 0.12), layer(f'bfh/rock_breaking_0{f}', -7, 1.4), layer('sfx1/slam_02', -7, 1.1)] for g, f in [(1, 1), (3, 2), (6, 3)]], longest=1.2, fade=0.45)
    sound('ice_clone', -16, [[air(1800, 0.55, -4, peak_at=0.85), layer(f'mw/wood_cracking_0{c}', -1, 1.1, 0.1), layer(f'bfh/glass_hit_0{h}', -4, 0.45, 0.32), layer(f'bell/{c}', -13, 1.4, 0.34, length=0.8)] for c, h in [(1, 2), (2, 1), (3, 2)]], longest=1.3, fade=0.5)
    sound('ice_swap', -15, [[air(2400, 0.28, 0, peak_at=0.8), air(1500, 0.3, -3, delay=0.2, peak_at=0.15), layer(f'bfh/glass_falling_0{f}', -7, 1.3, 0.2), layer(f'bell/{f}', -12, 2.1, 0.2, length=0.6)] for f in (1, 2, 3)], longest=0.9, fade=0.35)
    sound('ice_still', -13, [[air(700, 0.5, 0, peak_at=0.92), layer('sfx1/slam_02', -3, 0.4, 0.45), layer(f'mw/wood_cracking_0{r}', -4, 0.8, 0.45), layer(f'bfh/glass_hit_0{h}', -5, 0.35, 0.5), layer('muffled/NenadSimic - Muffled Distant Explosion', -7, 0.7, 0.45, length=1.4), layer(f'bell/{r}', -13, 0.6, 0.55, length=1.4)] for r, h in [(1, 1), (2, 2), (3, 1)]], longest=2.0, fade=0.8)
    sound('ice_sheathe', -14, [[layer(f'tiny/{s}', -3, 0.95), layer(f'bfh/glass_hit_0{h}', -9, 1.9, 0.22, length=0.2), layer(f'bell/{b}', -12, 2.4, 0.22, length=0.5)] for s, h, b in [('seax-sheathe-01', 1, 1), ('seax-sheathe-02', 2, 2), ('knife-sheathe-01', 1, 3)]], longest=0.7, fade=0.25)
    sound('ice_collapse', -9, [[layer(f'bfh/glass_breaking_0{g}', 0, 0.55), layer(f'bfh/glass_breaking_0{h}', -2, 0.8, 0.05), layer('sfx1/slam_02', -1, 0.5), layer('blast/explosion_1', -7, 0.5), layer(f'bfh/rock_breaking_0{f}', -3, 0.55, 0.03), layer(f'bfh/glass_falling_0{f}', -3, 0.7, 0.2), layer(f'bfh/glass_falling_0{f}', -8, 0.5, 0.5)] for g, h, f in [(1, 4, 1), (3, 6, 2), (6, 1, 3)]], longest=2.2, fade=0.9)
    sound('mine_set', -17, [[layer(f'mw/metal_close_01', -2, 1.2 * p), layer('gear/belt-buckle-01', -5, 0.8), layer('winch/2', -8, 1.8, 0.12, length=0.35), layer(f'mw/keys_0{k}', -9, 1.3, 0.2), layer('scifi/16a', -14, 1.6, 0.34, start=0.4, length=0.2)] for p, k in [(1.0, 2), (0.9, 3), (1.1, 6)]], longest=0.8, fade=0.2)
    sound('cast_pump', -17, [[layer('mw/metal_close_01', 0, 1.3 * p), layer('mw/metal_slam_01', -8, 1.5 * p, 0.09, length=0.3), layer(f'mw/keys_0{k}', -11, 0.8, 0.05)] for p, k in [(1.0, 2), (0.92, 3), (1.08, 6)]], longest=0.45, fade=0.12)
    sound('buckshot', -9, [[layer(f'bang/{c}', 0, 0.85), layer(f'bang/shot_0{k}', -1, 0.7), layer(f'bang/shot_0{k}', -6, 1.4, 0.012), layer('chunky/Chunky Explosion', -7, 1.3 * p, length=1.0, hp=90), layer(f'bfh/metal_falling_0{m}', -14, 1.5, 0.35)] for c, k, p, m in [('cannon_03', 1, 1.0, 2), ('cannon_05', 2, 0.92, 4), ('cannon_01', 3, 1.08, 5)]], longest=1.3, fade=0.5)
    sound('hook_throw', -16, [[layer(f'steam/{s}', -4, 1.1, length=0.35), air(1700, 0.3, 0, 0.02, 0.3), layer('winch/8', -4, 1.9 * p, 0.05, start=0.4, length=0.55), layer('rpg80/chain_02', -8, 1.3 * p, 0.08), layer('tiny/metal-hammer-hit-02', -5, 1.4 * p, 0.2, length=0.5)] for s, p in [(1, 1.0), (4, 0.9), (3, 1.1)]], longest=0.9, fade=0.25)
    sound('hook_land', -14, [[layer(f'gear/boots-leather-jump-0{j}', 0, 0.8), layer('sfx1/slam_02', -2, 0.8 * p), layer('rpg80/chain_02', -9, p), layer(f'bfh/rock_breaking_0{r}', -8, 1.1)] for j, p, r in [(1, 1.0, 1), (3, 0.9, 2), (1, 1.1, 3)]], longest=0.8, fade=0.25)
    sound('bomb_fall', -15, [[layer(f'bang/shot_0{k}', -4, 0.8, length=0.4), air(3600 * p, 0.5, 0, 0.3, 0.6), air(2600 * p, 0.5, 1, 0.55, 0.5), air(1800 * p, 0.5, 2, 0.8, 0.5), air(1200 * p, 0.5, 3, 1.0, 0.6), layer('gust/whoosh2_0', -5, 0.8 * p, 0.4, start=st, length=1.0, swell=0.8)] for k, p, st in [(1, 1.0, 0.8), (2, 0.92, 1.6), (3, 1.08, 2.4)]], longest=1.6, fade=0.3)
    sound('sky_bolt', -11, [[layer('arc/groundhit', 0, 0.85 * p), layer('arc/deathboom', -5, 0.8 * p, length=1.2), layer('sfx2/thunder_01', -1, p, 0.02, length=1.7), layer(f'bang/{b}', -5, 0.8)] for p, b in [(1.0, 'bang_01'), (0.9, 'bang_07'), (1.1, 'bang_09')]], longest=1.8, fade=0.8)
    sound('pole_clash', -13, [[layer('arc/hit', 0, p), layer('arc/shieldhit', -3, 0.8 * p), layer('sfx1/slam_02', -3, 0.8), layer('arc/snaploop', -7, p, 0.05, start=st, length=0.45)] for p, st in [(1.0, 0.3), (0.88, 1.1), (1.12, 2.0)]], longest=0.9, fade=0.35)
    sound('live_rope', -19, [[layer('arc/snaploop', 0, p, start=st, length=0.6), layer('rpg80/chain_02', -9, 1.2 * p), layer('arc/crackleelectricityloop', -6, p, length=0.7)] for p, st in [(1.0, 0.1), (0.9, 0.4), (1.1, 0.7)]], longest=0.8, fade=0.25)
    sound('drone_launch', -19, [[layer('winch/8', -2, 2.2 * p, start=0.4, length=0.5), layer(f'steam/{s}', -4, 1.4, 0.05, length=0.35), layer('scifi/16a', -9, 1.3 * p, 0.15, start=0.4, length=0.3), layer('mw/metal_close_01', -7, 1.7 * p)] for s, p in [(1, 1.0), (4, 0.9), (3, 1.12)]], longest=0.8, fade=0.25)
    sound('golem_slam', -9, [[layer('sfx1/slam_02', 0, 0.5 * p), layer('mw/metal_slam_01', -3, 0.55 * p), layer('blast/explosion_1', -6, 0.6 * p), layer(f'bfh/rock_breaking_0{r}', -3, 0.55), layer(f'bfh/metal_falling_0{m}', -11, 0.8, 0.2), layer(f'steam/{s}', -12, 0.8, 0.25, length=0.8)] for p, r, m, s in [(1.0, 1, 2, 1), (0.9, 2, 4, 3), (1.1, 3, 5, 4)]], longest=1.6, fade=0.7)
    sound('buck_return', -17, [[air(3200 * p, 0.4, 0, 0, 0.85), layer(f'bfh/metal_falling_0{m}', -8, 1.8, 0.12, length=0.4), layer('mw/metal_close_01', -5, 1.6 * p, 0.33)] for p, m in [(1.0, 2), (0.9, 4), (1.12, 5)]], longest=0.75, fade=0.2)
    sound('ice_ground', -19, [[layer(f'bfh/glass_falling_0{g}', -2, 0.6), air(3000, 0.7, -5, peak_at=0.3), layer(f'mw/wood_cracking_0{g}', -5, 1.5, 0.08), layer(f'bfh/glass_hit_0{h}', -7, 0.5)] for g, h in [(1, 1), (2, 2), (3, 1)]], longest=1.3, fade=0.6)
    sound('storm_burst', -14, [[layer('arc/groundhit', 0, p), layer('arc/snaploop', -5, 0.9 * p, start=st, length=0.6), layer('sfx2/thunder_01', -6, 1.3 * p, 0.02, length=1.0, hp=100), layer(f'bang/{b}', -4, 0.9)] for p, st, b in [(1.0, 0.2, 'bang_01'), (0.9, 1.4, 'bang_07'), (1.1, 2.6, 'bang_09')]], longest=1.2, fade=0.5)
    sound('nature_burst', -15, [[layer('rpg/battle__magic1', -2, 0.8 * p), layer(f'bfh/wood_breaking_0{w}', -4, 0.7), layer('sfx1/slam_03', -3, 0.7), air(1200, 0.5, -5, peak_at=0.2)] for p, w in [(1.0, 1), (0.92, 2), (1.1, 3)]], longest=1.2, fade=0.5)
    sound('shadow_burst', -14, [[layer(f'rpg/NPC__shade__shade{s}', -2, 0.6), layer('sfx1/slam_02', -1, 0.55), layer('dull/explosion_dull', -4, 0.7), air(500, 0.7, -3, 0.02, 0.2)] for s in (1, 3, 14)], longest=1.2, fade=0.5)


def author_remedies():
    sound('blood_drain', -20, [[layer(f'wet/slime_{two(w)}', 0, 0.75), layer(f'wet/bubble_0{b}', -6, 0.6, 0.05), air(420, 0.5, -4, peak_at=0.7)] for w, b in [(3, 1), (7, 2), (12, 3)]], longest=0.8, fade=0.3)
    sound('blood_burst', -14, [[layer(f'wet/splash_{two(w)}', 0, 0.65), layer(f'wet/slime_{two(k)}', -2, 0.6), layer('sfx1/slam_02', -3, 0.6)] for w, k in [(2, 5), (6, 9), (11, 14)]], longest=1.0, fade=0.4)
    sound('blood_pool', -18, [[layer(f'wet/splash_{two(w)}', -3, 0.5), layer(f'wet/slime_{two(k)}', 0, 0.45, 0.08), layer(f'wet/bubble_0{b}', -4, 0.45, 0.25)] for w, k, b in [(4, 2, 1), (8, 8, 2), (13, 15, 3)]], longest=1.5, fade=0.5)
    sound('holy_beam', -13, [[air(2100, 0.3, -4, peak_at=0.85), layer(f'bell/{b}', -3, 1.0 * p, 0.06, length=1.2), layer('rpg/battle__magic1', -4, 0.7 * p, 0.05), layer('sfx1/slam_06', -2, 0.8, 0.05), layer('sfx1/gong_02', -11, 1.5, 0.05, length=1.0)] for b, p in [(1, 1.0), (2, 0.94), (3, 1.06)]], longest=1.4, fade=0.6)
    sound('holy_ground', -19, [[layer('sfx1/gong_02', -4, 1.2 * p, length=1.6), layer(f'bell/{b}', -5, 0.75, 0.1, length=1.6), layer('rpg/battle__spell', -7, 0.8 * p, length=1.4)] for b, p in [(2, 1.0), (3, 0.92), (4, 1.08)]], longest=2.0, fade=0.9)
    sound('holy_bless', -21, [[layer(f'bell/{b}', 0, 1.6), layer(f'bell/{b}', -5, 2.4, 0.09), layer('rpg/battle__magic1', -8, 1.5)] for b in (1, 2, 4)], longest=1.0, fade=0.5)
    sound('holy_saved', -13, [[layer('sfx1/gong_02', -2, 1.0 * p, length=1.8), layer(f'bell/{b}', -2, 1.0, 0.04, length=1.6), layer(f'bell/{b}', -5, 1.5, 0.16, length=1.4), layer('rpg/battle__magic1', -4, 0.75 * p), air(1700, 0.7, -5, peak_at=0.2)] for b, p in [(1, 1.0), (3, 0.93), (4, 1.07)]], longest=2.0, fade=0.9)
    sound('tech_arc', -20, [[layer('arc/snaploop', 0, p, start=st, length=0.3), layer('arc/hit', -6, 1.2 * p)] for p, st in [(1.0, 0.3), (1.12, 1.2), (0.92, 2.2)]], longest=0.5, fade=0.15)
    sound('tech_drone', -20, [[layer(f'windup/singlewind{w}', 0, 1.1, length=0.7), layer(f'scifi/{s}', -7, 0.9, 0.2), layer(f'rpg80/lock_0{w}', -5, 1.2)] for w, s in [(1, '14a'), (2, '14b'), (3, '14c')]], longest=1.1, fade=0.35)
    sound('tech_charge', -21, [[layer('arc/recharge', 0, 1.2 * p, length=0.8), layer(f'rpg80/lock_0{k}', -7, 1.3), layer('arc/snaploop', -12, 1.3, 0.1, start=st, length=0.3)] for p, k, st in [(1.0, 1, 0.5), (1.1, 2, 1.5), (0.9, 3, 2.4)]], longest=1.0, fade=0.35)


def describe(source):
    pack, item = source.split('/', 1)
    folder, pattern, title, author = PACKS[pack]
    return folder, pattern.format(item), title, author


def decode(root, source):
    if source not in _decoded:
        folder, name, _, _ = describe(source)
        samples, rate = sf.read(os.path.join(root, folder, name), always_2d=True)
        mono = samples.mean(1)
        _decoded[source] = resample_poly(mono, SR, rate) if rate != SR else mono
    return _decoded[source]


def envelope(x, window):
    step = max(1, int(SR * window))
    return np.array([np.abs(x[i:i + step]).max() for i in range(0, len(x), step)]), step


def event_start(x, wanted):
    level, step = envelope(x, 0.01)
    level = level / level.max()
    found, armed = -1, True
    for i, value in enumerate(level):
        if armed and value > 0.25:
            found += 1
            armed = False
            if found == wanted:
                return max(0, (i - 1) * step)
        elif value < 0.05:
            armed = True
    raise ValueError(f'Ereignis {wanted} fehlt')


def filtered(x, hp, lp):
    if hp:
        x = sosfilt(butter(2, hp, 'high', fs=SR, output='sos'), x)
    if lp:
        x = sosfilt(butter(2, min(lp, SR * 0.45), 'low', fs=SR, output='sos'), x)
    return x


def without_leading_silence(x, share, lead=0.001):
    loud = np.flatnonzero(np.abs(x) > share * np.abs(x).max())
    first = max(0, loud[0] - int(lead * SR))
    x = x[first:].copy()
    ramp = min(len(x), int(lead * SR)) if first else 0
    x[:ramp] *= np.arange(ramp) / max(ramp, 1)
    return x


def immediate(source, x):
    if source.startswith(STRUCK):
        return without_leading_silence(x, ATTACK_SHARE, ATTACK_LEAD_SECONDS)
    return without_leading_silence(x, VOICE_SHARE if source.startswith(SPOKEN) else 0.03)


def faded(x, seconds):
    n = min(int(seconds * SR), len(x) // 2)
    x = x.copy()
    x[len(x) - n:] *= 0.5 + 0.5 * np.cos(np.pi * np.arange(1, n + 1) / n)
    return x


def swelled(x, peak_at):
    t = np.arange(len(x)) / len(x)
    return x * np.where(t < peak_at, np.sin(0.5 * np.pi * t / peak_at) ** 2, np.cos(0.5 * np.pi * (t - peak_at) / (1 - peak_at)) ** 2)


def rendered_layer(root, l):
    x = decode(root, l['source'])
    first = int(l['start'] * SR) if l['event'] is None else event_start(x, l['event'])
    x = x[first:]
    if l['swell'] is None:
        x = immediate(l['source'], x)
    if l['length']:
        x = x[:int(l['length'] * SR * l['pitch'])]
    if l['pitch'] != 1.0:
        x = resample_poly(x, 1000, int(round(1000 * l['pitch'])))
    x = filtered(x, l['hp'], l['lp'])
    x = swelled(x, l['swell']) if l['swell'] is not None else faded(x, l['fade'])
    return x / np.abs(x).max() * 10 ** (l['gain'] / 20)


def loudness(x):
    audible = filtered(x, AUDIBLE_FROM_HZ, 0)
    window = int(LOUDNESS_WINDOW * SR)
    power = np.convolve(audible ** 2, np.ones(window) / window)
    return 10 * np.log10(power.max() + 1e-12)


def rendered(root, recipe):
    parts = [(int(l['delay'] * SR), rendered_layer(root, l)) for l in recipe['layers']]
    x = np.zeros(max(at + len(p) for at, p in parts))
    for at, part in parts:
        x[at:at + len(part)] += part
    x = filtered(x, recipe['floor'], 0)
    if all(at > 0 for at, _ in parts):
        x = x[:int(recipe['longest'] * SR)]
    else:
        x = without_leading_silence(x, 0.02)[:int(recipe['longest'] * SR)]
    x = faded(x, recipe['fade'])
    x[:24] *= np.arange(24) / 24
    gain_db = recipe['loudness'] - loudness(x)
    hottest = 20 * np.log10(PEAK_CEILING / np.abs(x).max()) + DRIVE_LIMIT_DB
    x = x * 10 ** (min(gain_db, hottest) / 20)
    if np.abs(x).max() > PEAK_CEILING:
        knee = PEAK_CEILING * 0.6
        over = np.abs(x) > knee
        x[over] = np.sign(x[over]) * (knee + (PEAK_CEILING - knee) * np.tanh((np.abs(x[over]) - knee) / (PEAK_CEILING - knee)))
    return x


def endless(x, samples, crossfade):
    total = samples + crossfade
    fade = min(crossfade, len(x) // 3)
    rise = np.sin(0.5 * np.pi * np.arange(fade) / fade)
    period = len(x) - fade
    out = np.zeros(total + len(x))
    for at in range(0, total, period):
        piece = x.copy()
        if at:
            piece[:fade] *= rise
        piece[len(x) - fade:] *= rise[::-1]
        out[at:at + len(x)] += piece[:len(out) - at]
    return out[:total]


def seamless(x, samples):
    fade = len(x) - samples
    rise = np.sin(0.5 * np.pi * np.arange(fade) / fade)
    out = x[:samples].copy()
    out[:fade] = out[:fade] * rise + x[samples:] * np.cos(0.5 * np.pi * np.arange(fade) / fade)
    return out


def with_even_peaks(x):
    window = int(0.04 * SR)
    level = np.sqrt(np.convolve(x ** 2, np.ones(window) / window, 'same'))
    usual = np.median(level)
    return x * (usual / np.maximum(level, usual)) ** 0.65


def rendered_loop(root, recipe):
    samples, crossfade = int(recipe['seconds'] * SR), int(recipe['crossfade'] * SR)
    total = np.zeros(samples + crossfade)
    for l in recipe['layers']:
        x = decode(root, l['source'])[int(l['start'] * SR):]
        if l['length']:
            x = x[:int(l['length'] * SR)]
        if l['pitch'] != 1.0:
            x = resample_poly(x, 1000, int(round(1000 * l['pitch'])))
        x = filtered(x, max(l['hp'], recipe['hp']), l['lp'])
        x = x / np.sqrt(np.mean(x ** 2)) * 10 ** (l['gain'] / 20)
        total += endless(x, samples, crossfade)
    if recipe['evened']:
        total = with_even_peaks(total)
    x = seamless(total, samples)
    x -= x.mean()
    wanted = LOOP_RMS if recipe['seconds'] > 2 else FUSE_RMS
    x *= wanted / np.sqrt(np.mean(x ** 2))
    return np.clip(x, -LOOP_PEAK, LOOP_PEAK)


def licence_row(name, recipe):
    parts, urls, authors = [], [], []
    for l in recipe['layers']:
        folder, item, title, author = describe(l['source'])
        pitch = f' x{l["pitch"]:g}' if l['pitch'] != 1.0 else ''
        parts.append(f'{title}: {item.split("__")[-1]}{pitch}')
        if OPENGAMEART + folder not in urls:
            urls.append(OPENGAMEART + folder)
        if author not in authors:
            authors.append(author)
    return f'| {name}.wav | {" + ".join(parts)} ({", ".join(urls)}) | {", ".join(authors)} | CC0 1.0 |'


def author_everything():
    author_swings()
    author_hits()
    author_steps()
    author_ground()
    author_guns()
    author_warnings()
    author_rewards()
    author_titan_events()
    author_interface()
    author_surroundings()
    author_townlife()
    author_animals()
    author_elements()
    author_blows()
    author_paths()
    author_remedies()
    author_abilities()
    author_voices()
    author_foes()


def family(name):
    return name.rsplit('_', 1)[0]


def main():
    root, out, rows = sys.argv[1:4]
    chosen = set(sys.argv[4:])
    author_everything()
    wanted = {name for name in [*RECIPES, *LOOPS] if not chosen or family(name) in chosen}
    replaced = {family(name) for name in wanted}
    for old in os.listdir(out):
        if old.endswith('.wav') and family(old[:-4]) in replaced:
            os.remove(os.path.join(out, old))
    written = {}
    for name in sorted(wanted):
        recipe = RECIPES.get(name) or LOOPS[name]
        try:
            x = rendered(root, recipe) if name in RECIPES else rendered_loop(root, recipe)
        except Exception as problem:
            raise SystemExit(f'{name}: {problem!r}')
        sf.write(os.path.join(out, name + '.wav'), x, SR, subtype='PCM_16')
        written[name] = licence_row(name, recipe)
    with open(rows, 'w') as f:
        json.dump(written, f, indent=1, ensure_ascii=False)
    print(len(written), 'Dateien')


if __name__ == '__main__':
    main()
