import numpy as np
from scipy.signal import fftconvolve, lfilter

METAL_DELAYS = (0.0047, 0.0071, 0.0113)
METAL_FEEDBACK = 0.55
OCTAVE = 12
ROOM_NOISE = 20240
EARLIEST_REFLECTION = 0.018
KNOWN = {'pitch', 'sub', 'metal', 'drive', 'echo', 'hall', 'wet'}


def shifted(samples, rate, halftones):
    from librosa.effects import pitch_shift
    return pitch_shift(samples, sr=rate, n_steps=halftones, n_fft=2048)


def metallic(samples, rate, share):
    ringing = np.zeros_like(samples)
    for delay in METAL_DELAYS:
        feedback = np.zeros(int(delay * rate) + 1)
        feedback[0], feedback[-1] = 1, -METAL_FEEDBACK
        ringing += lfilter([1.0], feedback, samples) / len(METAL_DELAYS)
    return (1 - share) * samples + share * ringing


def hall(samples, rate, seconds, wet):
    length = int(seconds * rate)
    time = np.arange(length) / rate
    noise = np.random.default_rng(ROOM_NOISE).normal(size=length) * np.exp(-6.9 * time / seconds)
    noise = lfilter([0.25], [1, -0.75], noise)
    noise[:int(EARLIEST_REFLECTION * rate)] = 0
    noise /= np.sqrt(np.sum(noise ** 2)) + 1e-12
    padded = np.concatenate([samples, np.zeros(int(length * 0.55))])
    return (1 - wet) * padded + wet * 1.6 * fftconvolve(padded, noise)[:len(padded)]


def with_effect(samples, rate, effect):
    unknown = set(effect) - KNOWN
    if unknown:
        raise ValueError(f'unbekannter Stimmeffekt: {sorted(unknown)}')
    voice = np.asarray(samples, dtype=np.float64)
    voice = voice / (np.max(np.abs(voice)) + 1e-9) * 0.7
    pitch = effect.get('pitch', 0)
    changed = shifted(voice, rate, pitch) if pitch else voice
    if 'sub' in effect:
        changed = changed + effect['sub'] * shifted(voice, rate, pitch - OCTAVE)
    if 'metal' in effect:
        changed = metallic(changed, rate, effect['metal'])
    if 'drive' in effect:
        changed = np.tanh(changed * effect['drive']) / np.tanh(effect['drive'])
    if 'echo' in effect:
        behind = np.zeros(int(effect['echo'] * rate))
        changed = np.concatenate([changed, behind]) + 0.4 * np.concatenate([behind, changed])
    if 'hall' in effect:
        changed = hall(changed, rate, effect['hall'], effect.get('wet', 0.2))
    return changed


def weakened(effect, strength):
    lengths = {key: effect[key] for key in ('hall', 'echo') if key in effect}
    drive = {'drive': 1 + (effect['drive'] - 1) * strength} if 'drive' in effect else {}
    return {key: value * strength for key, value in effect.items()} | lengths | drive
