from composing import run
from titan_themes import THEMES as TITANS

SECONDS, SHORTEST_LOOP = 190.0, 110.0

COMMON = ('Quiet orchestral film score for wandering through a strange old city, played by a small live chamber orchestra, recorded in a warm hall with natural reverb. '
          'Real acoustic instruments, expressive human playing, a memorable melody that breathes, long pauses, soft dynamics, even and unhurried from beginning to end, no climax, no drum kit. Instrumental. ')
NIGHT = 'Deep night: sparse and hushed, very slow, muted strings, long held notes, lots of silence. '

DISTRICTS = {
    'innenstadt': (84, 'A grand old capital with a cathedral, palaces and a market square. A stately, gently waltzing melody for solo violin and clarinet over plucked strings, harpsichord and warm cellos, distant church bells.',
                   58, 'Empty squares under gas lamps. A lonely solo cello over a soft church organ and one distant bell.'),
    'industriebezirk': (76, 'Foundries, steam and hard work. A steady trudging pulse of low cellos and double basses, soft anvil and wood percussion far away, a proud weary melody for french horn and bassoon.',
                        54, 'Glowing furnaces after the last shift. Low clarinet and muted trombone sigh over a dark humming double bass, faint metal chimes.'),
    'hafenviertel': (92, 'A windy harbour with sailing ships and airships. A rolling folk melody in six for concertina, fiddle and wooden flute over strummed cittern and low strings, salt air and longing.',
                     60, 'Fog over still water. A slow sea lament for solo concertina and viola, harp like small waves, a far away horn.'),
    'dietiefe': (66, 'A settlement of scavengers in huge caverns deep below the ground. Bass clarinet and pizzicato double bass creep along, bowed metal, dulcimer notes echo in the dark, sly and curious.',
                 50, 'The caverns sleep. Water dripping, bowed vibraphone and a very low contrabassoon, cold air, uneasy calm.'),
    'wissenschaftsbezirk': (96, 'Observatories, laboratories and giant clocks. Delicate clockwork patterns for celesta, harp and pizzicato strings, a wondering melody for oboe and glockenspiel, bright and precise.',
                            62, 'Stars above the observatory. Celesta and harp drift slowly over high glassy violins, a solitary flute.'),
    'aussenbezirk': (72, 'Fields, villages and an old moor outside the walls. A pastoral folk melody for wooden flute and nyckelharpa over acoustic guitar and soft strings, wide horizon, a little melancholy.',
                     52, 'Mist over the moor. Low wooden flute and a droning hurdy gurdy, quiet male humming, ancient and watchful.'),
    'atoxic': (64, 'A poisoned, abandoned city around a dying reactor. Dissonant soft string harmonics, prepared piano, a broken music box melody, deep bowed double bass, dread and pity.',
               48, 'The dead city at night. Glass harmonica and barely audible string clusters, single detuned piano notes, a wordless distant female voice.'),
}
UNDERCITY = (70, 'D minor', 'Buried machine halls full of danger. A low tense ostinato for cellos and contrabassoon, distant hammering on iron, timpani rolls, muted brass swells, suspense that never breaks out.')


def pieces():
    for district, (tempo, scene, night_tempo, night_scene) in DISTRICTS.items():
        key = TITANS[district][1]
        yield f'bezirk_{district}', tempo, key, f'{COMMON}{scene}'
        yield f'bezirk_{district}_nacht', night_tempo, key, f'{COMMON}{NIGHT}{night_scene}'
    tempo, key, scene = UNDERCITY
    yield 'bezirk_unterstadt', tempo, key, f'{COMMON}{scene}'


if __name__ == '__main__':
    run('Die Stuecke der sieben Bezirke bei Tag und Nacht und das der Unterstadt.', list(pieces()), SECONDS, SHORTEST_LOOP)
