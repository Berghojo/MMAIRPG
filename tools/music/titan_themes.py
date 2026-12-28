import argparse
import json
import sys
from pathlib import Path

import librosa
import numpy as np
import soundfile as sf

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'audio_prep'))
from music import LOUDNESS_DB, PEAK_CEILING, loudness, without_silence

ROOT = Path(__file__).resolve().parents[2]
MUSIC = ROOT / 'assets' / 'music'
COMPOSER = 'ACE-Music/acestep-v15-xl-turbo-diffusers'
RATE = 48000
SECONDS = 130.0
BEATS_PER_PHRASE = 16
SKIPPED_START, SKIPPED_END = 6.0, 10.0
SEARCHED_START, SEARCHED_END = 20.0, 35.0
COMPARED_SECONDS = 3.0
HOP = 512

COMMON = ('instrumental video game boss battle music, no vocals melody lead, steampunk fantasy, cinematic orchestral hybrid, relentless driving rhythm, '
          'menacing, colossal, high production quality, steady energy from start to end, no fade out')
FINALE = 'final phase, faster, everything at full force, blazing brass and choir, double time percussion, desperate last stand, maximum intensity, '

THEMES = {
    'atoxic': (128, 'D minor', 'overloading nuclear reactor cathedral, pulsing industrial machine rhythm, alarm siren motif, distorted bass, low heavy brass stabs, ominous church choir pads, geiger clicks'),
    'aussenbezirk': (104, 'E minor', 'ancient swamp guardian awakening, huge tribal taiko drums, deep throat singing drone, creaking wood percussion, low woodwinds, dark folk fiddle ostinato, primal'),
    'dietiefe': (120, 'G minor', 'greedy scrapyard baron, clanking metal junk percussion, swaggering dirty brass band, grinding bass, sinister carnival tuba and trombone riffs'),
    'hafenviertel': (116, 'C minor', 'sky pirate admiral with a flying warship, war drums, twisted dark sea shanty melody on low strings and accordion, thundering cannon hits, bold french horns'),
    'industriebezirk': (108, 'F minor', 'forge lord of molten steel, rhythmic anvil strikes, crushing low male choir, heavy hammering percussion, slow massive brass, glowing furnace rumble'),
    'innenstadt': (112, 'B minor', 'archbishop of a black mass, thunderous pipe organ, dark latin style choir, tolling cathedral bells, frantic strings, gothic'),
    'wissenschaftsbezirk': (132, 'A minor', 'clockwork time monarch, ticking clocks as percussion, racing string ostinato, music box motif, stuttering glitch accents, tolling clock tower, harpsichord'),
}
FINALE_TEMPO = 1.12


def pieces():
    for district, (tempo, key, scene) in THEMES.items():
        yield f'titan_{district}', tempo, key, f'{scene}, {COMMON}'
        yield f'titan_{district}_finale', round(tempo * FINALE_TEMPO), key, f'{FINALE}{scene}, {COMMON}'


def compose(drafts, chosen, takes):
    import torch
    from diffusers import AceStepPipeline
    pipe = AceStepPipeline.from_pretrained(COMPOSER, torch_dtype=torch.bfloat16)
    pipe.enable_model_cpu_offload()
    pipe.vae.enable_tiling()
    for name, tempo, key, prompt in chosen:
        for take in range(takes):
            path = drafts / f'{name}_{take}.wav'
            if path.exists():
                continue
            heard = pipe(prompt=prompt, lyrics='[Instrumental]', audio_duration=SECONDS, bpm=tempo, keyscale=key, timesignature='4',
                         generator=torch.Generator('cuda').manual_seed(take)).audios[0]
            sf.write(path, heard.T.cpu().float().numpy(), RATE)
            print(f'{path.name} komponiert', flush=True)


