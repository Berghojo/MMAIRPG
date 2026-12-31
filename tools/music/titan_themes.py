from composing import run

SECONDS, SHORTEST_LOOP = 130.0, 75.0

COMMON = ('Epic orchestral film score performed by a full live symphony orchestra and a large choir, recorded in a concert hall with natural reverb. '
          'Large string section, eight french horns, trombones, tuba, timpani, orchestral bass drum and cymbals. Rich harmony, real acoustic instruments, expressive human playing, '
          'wide dynamic range, dark, majestic and colossal. Instrumental.')
FINALE = 'The climax of the battle: the whole orchestra and choir at fortissimo, urgent racing strings, blazing brass fanfares, pounding timpani. '

THEMES = {
    'atoxic': (112, 'D minor', 'A cathedral built around a dying reactor. Relentless low string ostinato, snarling trombones and tuba in dissonant clusters, wordless choir rising in waves, tam-tam and metallic orchestral percussion.'),
    'aussenbezirk': (92, 'E minor', 'An ancient guardian rises from the swamp. Deep taiko and bass drums, contrabassoon and bass clarinet, low male choir humming, a mournful solo cello melody answered by noble french horns.'),
    'dietiefe': (108, 'G minor', 'A greedy baron on his throne of scrap. A swaggering, sinister march for tuba, bassoons and muted trombones, pizzicato and col legno strings, snare drum, sudden full brass outbursts.'),
    'hafenviertel': (104, 'C minor', 'A sky admiral and the flying flagship. A bold heroic but dark horn theme over surging strings like a stormy sea, rolling timpani, swelling cymbals, trumpets calling to battle.'),
    'industriebezirk': (96, 'F minor', 'The lord of the forge. A slow massive brass chorale, anvil struck together with timpani, low male choir, grinding cellos and basses in heavy marcato rhythm.'),
    'innenstadt': (100, 'B minor', 'An archbishop celebrates a black mass. Gothic requiem with a mighty pipe organ, full choir singing in dramatic harmony, tolling church bells, agitated tremolo violins and dark trombones.'),
    'wissenschaftsbezirk': (120, 'A minor', 'A monarch who devours time. Racing spiccato strings like clockwork, woodblock and tubular bells marking the hours, a tragic sweeping violin melody, celesta and harp, brass closing in.'),
}
FINALE_TEMPO = 1.12


def pieces():
    for district, (tempo, key, scene) in THEMES.items():
        yield f'titan_{district}', tempo, key, f'{COMMON} {scene}'
        yield f'titan_{district}_finale', round(tempo * FINALE_TEMPO), key, f'{COMMON} {FINALE}{scene}'


if __name__ == '__main__':
    run('Die Themen der sieben Titanen.', list(pieces()), SECONDS, SHORTEST_LOOP)
