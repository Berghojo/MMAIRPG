import argparse
import json
import sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import librosa
import numpy as np
import soundfile as sf

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'audio_prep'))
from music import LOUDNESS_DB, PEAK_CEILING, loudness, without_silence

ROOT = Path(__file__).resolve().parents[2]
MUSIC = ROOT / 'assets' / 'music'
COMPOSER = 'ACE-Music/acestep-v15-xl-sft-diffusers'
STEPS, GUIDANCE = 50, 7.0
RATE = 48000
SECONDS = 130.0
BEATS_PER_BAR = 4
SKIPPED_START, SKIPPED_END = 2.0, 4.0
SEARCHED_START, SEARCHED_END = 45.0, 50.0
SHORTEST_LOOP = 75.0
COMPARED_BEFORE, COMPARED_AFTER = 2.0, 4.0
HARMONY_WEIGHT, LOUDNESS_WEIGHT, OFF_BAR = 14.0, 0.7, 0.6
ALIGNED_WITHIN = 0.04
COMPARED_EVERY = 4
EDGE_SECONDS, TOLERATED_EBB, TOLERATED_HOLE = 6, 3.0, 8.0
NOTICEABLE = 1.0
LIFT_SECONDS, MOST_LIFT = 16.0, 16.0
BRIDGE_SECONDS, JOIN_SECONDS, BRIDGES = 8.0, 0.25, 3
HOP = 512
JUDGES = 4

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


def composer():
    import torch
    from diffusers import AceStepPipeline
    pipe = AceStepPipeline.from_pretrained(COMPOSER, torch_dtype=torch.bfloat16)
    pipe.enable_model_cpu_offload()
    pipe.vae.enable_tiling()

    def play(piece, seed, **task):
        _, tempo, key, prompt = piece
        sound = pipe(prompt=prompt, lyrics='[Instrumental]', bpm=tempo, keyscale=key, timesignature='4', num_inference_steps=STEPS, guidance_scale=GUIDANCE,
                     generator=torch.Generator('cuda').manual_seed(seed), **task).audios[0]
        return sound.T.cpu().float().numpy()
    return play


def compose(play, drafts, chosen, takes):
    for piece in chosen:
        for take in range(takes):
            path = drafts / f'{piece[0]}_{take}.wav'
            if not path.exists():
                sf.write(path, play(piece, take, audio_duration=SECONDS), RATE)
                print(f'{path.name} komponiert', flush=True)


