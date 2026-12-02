import ctypes
import math
import os
import wave
import numpy as np

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
AUD_SRC = "/tmp/mm_cc0_audio"
AUD_OUT = os.path.join(REPO, "assets", "audio")
SR = 48000
LOOP_RMS = 0.1

_sf = ctypes.CDLL("libsndfile.so.1")


class SF_INFO(ctypes.Structure):
    _fields_ = [
        ("frames", ctypes.c_int64),
        ("samplerate", ctypes.c_int),
        ("channels", ctypes.c_int),
        ("format", ctypes.c_int),
        ("sections", ctypes.c_int),
        ("seekable", ctypes.c_int),
    ]


_sf.sf_open.restype = ctypes.c_void_p
_sf.sf_open.argtypes = [ctypes.c_char_p, ctypes.c_int, ctypes.POINTER(SF_INFO)]
_sf.sf_readf_float.restype = ctypes.c_int64
_sf.sf_readf_float.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_float), ctypes.c_int64]
_sf.sf_close.argtypes = [ctypes.c_void_p]
_sf.sf_strerror.restype = ctypes.c_char_p
_sf.sf_strerror.argtypes = [ctypes.c_void_p]

_cache = {}


def load_audio(rel_path):
    path = os.path.join(AUD_SRC, rel_path)
    if path in _cache:
        return _cache[path]
    info = SF_INFO()
    h = _sf.sf_open(path.encode("utf-8"), 0x10, ctypes.byref(info))
    if not h:
        raise RuntimeError(f"{path}: {_sf.sf_strerror(None).decode('utf-8', 'replace')}")
    n, ch = info.frames, info.channels
    buf = np.empty(n * ch, dtype=np.float32)
    got = _sf.sf_readf_float(h, buf.ctypes.data_as(ctypes.POINTER(ctypes.c_float)), n)
    _sf.sf_close(h)
    arr = buf[: got * ch]
    mono = arr.reshape(got, ch).mean(axis=1) if ch > 1 else arr.copy()
    _cache[path] = (info.samplerate, mono)
    return _cache[path]


def resample_np(x, sr_in, pitch=1.0):
    step = sr_in * pitch / SR
    if abs(step - 1.0) < 1e-6:
        return x.astype(np.float64, copy=True)
    n_out = max(1, int(len(x) / step))
    t = np.arange(n_out, dtype=np.float64) * step
    t = np.clip(t, 0.0, max(0.0, len(x) - 1.0001))
    i0 = t.astype(np.int64)
    frac = t - i0
    i1 = np.minimum(i0 + 1, len(x) - 1)
    return x[i0].astype(np.float64) * (1.0 - frac) + x[i1].astype(np.float64) * frac


def highpass(x, fc=25.0):
    a = math.exp(-2.0 * math.pi * fc / SR)
    y = np.empty_like(x)
    px = 0.0
    py = 0.0
    for i in range(len(x)):
        v = float(x[i])
        py = a * (py + v - px)
        px = v
        y[i] = py
    return y


def lowpass(x, fc=4500.0):
    a = 1.0 - math.exp(-2.0 * math.pi * fc / SR)
    y = np.empty_like(x)
    py = 0.0
    for i in range(len(x)):
        py += a * (float(x[i]) - py)
        y[i] = py
    return y


def mix_layers(layers):
    out = None
    for spec in layers:
        sr, x = load_audio(spec["src"])
        s0 = int(spec.get("start", 0.0) * sr)
        s1 = int(spec["end"] * sr) if "end" in spec else len(x)
        seg = x[max(0, s0) : min(len(x), s1)]
        seg = resample_np(seg, sr, spec.get("pitch", 1.0))
        pk = float(np.max(np.abs(seg))) if len(seg) else 1.0
        if pk > 1e-9:
            seg = seg / pk
        gain = 10.0 ** (spec.get("gain_db", 0.0) / 20.0)
        off = int(spec.get("delay", 0.0) * SR)
        need = off + len(seg)
        if out is None:
            out = np.zeros(need, dtype=np.float64)
        elif len(out) < need:
            out = np.pad(out, (0, need - len(out)))
        out[off : off + len(seg)] += seg * gain
    return out


