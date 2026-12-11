import sys, os, json, math
from fractions import Fraction
import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, sosfilt, resample_poly

SR = 48000
LOOP_RMS = 0.1
LOOP_PEAK_CAP = 0.95
OA = 'https://opengameart.org/content/'

SOURCES = {
    'bell1': ('bell-dingschimes__bell_ding1.wav', 'Bell dings/chimes: bell_ding1.wav', OA + 'bell-dingschimes', 'PWL'),
    'bell2': ('bell-dingschimes__bell_ding2.wav', 'Bell dings/chimes: bell_ding2.wav', OA + 'bell-dingschimes', 'PWL'),
    'bell3': ('bell-dingschimes__bell_ding3.wav', 'Bell dings/chimes: bell_ding3.wav', OA + 'bell-dingschimes', 'PWL'),
    'bell4': ('bell-dingschimes__bell_ding4.wav', 'Bell dings/chimes: bell_ding4.wav', OA + 'bell-dingschimes', 'PWL'),
    'hum': ('ghostly-humming__ghostly_humming.wav', 'Ghostly Humming: ghostly_humming.wav', OA + 'ghostly-humming', 'thatstoopcforme'),
    'sword3': ('sword - StarNinjas__sword.3.wav', '20 Sword Sound Effects: sword.3.wav', OA + '20-sword-sound-effects-attacks-and-clashes', 'StarNinjas'),
    'sword6': ('sword - StarNinjas__sword.6.wav', '20 Sword Sound Effects: sword.6.wav', OA + '20-sword-sound-effects-attacks-and-clashes', 'StarNinjas'),
    'sword7': ('sword - StarNinjas__sword.7.wav', '20 Sword Sound Effects: sword.7.wav', OA + '20-sword-sound-effects-attacks-and-clashes', 'StarNinjas'),
    'clash5': ('sword_clash.5.wav', '20 Sword Sound Effects: sword_clash.5.wav', OA + '20-sword-sound-effects-attacks-and-clashes', 'StarNinjas'),
    'gen': ('steam-boiler-sound-loop__generator_loop.wav', 'Steam boiler sound loop: generator_loop.wav', OA + 'steam-boiler-sound-loop', 'bart'),
    'fan': ('defect-motor-loop__fan_interval.wav', '(defect) motor loop: fan_interval.wav', OA + 'defect-motor-loop', 'qubodup'),
    'boat': ('steamboat-engine-sound__steamboat_engine.wav', 'Steamboat Engine Sound: steamboat_engine.wav', OA + 'steamboat-engine-sound', 'aryansihan2004'),
    'swing': ('metal_swing1.wav', 'Metal Interactions: metal_swing1.wav', OA + 'metal-interactions', 'TinyWorlds'),
    'dungeon': ('loopable-dungeon-ambience__dungeon_ambient_1_0.wav', 'Loopable Dungeon Ambience: dungeon_ambient_1_0.ogg', OA + 'loopable-dungeon-ambience', 'IgnasD'),
    'crowd': ('crowd-shoutingspeaking-ambience__crowd_shouting_0.wav', 'Crowd Shouting/Speaking Ambience: crowd_shouting_0.ogg', OA + 'crowd-shoutingspeaking-ambience', 'StarNinjas'),
    'rumble': ('low-rumbling__low-rumbling-176033.wav', 'Low Rumbling: low-rumbling-176033.mp3', OA + 'low-rumbling', 'Musheran'),
    'wind': ('windy-ambient-noise__windy_ambiance_0.wav', 'windy ambient noise: windy_ambiance_0.ogg', OA + 'windy-ambient-noise', 'Some Weirdo'),
}


def register_packs():
    for n in range(1, 26):
        SOURCES[f'step{n}'] = (f'metal_steps_{n:02d}.wav', f'Metal footsteps on concrete: metal_steps_{n:02d}.wav', OA + 'metal-footsteps-on-concrete', 'Thimras')
    for n in range(1, 34):
        SOURCES[f'cast{n}'] = (f'cast iron clangs - Marker #{n}.wav', f'33 metal clang sounds from cast iron pans: Marker #{n}', OA + '33-metal-clang-sounds-cast-iron-pans', 'Vertigon')
    for n in range(1, 12):
        SOURCES[f'clang{n}'] = (f'clang - Marker #{n}.wav', f'Metal clang sounds: clang - Marker #{n}', OA + 'metal-clang-sounds', 'HaelDB')
    for name in ['machine_06', 'machine_08', 'machine_09', 'machine_11', 'noise_01', 'noise_02', 'pump_01', 'pump_02', 'water_flowing', 'water_boiling', 'ambient_03']:
        SOURCES[name] = (f'{name}.wav', f'30 CC0 SFX loops: {name}.ogg', OA + '30-cc0-sfx-loops', 'rubberduck')


def L(src, start=0.0, end=None, pitch=1.0, gain=0.0, delay=0.0):
    d = {'src': src, 'start': start, 'pitch': pitch, 'gain': gain, 'delay': delay}
    if end is not None:
        d['end'] = end
    return d