def loop_points(x):
    mono = librosa.to_mono(x.T).astype(np.float32)
    strength = librosa.onset.onset_strength(y=mono, sr=RATE, hop_length=HOP)
    tempo, beats = librosa.beat.beat_track(onset_envelope=strength, sr=RATE, hop_length=HOP)
    colours = librosa.power_to_db(librosa.feature.melspectrogram(y=mono, sr=RATE, hop_length=HOP, n_mels=64))
    span, seconds = int(COMPARED_SECONDS * RATE / HOP), len(x) / RATE
    starts = [i for i, b in enumerate(beats) if SKIPPED_START < b * HOP / RATE < SEARCHED_START]
    ends = [i for i, b in enumerate(beats) if seconds - SEARCHED_END < b * HOP / RATE < seconds - SKIPPED_END]
    best = (np.inf, 0, 0)
    for i in starts:
        for j in ends:
            if (j - i) % BEATS_PER_PHRASE == 0:
                a, b = colours[:, beats[i]:beats[i] + span], colours[:, beats[j]:beats[j] + span]
                if a.shape == b.shape:
                    best = min(best, (float(np.mean(np.abs(a - b))), int(beats[i]) * HOP, int(beats[j]) * HOP))
    return best, float(np.atleast_1d(tempo)[0])


def looped(x):
    (unlike, start, end), tempo = loop_points(x)
    if not end:
        raise ValueError('kein Uebergang im Takt gefunden')
    beat = int(RATE * 60 / tempo)
    fade = np.linspace(0, 1, beat)[:, None]
    body = x[start:end].copy()
    body[-beat:] = body[-beat:] * np.cos(0.5 * np.pi * fade) + x[start - beat:start] * np.sin(0.5 * np.pi * fade)
    return body, unlike, tempo


def weakest_stretch(x):
    window = 2 * RATE
    levels = [10 * np.log10(np.mean(x[i:i + window] ** 2) + 1e-9) for i in range(0, len(x) - window, window)]
    return float(min(levels) - np.median(levels))


def judge(path):
    x, _ = sf.read(path, always_2d=True)
    body, unlike, tempo = looped(without_silence(x))
    clipped = float(np.mean(np.abs(x) > 0.995))
    dip = weakest_stretch(body)
    return dict(body=body, seconds=len(body) / RATE, unlike=unlike, tempo=tempo, dip=dip, clipped=clipped, score=-unlike + 0.4 * dip - 400 * clipped)


def finish(name, body):
    gain = min(10 ** ((LOUDNESS_DB - loudness(body)) / 20), PEAK_CEILING / np.abs(body).max())
    with sf.SoundFile(MUSIC / f'{name}.ogg', 'w', RATE, 2, format='OGG', subtype='VORBIS') as file:
        for start in range(0, len(body), RATE):
            file.write(body[start:start + RATE] * gain)


def main():
    parser = argparse.ArgumentParser(description='Komponiert die Themen der sieben Titanen mit ACE-Step und schneidet sie im Takt zur Schleife.')
    parser.add_argument('drafts', type=Path, help='Ordner fuer die Entwuerfe')
    parser.add_argument('--piece', nargs='*', help='nur diese Stuecke, z. B. titan_innenstadt')
    parser.add_argument('--takes', type=int, default=4, help='Entwuerfe je Stueck')
    parser.add_argument('--pick', nargs='*', default=[], help='selbst gewaehlte Entwuerfe, z. B. titan_innenstadt=2')
    options = parser.parse_args()
    options.drafts.mkdir(parents=True, exist_ok=True)
    chosen = [piece for piece in pieces() if not options.piece or piece[0] in options.piece]
    compose(options.drafts, chosen, options.takes)
    picks = {name: int(take) for name, take in (pick.split('=') for pick in options.pick)}
    for name, *_ in chosen:
        judged = {}
        for take in range(options.takes):
            try:
                judged[take] = judge(options.drafts / f'{name}_{take}.wav')
            except ValueError as problem:
                print(f'{name}_{take}: {problem}', flush=True)
        if not judged:
            print(f'{name}: kein brauchbarer Entwurf', flush=True)
            continue
        best = picks.get(name, max(judged, key=lambda take: judged[take]['score']))
        finish(name, judged[best]['body'])
        told = {take: {k: round(v, 2) for k, v in j.items() if k != 'body'} for take, j in judged.items()}
        print(f'{name}: Entwurf {best} {json.dumps(told)}', flush=True)


if __name__ == '__main__':
    main()