def render_oneshot(layers, peak=0.82, hp=25.0, lp=None, maxlen=None, fade=0.025, lead_silence=0.0, trim_db=-40.0):
    x = mix_layers(layers)
    x = highpass(x, hp)
    if lp is not None:
        x = lowpass(x, lp)
    pk = float(np.max(np.abs(x))) or 1e-9
    thr = pk * (10.0 ** (trim_db / 20.0))
    idx = np.flatnonzero(np.abs(x) > thr)
    if len(idx):
        st = max(0, int(idx[0]) - int(0.001 * SR))
        x = x[st:]
    thr2 = pk * (10.0 ** (-55.0 / 20.0))
    idx2 = np.flatnonzero(np.abs(x) > thr2)
    if len(idx2):
        x = x[: int(idx2[-1]) + 1]
    if maxlen is not None and len(x) > int(maxlen * SR):
        x = x[: int(maxlen * SR)]
    if len(x) < 1200:
        x = np.pad(x, (0, 1200 - len(x)))
    fi = min(int(0.001 * SR), len(x) // 4)
    if fi > 1:
        x[:fi] *= np.linspace(0.0, 1.0, fi)
    fo = min(int(fade * SR), len(x) // 3)
    if fo > 1:
        t = np.linspace(0.0, math.pi, fo)
        x[-fo:] *= 0.5 + 0.5 * np.cos(t)
    if lead_silence > 0.0:
        x = np.concatenate([np.zeros(int(lead_silence * SR), dtype=np.float64), x])
    x = x - float(np.mean(x))
    pk = float(np.max(np.abs(x))) or 1e-9
    x = x * (peak / pk)
    return np.clip(x, -0.99, 0.99)


def render_loop(layers, dur=4.5, xfade=0.8, hp=30.0, lp=None, target_rms=LOOP_RMS, target_peak=None):
    x = mix_layers(layers)
    x = highpass(x, hp)
    if lp is not None:
        x = lowpass(x, lp)
    need = int((dur + xfade) * SR)
    if len(x) < need + int(0.2 * SR):
        reps = int(math.ceil((need + int(0.4 * SR)) / max(1, len(x))))
        x = np.tile(x, reps)
    start = min(int(0.15 * SR), max(0, len(x) - need))
    seg = x[start : start + need]
    n = int(dur * SR)
    xf = int(xfade * SR)
    body = seg[:n].copy()
    tail = seg[n : n + xf]
    t = np.linspace(0.0, 0.5 * math.pi, xf)
    w_in = np.sin(t)
    w_out = np.cos(t)
    body[:xf] = body[:xf] * w_in + tail * w_out
    body = body - float(np.mean(body))
    if target_peak is not None:
        pk = float(np.max(np.abs(body))) or 1e-9
        body = body * (target_peak / pk)
    else:
        rms = math.sqrt(float(np.mean(body * body))) or 1e-9
        body = body * (target_rms / rms)
        pk = float(np.max(np.abs(body)))
        if pk > 0.95:
            body = np.tanh(body * 1.4)
            rms = math.sqrt(float(np.mean(body * body))) or 1e-9
            body = body * (target_rms / rms)
    return np.clip(body, -0.99, 0.99)


def write_wav(name, x):
    path = os.path.join(AUD_OUT, name + ".wav")
    pcm = np.clip(np.round(x * 32767.0), -32767, 32767).astype(np.int16)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(pcm.tobytes())
    rms = math.sqrt(float(np.mean(x * x)))
    pk = float(np.max(np.abs(x)))
    return len(x) / SR, pk, rms


PACKS = {
    "100": ("100 CC0 SFX", "https://opengameart.org/content/100-cc0-sfx", "aijikl"),
    "scifi": ("50 CC0 Sci-Fi SFX", "https://opengameart.org/content/50-cc0-sci-fi-sfx", "VividLegends"),
    "rpg": ("RPG Sound Pack", "https://opengameart.org/content/rpg-sound-pack", "HaelDB"),
    "steam": ("Steam Release Sounds", "https://opengameart.org/content/steam-release-sounds", "XilliX"),
    "whistle": ("Steam Whistle", "https://opengameart.org/content/steam-whistle", "ulf"),
    "boiler": ("Generator Loop", "https://opengameart.org/content/generator-loop", "OpenGameArt CC0 contributor"),
    "wind": ("Wind Whoosh Loop", "https://opengameart.org/content/wind-whoosh-loop", "OpenGameArt CC0 contributor"),
    "city": ("Busy Cyberworld", "https://opengameart.org/content/busy-cyberworld", "2DPIXX"),
    "drip": ("Dripping Water / Basement Atmo", "https://opengameart.org/content/dripping-water-basement-atmosphere", "supergamez2014"),
    "cure": ("Cure Magic", "https://opengameart.org/content/cure-magic", "OpenGameArt CC0 contributor"),
}

P100 = "unpacked/100_cc0_sfx"
PSCI = "unpacked/50_cc0_scifi"
PRPG = "unpacked/rpg_sound_pack/RPG Sound Pack"
PSTM = "unpacked/steam_release"
PCUR = "unpacked/cure_magic"

RECIPES = [
    ("kill_0", "oneshot", {"layers": [{"src": f"{P100}/gong_01.ogg", "pitch": 0.72}, {"src": f"{P100}/hit_03.ogg", "pitch": 0.8, "gain_db": -3}], "peak": 0.88, "maxlen": 0.85}, ["100"]),
    ("kill_1", "oneshot", {"layers": [{"src": f"{P100}/gong_02.ogg", "pitch": 0.76}, {"src": f"{P100}/hit_04.ogg", "pitch": 0.82, "gain_db": -3}], "peak": 0.88, "maxlen": 0.85}, ["100"]),
    ("kill_2", "oneshot", {"layers": [{"src": f"{P100}/gong_01.ogg", "pitch": 0.68}, {"src": f"{P100}/metal_05.ogg", "pitch": 0.7, "gain_db": -4}], "peak": 0.88, "maxlen": 0.85}, ["100"]),

    ("skill_taunt_0", "oneshot", {"layers": [{"src": f"{P100}/gong_01.ogg", "pitch": 0.9}, {"src": f"{P100}/metal_07.ogg", "gain_db": -4}, {"src": f"{PRPG}/NPC/giant/giant1.wav", "pitch": 0.95, "gain_db": -5}], "peak": 0.85, "maxlen": 0.9}, ["100", "rpg"]),
    ("skill_taunt_1", "oneshot", {"layers": [{"src": f"{P100}/gong_02.ogg", "pitch": 0.86}, {"src": f"{P100}/metal_08.ogg", "gain_db": -4}, {"src": f"{PRPG}/NPC/giant/giant2.wav", "pitch": 0.95, "gain_db": -5}], "peak": 0.85, "maxlen": 0.9}, ["100", "rpg"]),

    ("skill_guard_0", "oneshot", {"layers": [{"src": f"{P100}/metal_08.ogg", "pitch": 0.9}, {"src": f"{P100}/slam_03.ogg", "gain_db": -4}, {"src": f"{PRPG}/inventory/chainmail1.wav", "gain_db": -6}], "peak": 0.82, "maxlen": 0.65}, ["100", "rpg"]),
    ("skill_guard_1", "oneshot", {"layers": [{"src": f"{P100}/metal_09.ogg", "pitch": 0.92}, {"src": f"{P100}/slam_04.ogg", "gain_db": -4}, {"src": f"{PRPG}/inventory/chainmail2.wav", "gain_db": -6}], "peak": 0.82, "maxlen": 0.65}, ["100", "rpg"]),

    ("skill_charge_0", "oneshot", {"layers": [{"src": f"{PSTM}/steam hisses - Marker #1.wav", "pitch": 0.9}, {"src": f"{P100}/slam_05.ogg", "gain_db": -2}], "peak": 0.86, "maxlen": 0.75}, ["steam", "100"]),
    ("skill_charge_1", "oneshot", {"layers": [{"src": f"{PSTM}/steam hisses - Marker #2.wav", "pitch": 0.95}, {"src": f"{P100}/slam_06.ogg", "gain_db": -2}], "peak": 0.86, "maxlen": 0.75}, ["steam", "100"]),

    ("skill_vent_0", "oneshot", {"layers": [{"src": f"{PSTM}/steam hisses - Marker #2.wav", "pitch": 0.85}, {"src": f"{P100}/explosion.ogg", "pitch": 0.9, "gain_db": -3}], "peak": 0.9, "maxlen": 0.9}, ["steam", "100"]),
    ("skill_vent_1", "oneshot", {"layers": [{"src": f"{PSTM}/steam hisses - Marker #5.wav", "pitch": 0.88}, {"src": f"{P100}/slam_07.ogg", "pitch": 0.82, "gain_db": -2}], "peak": 0.9, "maxlen": 0.9}, ["steam", "100"]),

    ("skill_heal_0", "oneshot", {"layers": [{"src": f"{PCUR}/Cure1.wav", "pitch": 1.0}], "peak": 0.76, "maxlen": 1.0}, ["cure"]),
    ("skill_heal_1", "oneshot", {"layers": [{"src": f"{PCUR}/Cure2.wav", "pitch": 1.02}], "peak": 0.76, "maxlen": 1.0}, ["cure"]),

    ("skill_heal_area_0", "oneshot", {"layers": [{"src": f"{PCUR}/Cure5.wav", "pitch": 0.95}, {"src": f"{PRPG}/battle/magic1.wav", "gain_db": -5}], "peak": 0.82, "maxlen": 1.25}, ["cure", "rpg"]),
    ("skill_heal_area_1", "oneshot", {"layers": [{"src": f"{PCUR}/Cure6.wav", "pitch": 0.98}, {"src": f"{PRPG}/battle/spell.wav", "gain_db": -5}], "peak": 0.82, "maxlen": 1.25}, ["cure", "rpg"]),

    ("skill_shot_0", "oneshot", {"layers": [{"src": f"{P100}/shot_01.ogg", "pitch": 0.78}, {"src": f"{P100}/explosion.ogg", "pitch": 0.85, "gain_db": -3}, {"src": f"{PSTM}/steam hisses - Marker #3.wav", "delay": 0.04, "gain_db": -7}], "peak": 0.95, "hp": 45.0, "maxlen": 1.1}, ["100", "steam"]),
    ("skill_shot_1", "oneshot", {"layers": [{"src": f"{P100}/shot_02.ogg", "pitch": 0.76}, {"src": f"{P100}/explosion.ogg", "pitch": 0.82, "gain_db": -3}, {"src": f"{PSTM}/steam hisses - Marker #4.wav", "delay": 0.04, "gain_db": -7}], "peak": 0.95, "hp": 45.0, "maxlen": 1.1}, ["100", "steam"]),
    ("skill_shot_2", "oneshot", {"layers": [{"src": f"{P100}/shot_01.ogg", "pitch": 0.82}, {"src": f"{PSCI}/explosion_01.ogg", "pitch": 0.9, "gain_db": -4}, {"src": f"{PSTM}/steam hisses - Marker #1.wav", "delay": 0.05, "gain_db": -7}], "peak": 0.95, "hp": 45.0, "maxlen": 1.1}, ["100", "scifi", "steam"]),

    ("skill_leap_0", "oneshot", {"layers": [{"src": f"{P100}/spring_03.ogg", "pitch": 0.95}, {"src": f"{PRPG}/battle/swing2.wav", "gain_db": -3}], "peak": 0.8, "maxlen": 0.55}, ["100", "rpg"]),
    ("skill_leap_1", "oneshot", {"layers": [{"src": f"{P100}/spring_04.ogg", "pitch": 0.95}, {"src": f"{PRPG}/battle/swing3.wav", "gain_db": -3}], "peak": 0.8, "maxlen": 0.55}, ["100", "rpg"]),

    ("skill_spin_0", "oneshot", {"layers": [{"src": f"{PRPG}/battle/swing.wav", "pitch": 0.9}, {"src": f"{PRPG}/battle/swing3.wav", "pitch": 0.95, "delay": 0.14}, {"src": f"{PRPG}/battle/sword-unsheathe.wav", "gain_db": -5}], "peak": 0.84, "maxlen": 0.7}, ["rpg"]),
    ("skill_spin_1", "oneshot", {"layers": [{"src": f"{PRPG}/battle/swing2.wav", "pitch": 0.88}, {"src": f"{PRPG}/battle/swing.wav", "pitch": 0.94, "delay": 0.14}, {"src": f"{PRPG}/battle/sword-unsheathe3.wav", "gain_db": -5}], "peak": 0.84, "maxlen": 0.7}, ["rpg"]),

    ("skill_bleed_0", "oneshot", {"layers": [{"src": f"{PRPG}/battle/sword-unsheathe2.wav", "pitch": 1.05}, {"src": f"{P100}/metal_03.ogg", "pitch": 1.1, "gain_db": -4}], "peak": 0.85, "maxlen": 0.55}, ["rpg", "100"]),
    ("skill_bleed_1", "oneshot", {"layers": [{"src": f"{PRPG}/battle/sword-unsheathe5.wav", "pitch": 1.02}, {"src": f"{P100}/metal_04.ogg", "pitch": 1.08, "gain_db": -4}], "peak": 0.85, "maxlen": 0.55}, ["rpg", "100"]),

    ("skill_empower_0", "oneshot", {"layers": [{"src": f"{PSCI}/teleport_01.ogg", "pitch": 0.85}, {"src": f"{PSTM}/steam hisses - Marker #4.wav", "gain_db": -5}], "peak": 0.82, "maxlen": 0.95}, ["scifi", "steam"]),
    ("skill_empower_1", "oneshot", {"layers": [{"src": f"{PSCI}/teleport_02.ogg", "pitch": 0.88}, {"src": f"{PSTM}/steam hisses - Marker #3.wav", "gain_db": -5}], "peak": 0.82, "maxlen": 0.95}, ["scifi", "steam"]),

    ("skill_grenade_throw_0", "oneshot", {"layers": [{"src": f"{PRPG}/battle/swing2.wav", "pitch": 1.1}, {"src": f"{P100}/switch_01.ogg", "gain_db": -6}], "peak": 0.74, "maxlen": 0.45}, ["rpg", "100"]),
    ("skill_grenade_throw_1", "oneshot", {"layers": [{"src": f"{PRPG}/battle/swing.wav", "pitch": 1.12}, {"src": f"{P100}/switch_02.ogg", "gain_db": -6}], "peak": 0.74, "maxlen": 0.45}, ["rpg", "100"]),

    ("skill_backjump_0", "oneshot", {"layers": [{"src": f"{PSTM}/steam hisses - Marker #5.wav", "pitch": 1.1}, {"src": f"{P100}/spring_06.ogg", "gain_db": -4}], "peak": 0.8, "maxlen": 0.5}, ["steam", "100"]),
    ("skill_backjump_1", "oneshot", {"layers": [{"src": f"{PSTM}/steam hisses - Marker #1.wav", "pitch": 1.12}, {"src": f"{P100}/spring_07.ogg", "gain_db": -4}], "peak": 0.8, "maxlen": 0.5}, ["steam", "100"]),

    ("heal_tick_0", "oneshot", {"layers": [{"src": f"{PCUR}/Cure3.wav", "pitch": 1.15}], "peak": 0.56, "maxlen": 0.42}, ["cure"]),
    ("heal_tick_1", "oneshot", {"layers": [{"src": f"{PCUR}/Cure4.wav", "pitch": 1.18}], "peak": 0.56, "maxlen": 0.42}, ["cure"]),
    ("heal_tick_2", "oneshot", {"layers": [{"src": f"{PCUR}/Cure7.wav", "pitch": 1.12}], "peak": 0.56, "maxlen": 0.42}, ["cure"]),

    ("telegraph_warn_0", "oneshot", {"layers": [{"src": "raw/steam_whistle__steamwhistle_0.wav", "pitch": 1.15}, {"src": f"{P100}/machine_01.ogg", "gain_db": -6}], "peak": 0.78, "maxlen": 0.7}, ["whistle", "100"]),
    ("telegraph_warn_1", "oneshot", {"layers": [{"src": "raw/steam_whistle__steamwhistle_0.wav", "pitch": 1.22}, {"src": f"{P100}/machine_02.ogg", "gain_db": -6}], "peak": 0.78, "maxlen": 0.7}, ["whistle", "100"]),

    ("telegraph_boss_0", "oneshot", {"layers": [{"src": "raw/steam_whistle__steam_whistle.wav", "pitch": 0.58}, {"src": f"{P100}/gong_02.ogg", "pitch": 0.65, "gain_db": -5}], "peak": 0.88, "maxlen": 1.35}, ["whistle", "100"]),
    ("telegraph_boss_1", "oneshot", {"layers": [{"src": "raw/steam_whistle__steam_whistle.wav", "pitch": 0.54}, {"src": f"{P100}/gong_01.ogg", "pitch": 0.62, "gain_db": -5}], "peak": 0.88, "maxlen": 1.35}, ["whistle", "100"]),

    ("ricochet_0", "oneshot", {"layers": [{"src": f"{P100}/metal_01.ogg", "pitch": 1.45}, {"src": f"{P100}/spring_01.ogg", "pitch": 1.3, "gain_db": -6}], "peak": 0.76, "maxlen": 0.42}, ["100"]),
    ("ricochet_1", "oneshot", {"layers": [{"src": f"{P100}/metal_02.ogg", "pitch": 1.5}, {"src": f"{P100}/spring_02.ogg", "pitch": 1.35, "gain_db": -6}], "peak": 0.76, "maxlen": 0.42}, ["100"]),
    ("ricochet_2", "oneshot", {"layers": [{"src": f"{P100}/metal_04.ogg", "pitch": 1.4}, {"src": f"{P100}/spring_05.ogg", "pitch": 1.28, "gain_db": -6}], "peak": 0.76, "maxlen": 0.42}, ["100"]),

    ("amb_drip_0", "oneshot", {"layers": [{"src": f"{P100}/plop_01.ogg", "pitch": 1.15}], "peak": 0.55, "maxlen": 0.35}, ["100"]),
    ("amb_drip_1", "oneshot", {"layers": [{"src": f"{P100}/plop_02.ogg", "pitch": 1.05}], "peak": 0.55, "maxlen": 0.35}, ["100"]),
    ("amb_drip_2", "oneshot", {"layers": [{"src": f"{P100}/splash_01.ogg", "pitch": 1.35}], "peak": 0.55, "maxlen": 0.35}, ["100"]),

    ("amb_groan_0", "oneshot", {"layers": [{"src": f"{P100}/door_open.ogg", "pitch": 0.55}, {"src": f"{P100}/metal_11.ogg", "pitch": 0.55, "gain_db": -6}], "peak": 0.68, "lp": 1600.0, "maxlen": 1.6}, ["100"]),
    ("amb_groan_1", "oneshot", {"layers": [{"src": f"{P100}/door_01.ogg", "pitch": 0.52}, {"src": f"{P100}/metal_12.ogg", "pitch": 0.58, "gain_db": -6}], "peak": 0.68, "lp": 1600.0, "maxlen": 1.6}, ["100"]),

    ("dodge_automaton_0", "oneshot", {"layers": [{"src": f"{P100}/machine_02.ogg", "pitch": 1.25}, {"src": f"{PSTM}/steam hisses - Marker #1.wav", "pitch": 1.2, "gain_db": -5}], "peak": 0.72, "maxlen": 0.19}, ["100", "steam"]),
    ("dodge_automaton_1", "oneshot", {"layers": [{"src": f"{P100}/machine_03.ogg", "pitch": 1.28}, {"src": f"{PSTM}/steam hisses - Marker #2.wav", "pitch": 1.22, "gain_db": -5}], "peak": 0.72, "maxlen": 0.19}, ["100", "steam"]),
    ("dodge_automaton_2", "oneshot", {"layers": [{"src": f"{P100}/machine_01.ogg", "pitch": 1.2}, {"src": f"{PSTM}/steam hisses - Marker #3.wav", "pitch": 1.25, "gain_db": -5}], "peak": 0.72, "maxlen": 0.19}, ["100", "steam"]),

    ("spark_heal_0", "oneshot", {"layers": [{"src": f"{PCUR}/Cure8.wav", "pitch": 1.25}, {"src": f"{PRPG}/inventory/metal-small1.wav", "gain_db": -8}], "peak": 0.55, "maxlen": 0.35}, ["cure", "rpg"]),
    ("spark_heal_1", "oneshot", {"layers": [{"src": f"{PCUR}/Cure3.wav", "pitch": 1.3}, {"src": f"{PRPG}/inventory/metal-small2.wav", "gain_db": -8}], "peak": 0.55, "maxlen": 0.35}, ["cure", "rpg"]),
    ("spark_heal_2", "oneshot", {"layers": [{"src": f"{PCUR}/Cure4.wav", "pitch": 1.28}, {"src": f"{PRPG}/inventory/metal-small3.wav", "gain_db": -8}], "peak": 0.55, "maxlen": 0.35}, ["cure", "rpg"]),
    ("spark_heal_3", "oneshot", {"layers": [{"src": f"{PCUR}/Cure7.wav", "pitch": 1.22}, {"src": f"{PRPG}/inventory/metal-small1.wav", "pitch": 1.1, "gain_db": -8}], "peak": 0.55, "maxlen": 0.35}, ["cure", "rpg"]),

    ("cleaver_finisher_0", "oneshot", {"layers": [{"src": f"{PRPG}/battle/swing3.wav", "pitch": 0.72}, {"src": f"{PRPG}/battle/sword-unsheathe4.wav", "pitch": 0.82, "gain_db": -4}, {"src": f"{PRPG}/battle/swing.wav", "pitch": 0.76, "delay": 0.05, "gain_db": -2}], "peak": 0.86, "maxlen": 0.6}, ["rpg"]),
    ("cleaver_finisher_1", "oneshot", {"layers": [{"src": f"{PRPG}/battle/swing.wav", "pitch": 0.7}, {"src": f"{PRPG}/battle/sword-unsheathe5.wav", "pitch": 0.8, "gain_db": -4}, {"src": f"{PRPG}/battle/swing2.wav", "pitch": 0.74, "delay": 0.05, "gain_db": -2}], "peak": 0.86, "maxlen": 0.6}, ["rpg"]),

    ("cleaver_second_hit_0", "oneshot", {"layers": [{"src": f"{P100}/hit_01.ogg", "pitch": 0.88}, {"src": f"{P100}/metal_06.ogg", "pitch": 0.9, "gain_db": -5}], "peak": 0.88, "maxlen": 0.28, "lead_silence": 0.072}, ["100"]),
    ("cleaver_second_hit_1", "oneshot", {"layers": [{"src": f"{P100}/hit_02.ogg", "pitch": 0.9}, {"src": f"{P100}/metal_05.ogg", "pitch": 0.92, "gain_db": -5}], "peak": 0.88, "maxlen": 0.28, "lead_silence": 0.072}, ["100"]),
    ("cleaver_second_hit_2", "oneshot", {"layers": [{"src": f"{P100}/hit_03.ogg", "pitch": 0.86}, {"src": f"{P100}/metal_07.ogg", "pitch": 0.88, "gain_db": -5}], "peak": 0.88, "maxlen": 0.28, "lead_silence": 0.072}, ["100"]),
    ("cleaver_second_hit_3", "oneshot", {"layers": [{"src": f"{P100}/hit_04.ogg", "pitch": 0.92}, {"src": f"{P100}/metal_08.ogg", "pitch": 0.94, "gain_db": -5}], "peak": 0.88, "maxlen": 0.28, "lead_silence": 0.072}, ["100"]),

    ("rifle_vent_0", "oneshot", {"layers": [{"src": f"{PSTM}/steam hisses - Marker #3.wav", "pitch": 1.15}], "peak": 0.65, "maxlen": 0.36}, ["steam"]),
    ("rifle_vent_1", "oneshot", {"layers": [{"src": f"{PSTM}/steam hisses - Marker #4.wav", "pitch": 1.12}], "peak": 0.65, "maxlen": 0.36}, ["steam"]),

    ("grenade_fuse_loop_0", "loop", {"layers": [{"src": f"{PSTM}/steam hisses - Marker #5.wav", "pitch": 1.15}, {"src": f"{P100}/noise_01.ogg", "gain_db": -8}], "dur": 1.2, "xfade": 0.25, "hp": 600.0, "target_peak": 0.70}, ["steam", "100"]),
    ("loop_world_0", "loop", {"layers": [{"src": "raw/wind_whoosh__wind woosh loop.ogg", "pitch": 0.95}], "dur": 4.8, "xfade": 0.9, "hp": 35.0, "lp": 2400.0, "target_rms": LOOP_RMS}, ["wind"]),
    ("loop_city_0", "loop", {"layers": [{"src": "raw/city_ambient__busy_cyberworld.ogg", "pitch": 0.92}, {"src": "raw/steam_boiler__generator_loop.wav", "pitch": 0.9, "gain_db": -10}], "dur": 5.0, "xfade": 1.0, "hp": 40.0, "lp": 3200.0, "target_rms": LOOP_RMS}, ["city", "boiler"]),
    ("loop_undercity_0", "loop", {"layers": [{"src": "raw/dripping_water__atmosbasement.mp3_.flac", "pitch": 1.0}], "dur": 5.0, "xfade": 1.0, "hp": 30.0, "lp": 3800.0, "target_rms": LOOP_RMS}, ["drip"]),
    ("loop_vent_0", "loop", {"layers": [{"src": "raw/steam_boiler__generator_loop.wav", "pitch": 1.0}, {"src": f"{PSCI}/loop_machine_01.ogg", "pitch": 0.95, "gain_db": -8}], "dur": 3.2, "xfade": 0.65, "hp": 60.0, "lp": 4200.0, "target_rms": LOOP_RMS}, ["boiler", "scifi"]),
    ("loop_vent_1", "loop", {"layers": [{"src": "raw/steam_boiler__generator_loop.wav", "pitch": 1.08}, {"src": f"{PSCI}/loop_machine_02.ogg", "pitch": 0.92, "gain_db": -8}], "dur": 3.2, "xfade": 0.65, "hp": 60.0, "lp": 4200.0, "target_rms": LOOP_RMS}, ["boiler", "scifi"]),
]

new_rows = []
for name, kind, params, pack_keys in RECIPES:
    if kind == "oneshot":
        x = render_oneshot(**params)
    else:
        x = render_loop(**params)
    dur, pk, rms = write_wav(name, x)
    seam = abs(float(x[0] - x[-1]))
    print(f"ok {name:24s} dur={dur:5.2f}s pk={pk:.2f} rms={rms:.3f} seam={seam:.4f}")
    srcs = []
    authors = []
    for k in pack_keys:
        title, url, auth = PACKS[k]
        srcs.append(f'"{title}" ({url})')
        if auth not in authors:
            authors.append(auth)
    new_rows.append(f"| {name}.wav | {' + '.join(srcs)} | {', '.join(authors)} | CC0 1.0 |")

lic_path = os.path.join(AUD_OUT, "LICENSES.md")
with open(lic_path, "r", encoding="utf-8") as f:
    txt = f.read()

txt = txt.replace(
    "Optionale Tonaufnahmen, die die prozedurale Synthese einzelner Klaenge ersetzen\n(`buildSoundBank`, engine/audio/sounds.cpp). Fehlt eine Datei, wird der Klang wie\nbisher synthetisiert - Tests und Headless-Laeufe brauchen diesen Ordner nicht.",
    "Vollstaendige CC0-1.0-Tonaufnahmen fuer alle 54 Spielklaenge (`Sfx::Count`,\neinschliesslich aller 5 nahtlosen Schleifen) in `buildSoundBank` (engine/audio/sounds.cpp)."
)
txt = txt.replace(
    "- Schleifen (`loop_*`) bleiben synthetisch, damit sie nahtlos sind; Dateien dafuer\n  werden ignoriert.",
    "- Schleifen (`loop_*`, `grenade_fuse_loop`) sind nahtlos per Equal-Power-Crossfade\n  geschnitten und werden ebenfalls aus WAV-Dateien geladen (`LOOP_RMS = 0.1`)."
)

existing_files = set()
for line in txt.splitlines():
    if line.startswith("| ") and ".wav |" in line:
        existing_files.add(line.split("|")[1].strip())

add = [r for r in new_rows if r.split("|")[1].strip() not in existing_files]
if add:
    txt = txt.rstrip() + "\n" + "\n".join(add) + "\n"
with open(lic_path, "w", encoding="utf-8") as f:
    f.write(txt)
print(f"Wrote {len(RECIPES)} CC0 WAV files and updated LICENSES.md (+{len(add)} rows)")