ONE_SHOTS = {}
LOOPS = {}


def shot(name, peak, layers, hp=20.0, fade=0.03, maxlen=None, fade_in=0.0005):
    ONE_SHOTS[name] = {'layers': layers, 'peak': peak, 'hp': hp, 'fade': fade, 'maxlen': maxlen, 'fade_in': fade_in}


def loop(name, length, xfade, layers, hp=30.0):
    LOOPS[name] = {'layers': layers, 'length': length, 'xfade': xfade, 'hp': hp}


for i, (a, p) in enumerate([('bell1', 0.75), ('bell3', 0.65), ('bell2', 0.7)]):
    shot(f'leg_bollwerk_chime_{i}', 0.82, [L(a, pitch=p), L('cast5' if i != 1 else 'cast10', pitch=0.6, gain=-14.0)], fade=0.3, maxlen=1.5)

for i, st in enumerate([4.0, 21.0, 39.0]):
    shot(f'leg_feldscher_resonance_{i}', 0.72, [L('hum', start=st, end=st + 1.4, pitch=1.0), L('bell4', pitch=0.55 + 0.06 * i, gain=-9.0)], fade=0.35, maxlen=1.4, fade_in=0.03)

for i, (a, p) in enumerate([('sword3', 0.85), ('sword6', 0.8), ('sword7', 0.9)]):
    shot(f'leg_klinge_whisper_{i}', 0.76, [L(a, pitch=p), L('bell4', pitch=1.6 + 0.2 * i, gain=-17.0, delay=0.04)], fade=0.25, maxlen=1.0)

for i, st in enumerate([3.0, 9.0, 15.0]):
    shot(f'leg_schuetze_hum_{i}', 0.78, [L('gen', start=st, end=st + 1.2, pitch=1.0), L('fan', start=0.3 * i, end=0.3 * i + 1.0, pitch=1.0, gain=-9.0)], hp=40.0, fade=0.25, maxlen=1.1, fade_in=0.02)

for i, n in enumerate([3, 8, 17, 21, 24]):
    shot(f'step_grate_{i}', 0.5, [L(f'step{n}', pitch=1.0 + 0.03 * (i - 2))], fade=0.02)

for i, n in enumerate([9, 10, 11, 23, 25]):
    shot(f'step_automaton_{i}', 0.6, [L(f'step{n}', pitch=0.62 + 0.03 * i), L('cast6', start=0.0, pitch=0.5 + 0.04 * i, gain=-17.0)], fade=0.05, maxlen=0.5)

for i, (a, p) in enumerate([('clang2', 0.9), ('clang5', 0.85), ('clang7', 0.8), ('cast10', 0.75)]):
    shot(f'amb_clank_{i}', 0.7, [L(a, pitch=p)], hp=60.0, fade=0.4, maxlen=1.8)

shot('amb_groan_2', 0.62, [L('swing', pitch=0.6)], fade=0.2, maxlen=1.6)

loop('loop_world_0', 16.0, 2.0, [L('wind', start=40.0, end=62.0)], hp=30.0)
loop('loop_city_0', 16.0, 1.5, [L('boat', gain=-3.0), L('gen', start=2.0, end=22.0, gain=-5.0), L('crowd', start=4.0, end=26.0, gain=-11.0), L('machine_08', gain=-9.0), L('wind', start=100.0, end=125.0, gain=-14.0)], hp=40.0)
loop('loop_undercity_0', 16.0, 2.0, [L('dungeon', start=66.0, end=90.0), L('water_flowing', gain=-8.0), L('rumble', start=2.0, end=20.0, gain=-14.0)], hp=25.0)
loop('loop_vent_0', 12.0, 1.5, [L('gen', start=1.0, end=21.0), L('pump_01', gain=-6.0), L('noise_01', gain=-12.0)], hp=40.0)
loop('loop_vent_1', 12.0, 1.5, [L('machine_08', gain=-2.0), L('pump_02', gain=-5.0), L('machine_06', gain=-8.0), L('noise_02', gain=-12.0)], hp=40.0)


def load(root, src):
    fn = SOURCES[src][0]
    hits = [f for f in os.listdir(root) if f.endswith(fn)]
    if len(hits) != 1:
        raise SystemExit(f'{src}: {len(hits)} files match {fn}')
    sr, x = wavfile.read(os.path.join(root, hits[0]))
    x = x.astype(np.float64)
    if x.ndim > 1:
        x = x.mean(axis=1)
    return sr, x


def pitched(x, sr, pitch):
    ratio = Fraction(SR) / (Fraction(sr) * Fraction(pitch).limit_denominator(1000))
    ratio = ratio.limit_denominator(2000)
    if ratio == 1:
        return x
    return resample_poly(x, ratio.numerator, ratio.denominator, window=('kaiser', 12.0))


def highpass(x, hz):
    return sosfilt(butter(2, hz, 'high', fs=SR, output='sos'), x)


