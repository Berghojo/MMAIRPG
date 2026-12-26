import os
import subprocess
import sys

import numpy as np
import soundfile as sf
from scipy.signal import resample_poly

SR = 48000
LOUDNESS_DB = -18.0
PEAK_CEILING = 0.89
SEAM_SECONDS = 3.0
QUALITY = '4'

TRACKS = {
    'music_city': ('steampunk-music/allin.flac', False),
    'music_industry': ('factorio-clone-music/alex.mp3', False),
    'music_harbour': ('merchants-and-sea-salt/merchants_and_sea_salt.wav', False),
    'music_depths': ('dungeon-ambience/dungeon002_0.ogg', False),
    'music_toxic': ('horror-atmosphere/Juhani Junkala - Post Apocalyptic Wastelands _Loop Ready_.ogg', True),
    'music_science': ('the-relic-under-the-ice/the_relic_under_the_ice_0.wav', False),
    'music_night': ('fantasy-rising-moon/Rising_Moon.mp3', False),
    'music_wild': ('ruined-city-theme/Ruined City Theme.wav', True),
    'music_undercity': ('factory-ambiance/Factory.ogg', False),
    'music_combat': ('determined-pursuit-epic-orchestra-loop/determined_pursuit_loop.wav', True),
    'music_boss': ('boss-battle-music/Juhani Junkala - Epic Boss Battle [Seamlessly Looping].wav', True),
    'music_titan': ('qazijamjam-orchestral-battle-theme/QaziJamJam.wav', False),
}


def loudness(x):
    window = int(0.4 * SR)
    power = [np.mean(x[i:i + window] ** 2) for i in range(0, len(x) - window, window)]
    power = np.array(power)
    return 10 * np.log10(np.mean(power[power > np.mean(power) * 0.1]))


def without_silence(x):
    level = np.abs(x).max(1)
    loud = np.flatnonzero(level > 0.01 * level.max())
    return x[loud[0]:loud[-1] + 1]


def with_seam(x):
    n = int(SEAM_SECONDS * SR)
    t = (np.arange(n) / n)[:, None]
    head = x[:n] * np.sin(0.5 * np.pi * t) + x[-n:] * np.cos(0.5 * np.pi * t)
    return np.concatenate([head, x[n:-n]])


def main():
    root, out = sys.argv[1:3]
    chosen = set(sys.argv[3:])
    for name, (source, seamless) in TRACKS.items():
        if chosen and name not in chosen:
            continue
        x, rate = sf.read(os.path.join(root, source), always_2d=True)
        if not seamless:
            x = with_seam(without_silence(x))
        if rate != SR:
            pad = rate // 10
            looped = np.concatenate([x[-pad:], x, x[:pad]])
            y = resample_poly(looped, SR, rate, axis=0)
            first = pad * SR // rate
            x = y[first:first + int(round(len(x) * SR / rate))]
        gain = 10 ** ((LOUDNESS_DB - loudness(x)) / 20)
        gain = min(gain, PEAK_CEILING / np.abs(x).max())
        x = x * gain
        wav = os.path.join(out, name + '.tmp.wav')
        sf.write(wav, x, SR, subtype='PCM_24')
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', wav, '-map_metadata', '-1', '-fflags', '+bitexact', '-c:a', 'libvorbis', '-q:a', QUALITY, os.path.join(out, name + '.ogg')], check=True)
        os.remove(wav)
        around = np.concatenate([x[-SR // 2:], x[:SR // 2]])
        jump = np.abs(x[0] - x[-1]).max() / np.abs(np.diff(around, axis=0)).max()
        ends = [20 * np.log10(np.sqrt(np.mean(p ** 2)) + 1e-9) for p in (x[-SR // 4:], x[:SR // 4])]
        print(f'{name}: {len(x) / SR:.1f} s, Pegel {loudness(x):.1f} dB, Naht {jump:.2f}, Enden {ends[0]:.0f}/{ends[1]:.0f} dB')


if __name__ == '__main__':
    main()