def turned(body):
    body = body[:len(body) // RATE * RATE]
    half = len(body) // 2
    return np.concatenate([body[half:], body[:half]]), len(body) - half


def bridged(play, piece, body, seed):
    import torch
    x, meeting = turned(body)
    start, end = meeting - int(BRIDGE_SECONDS / 2 * RATE), meeting + int(BRIDGE_SECONDS / 2 * RATE)
    y = play(piece, seed, task_type='repaint', src_audio=torch.from_numpy(x.T.astype(np.float32)), repainting_start=start / RATE, repainting_end=end / RATE)
    n = int(JOIN_SECONDS * RATE)
    fade = np.linspace(0, 1, n)[:, None]
    out = x.copy()
    out[start:end] = y[start:end]
    out[start - n:start] = x[start - n:start] * (1 - fade) + y[start - n:start] * fade
    out[end:end + n] = y[end:end + n] * (1 - fade) + x[end:end + n] * fade
    return out, meeting


def heard(x):
    mono = librosa.to_mono(x.T).astype(np.float32)
    colours = librosa.power_to_db(librosa.feature.melspectrogram(y=mono, sr=RATE, hop_length=HOP, n_mels=48), top_db=60)
    harmony = librosa.feature.chroma_cqt(y=mono, sr=RATE, hop_length=HOP, norm=2)
    level = librosa.power_to_db(librosa.feature.rms(y=mono, hop_length=HOP)[0] ** 2, top_db=60)
    frames = min(colours.shape[1], harmony.shape[1], len(level))
    return mono, colours[:, :frames], harmony[:, :frames], level[:frames]


def unlikeness(sound, a, b):
    _, colours, harmony, level = sound
    before, after = int(COMPARED_BEFORE * RATE / HOP), int(COMPARED_AFTER * RATE / HOP)
    here, there = slice(a - before, a + after, COMPARED_EVERY), slice(b - before, b + after, COMPARED_EVERY)
    colour = float(np.mean(np.abs(colours[:, here] - colours[:, there])))
    chords = float(1 - np.mean(np.sum(harmony[:, here] * harmony[:, there], axis=0)))
    return colour + HARMONY_WEIGHT * chords + LOUDNESS_WEIGHT * abs(float(np.mean(level[here]) - np.mean(level[there])))


def aligned(mono, start, end):
    reach, span = int(ALIGNED_WITHIN * RATE), RATE
    likeness = np.correlate(mono[start - reach:start + span + reach], mono[end:end + span], mode='valid')
    return start + int(np.argmax(likeness)) - reach


def loop_points(x):
    sound = heard(x)
    strength = librosa.onset.onset_strength(y=sound[0], sr=RATE, hop_length=HOP)
    tempo, beats = librosa.beat.beat_track(onset_envelope=strength, sr=RATE, hop_length=HOP, trim=False)
    seconds, times = len(x) / RATE, beats * HOP / RATE
    early = [i for i, t in enumerate(times) if max(SKIPPED_START, COMPARED_BEFORE) < t < SEARCHED_START]
    late = [i for i, t in enumerate(times) if seconds - SEARCHED_END < t < seconds - max(SKIPPED_END, COMPARED_AFTER) - 0.1]
    best = (np.inf, 0, 0)
    for i in early:
        for j in late:
            if times[j] - times[i] >= SHORTEST_LOOP:
                bars = OFF_BAR if (j - i) % BEATS_PER_BAR else 0.0
                best = min(best, (unlikeness(sound, int(beats[i]), int(beats[j])) + bars, int(beats[i]) * HOP, int(beats[j]) * HOP))
    unlike, start, end = best
    if end:
        start = aligned(sound[0], start, end)
    return (unlike, start, end), float(np.atleast_1d(tempo)[0])


def jump_at(x, place):
    whole = librosa.to_mono(x.T).astype(np.float32)
    sudden = librosa.onset.onset_strength(y=whole, sr=RATE, hop_length=HOP)
    middle, near = place // HOP, 6
    return float(sudden[max(0, middle - near):middle + near].max() / np.percentile(sudden, 98))


def level(part):
    return 10 * np.log10(np.mean(part ** 2) + 1e-9)


def ebb(body):
    edges = [body[:EDGE_SECONDS * RATE], body[-EDGE_SECONDS * RATE:]]
    seconds = [level(body[i:i + RATE]) for i in range(0, len(body) - RATE, RATE)]
    return max(0.0, float(np.median(seconds) - min(level(edge) for edge in edges)))


def judge(path):
    x, _ = sf.read(path, always_2d=True)
    x = without_silence(x)
    (unlike, start, end), tempo = loop_points(x)
    if not end:
        return None
    clipped = float(np.mean(np.abs(x) > 0.995))
    fades = ebb(x[start:end])
    return dict(body=x[start:end], seconds=(end - start) / RATE, unlike=unlike, tempo=tempo, clipped=clipped, ebb=fades, score=-unlike - 400 * clipped - max(0.0, fades - TOLERATED_EBB))


def loudness_step(x, start, end):
    around = np.concatenate([x[start - 6 * RATE:start], x[end:end + 6 * RATE]])
    return abs(level(x[start:end]) - level(around))


def hole(x, meeting):
    around = x[meeting - 2 * EDGE_SECONDS * RATE:meeting + 2 * EDGE_SECONDS * RATE]
    usual = np.median([level(x[i:i + RATE]) for i in range(0, len(x) - RATE, RATE)])
    quietest = min(level(around[i:i + RATE]) for i in range(0, len(around) - RATE, RATE))
    return max(0.0, float(usual - quietest) - TOLERATED_HOLE)


def lifted(x, meeting):
    centres = np.arange(RATE // 2, len(x) - RATE // 2, RATE // 2)
    levels = np.array([level(x[c - RATE // 2:c + RATE // 2]) for c in centres])
    wanted = np.clip(np.median(levels) - TOLERATED_HOLE - levels, 0, MOST_LIFT)
    wanted *= np.clip((LIFT_SECONDS - np.abs(centres - meeting) / RATE) / EDGE_SECONDS, 0, 1)
    smooth = np.convolve(np.pad(wanted, 3, mode='edge'), np.hanning(9)[1:-1] / np.hanning(9).sum(), mode='valid')
    return np.clip(x * 10 ** (np.interp(np.arange(len(x)), centres, smooth) / 20)[:, None], -1, 1)


def best_bridge(play, piece, body):
    half = int(BRIDGE_SECONDS / 2 * RATE)
    tried = []
    for seed in range(BRIDGES):
        x, meeting = bridged(play, piece, body, seed)
        x = lifted(x, meeting)
        jumps = max(jump_at(x, place) for place in (meeting - half, meeting, meeting + half))
        step = loudness_step(x, meeting - half, meeting + half) + hole(x, meeting)
        tried.append((5 * max(0.0, jumps - NOTICEABLE) + step, seed, jumps, step, x))
    return min(tried, key=lambda t: t[0])


def finish(name, body):
    gain = min(10 ** ((LOUDNESS_DB - loudness(body)) / 20), PEAK_CEILING / np.abs(body).max())
    with sf.SoundFile(MUSIC / f'{name}.ogg', 'w', RATE, 2, format='OGG', subtype='VORBIS') as file:
        for start in range(0, len(body), RATE):
            file.write(body[start:start + RATE] * gain)


def main():
    parser = argparse.ArgumentParser(description='Komponiert die Themen der sieben Titanen mit ACE-Step und laesst den Uebergang vom Ende zum Anfang mitkomponieren.')
    parser.add_argument('drafts', type=Path, help='Ordner fuer die Entwuerfe')
    parser.add_argument('--piece', nargs='*', help='nur diese Stuecke, z. B. titan_innenstadt')
    parser.add_argument('--takes', type=int, default=4, help='Entwuerfe je Stueck')
    parser.add_argument('--pick', nargs='*', default=[], help='selbst gewaehlte Entwuerfe, z. B. titan_innenstadt=2')
    options = parser.parse_args()
    options.drafts.mkdir(parents=True, exist_ok=True)
    chosen = [piece for piece in pieces() if not options.piece or piece[0] in options.piece]
    picks = {name: int(take) for name, take in (pick.split('=') for pick in options.pick)}
    play = composer()
    compose(play, options.drafts, chosen, options.takes)
    paths = [options.drafts / f'{piece[0]}_{take}.wav' for piece in chosen for take in range(options.takes)]
    with ProcessPoolExecutor(JUDGES) as pool:
        judged = dict(zip(paths, pool.map(judge, paths)))
    for piece in chosen:
        name = piece[0]
        takes = {take: judged[options.drafts / f'{name}_{take}.wav'] for take in range(options.takes)}
        takes = {take: j for take, j in takes.items() if j}
        if not takes:
            print(f'{name}: kein brauchbarer Entwurf', flush=True)
            continue
        best = picks.get(name, max(takes, key=lambda take: takes[take]['score']))
        _, seed, jumps, step, x = best_bridge(play, piece, takes[best]['body'])
        finish(name, x)
        told = {take: {k: round(v, 2) for k, v in j.items() if k != 'body'} for take, j in takes.items()}
        print(f'{name}: Entwurf {best}, Bruecke {seed} (Sprung {jumps:.2f}, Lautstaerke {step:.1f} dB) {json.dumps(told)}', flush=True)


if __name__ == '__main__':
    main()