def layer_signal(root, spec):
    sr, x = load(root, spec['src'])
    s0 = int(spec.get('start', 0.0) * sr)
    s1 = int(spec['end'] * sr) if 'end' in spec else len(x)
    seg = pitched(x[s0:s1], sr, spec.get('pitch', 1.0))
    return seg / (np.abs(seg).max() or 1.0)


def render_shot(root, spec):
    out = np.zeros(1)
    for lay in spec['layers']:
        seg = layer_signal(root, lay) * 10 ** (lay['gain'] / 20)
        off = int(lay['delay'] * SR)
        if len(out) < off + len(seg):
            out = np.pad(out, (0, off + len(seg) - len(out)))
        out[off:off + len(seg)] += seg
    x = highpass(out, spec['hp'])
    pk = np.abs(x).max() or 1.0
    st = int(np.argmax(np.abs(x) > pk * 10 ** (-40 / 20)))
    x = x[max(0, st - int(0.001 * SR)):]
    idx = np.nonzero(np.abs(x) > pk * 10 ** (-55 / 20))[0]
    x = x[:idx[-1] + 1]
    if spec['maxlen']:
        x = x[:int(spec['maxlen'] * SR)]
    fade = min(int(spec['fade'] * SR), len(x) // 3)
    x[len(x) - fade:] *= 0.5 + 0.5 * np.cos(np.pi * (np.arange(fade) + 1) / fade)
    fi = int(spec['fade_in'] * SR)
    x[:fi] *= np.arange(fi) / max(fi, 1)
    return x * spec['peak'] / (np.abs(x).max() or 1.0)


def loopify(x, length, xfade):
    n, f = int(length * SR), int(xfade * SR)
    reps = int(math.ceil((n + f) / len(x)))
    s = np.tile(x, reps)[:n + f]
    w = np.linspace(0.0, np.pi / 2, f, endpoint=False)
    out = s[:n].copy()
    out[:f] = s[:f] * np.sin(w) + s[n:n + f] * np.cos(w)
    return out


def render_loop(root, spec):
    mix = np.zeros(int(spec['length'] * SR))
    for lay in spec['layers']:
        seg = layer_signal(root, lay)
        seg = highpass(seg, spec['hp'])
        seg = seg / (np.sqrt((seg ** 2).mean()) or 1.0)
        mix += loopify(seg, spec['length'], spec['xfade']) * 10 ** (lay['gain'] / 20)
    mix *= LOOP_RMS / np.sqrt((mix ** 2).mean())
    peak = np.abs(mix).max()
    if peak > LOOP_PEAK_CAP:
        mix *= LOOP_PEAK_CAP / peak
    return mix


def write(path, x):
    wavfile.write(path, SR, np.round(np.clip(x, -1, 1) * 32767).astype(np.int16))


def derive_third(outdir, name_base):
    sr, x = wavfile.read(os.path.join(outdir, name_base + '_0.wav'))
    x = x.astype(np.float64) / 32767
    y = pitched(x, SR, 0.92)
    y *= np.abs(x).max() / (np.abs(y).max() or 1.0)
    fade = min(int(0.03 * SR), len(y) // 3)
    y[len(y) - fade:] *= 0.5 + 0.5 * np.cos(np.pi * (np.arange(fade) + 1) / fade)
    write(os.path.join(outdir, name_base + '_2.wav'), y)


DERIVED = ['skill_taunt', 'skill_guard', 'skill_charge', 'skill_vent', 'skill_heal', 'skill_heal_area', 'skill_leap', 'skill_spin',
           'skill_bleed', 'skill_empower', 'skill_grenade_throw', 'skill_backjump', 'rifle_vent', 'cleaver_finisher',
           'telegraph_warn', 'telegraph_boss']


def row(name, layers, note=''):
    parts, urls, authors = [], [], []
    for lay in layers:
        _, title, url, author = SOURCES[lay['src']]
        txt = title
        if 'start' in lay and lay.get('end') is not None and lay['start'] != 0.0:
            txt += f' {lay["start"]:.1f}-{lay["end"]:.1f} s'
        if lay.get('pitch', 1.0) != 1.0:
            txt += f' x{lay["pitch"]:.2f}'
        parts.append(txt)
        if url not in urls:
            urls.append(url)
        if author not in authors:
            authors.append(author)
    return f'| {name}.wav | {" + ".join(parts)}{note} ({", ".join(urls)}) | {", ".join(authors)} | CC0 1.0 |'


if __name__ == '__main__':
    register_packs()
    root, outdir, rows_path = sys.argv[1], sys.argv[2], sys.argv[3]
    rows = {}
    for name, spec in ONE_SHOTS.items():
        write(os.path.join(outdir, name + '.wav'), render_shot(root, spec))
        rows[name] = row(name, spec['layers'])
    for name, spec in LOOPS.items():
        write(os.path.join(outdir, name + '.wav'), render_loop(root, spec))
        rows[name] = row(name, spec['layers'], ' (nahtlos, Equal-Power-Crossfade)')
    for base in DERIVED:
        derive_third(outdir, base)
        rows[base + '_2'] = base + '_2'
    json.dump(rows, open(rows_path, 'w'), indent=0)
    print(len(rows), 'files')
