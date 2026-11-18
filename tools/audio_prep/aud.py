"""Decode (libsndfile via ctypes), analyse, cut, mix, resample, normalise, write mono 48k 16-bit WAV."""
import ctypes, ctypes.util, math, sys, json, wave, struct, array, os

_sf = ctypes.CDLL('libsndfile.so.1')
class SF_INFO(ctypes.Structure):
    _fields_ = [('frames', ctypes.c_int64), ('samplerate', ctypes.c_int), ('channels', ctypes.c_int),
                ('format', ctypes.c_int), ('sections', ctypes.c_int), ('seekable', ctypes.c_int)]
_sf.sf_open.restype = ctypes.c_void_p
_sf.sf_open.argtypes = [ctypes.c_char_p, ctypes.c_int, ctypes.POINTER(SF_INFO)]
_sf.sf_readf_float.restype = ctypes.c_int64
_sf.sf_readf_float.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_float), ctypes.c_int64]
_sf.sf_close.argtypes = [ctypes.c_void_p]
_sf.sf_strerror.restype = ctypes.c_char_p
_sf.sf_strerror.argtypes = [ctypes.c_void_p]

SR = 48000
_cache = {}
def load(path):
    if path in _cache: return _cache[path]
    info = SF_INFO()
    h = _sf.sf_open(path.encode(), 0x10, ctypes.byref(info))
    if not h: raise RuntimeError(path + ': ' + _sf.sf_strerror(None).decode())
    n = info.frames; ch = info.channels
    if n <= 0 or n > 48000 * 600 or ch < 1 or ch > 8: raise RuntimeError('bad dims')
    buf = (ctypes.c_float * (n * ch))()
    got = _sf.sf_readf_float(h, buf, n); _sf.sf_close(h)
    a = array.array('f', bytes(buf)[:got * ch * 4])
    mono = [sum(a[i*ch:(i+1)*ch]) / ch for i in range(got)] if ch > 1 else list(a)
    _cache[path] = (info.samplerate, mono)
    return _cache[path]

def resample(x, sr_in, ratio_pitch=1.0):
    """Windowed sinc; ratio_pitch>1 raises pitch (shorter)."""
    step = sr_in * ratio_pitch / SR
    if abs(step - 1.0) < 1e-9: return list(x)
    n_out = int(len(x) / step)
    cutoff = min(1.0, 1.0 / step) * 0.95
    W = 16; out = [0.0] * n_out; N = len(x)
    for i in range(n_out):
        t = i * step; c = int(t); acc = 0.0; ws = 0.0
        for k in range(c - W + 1, c + W + 1):
            if 0 <= k < N:
                d = t - k
                if abs(d) < 1e-9: s = 1.0
                else:
                    a = math.pi * d * cutoff; s = math.sin(a) / a
                w = 0.5 + 0.5 * math.cos(math.pi * d / W) if abs(d) < W else 0.0
                acc += x[k] * s * w; ws += s * w
        out[i] = acc * cutoff if False else acc / ws if ws else 0.0
    return out

def env(x, sr, win=0.005):
    n = max(1, int(sr * win)); return [max(abs(v) for v in x[i:i+n]) for i in range(0, len(x), n)], n

def db(v): return 20 * math.log10(max(v, 1e-9))

def info(path):
    sr, x = load(path)
    pk = max(abs(v) for v in x) or 1e-9
    rms = math.sqrt(sum(v*v for v in x) / len(x))
    e, n = env(x, sr, 0.01)
    # onsets: rise above -20 dB rel peak after being below -35 dB
    ons = []; armed = True
    for i, v in enumerate(e):
        r = db(v / pk)
        if armed and r > -20: ons.append(round(i * n / sr, 3)); armed = False
        elif r < -35: armed = True
    # zero-crossing rate as brightness proxy
    zc = sum(1 for i in range(1, len(x)) if (x[i-1] < 0) != (x[i] < 0)) / (len(x) / sr)
    # duration until signal stays below -40 dB rel peak
    last = max((i for i, v in enumerate(e) if db(v/pk) > -40), default=0)
    print(f'{os.path.basename(path):34s} sr={sr} dur={len(x)/sr:6.3f} active={last*n/sr:6.3f} pk={db(pk):6.1f} rms={db(rms):6.1f} zcr={zc:7.0f} onsets={ons[:12]}')

def render(spec, srcroot):
    out = None
    for L in spec['layers']:
        sr, x = load(os.path.join(srcroot, L['src']))
        s0 = int(L.get('start', 0) * sr); s1 = int(L['end'] * sr) if 'end' in L else len(x)
        seg = x[s0:s1]
        seg = resample(seg, sr, L.get('pitch', 1.0))
        m = max((abs(v) for v in seg), default=0) or 1.0
        seg = [v / m for v in seg]
        g = 10 ** (L.get('gain_db', 0) / 20)
        off = int(L.get('delay', 0) * SR)
        if out is None: out = []
        need = off + len(seg)
        if len(out) < need: out += [0.0] * (need - len(out))
        for i, v in enumerate(seg): out[off + i] += v * g
    x = out
    # DC removal (one-pole highpass ~20 Hz) + optional extra highpass
    hp = spec.get('highpass', 20.0)
    a = math.exp(-2 * math.pi * hp / SR); y = []; px = 0.0; py = 0.0
    for v in x:
        py = a * (py + v - px); px = v; y.append(py)
    x = y
    pk = max(abs(v) for v in x) or 1e-9
    # trim leading silence: first sample above -40 dB rel peak, back off 1 ms
    thr = pk * 10 ** (spec.get('trim_db', -40) / 20)
    st = next(i for i, v in enumerate(x) if abs(v) > thr); st = max(0, st - int(0.001 * SR))
    x = x[st:]
    # trim trailing: after last sample above -55 dB rel peak
    thr2 = pk * 10 ** (-55 / 20)
    en = max(i for i, v in enumerate(x) if abs(v) > thr2) + 1
    x = x[:en]
    if 'maxlen' in spec: x = x[:int(spec['maxlen'] * SR)]
    fade = int(spec.get('fade', 0.02) * SR); fade = min(fade, len(x) // 3)
    for i in range(fade): x[len(x) - fade + i] *= 0.5 + 0.5 * math.cos(math.pi * (i + 1) / fade)
    fi = int(0.0005 * SR)
    for i in range(fi): x[i] *= i / fi
    pk = max(abs(v) for v in x) or 1e-9
    target = 10 ** (spec.get('peak_db', -1.0) / 20)
    x = [v * target / pk for v in x]
    return x

def write(path, x):
    w = wave.open(path, 'wb'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
    w.writeframes(array.array('h', [max(-32767, min(32767, int(round(v * 32767)))) for v in x]).tobytes()); w.close()

if __name__ == '__main__':
    if sys.argv[1] == 'info':
        for p in sys.argv[2:]:
            try: info(p)
            except Exception as e: print(p, 'ERR', e)
    elif sys.argv[1] == 'build':
        recipe = json.load(open(sys.argv[2])); srcroot = sys.argv[3]; outdir = sys.argv[4]
        only = set(sys.argv[5:])
        for name, spec in recipe.items():
            if only and name.rsplit('_', 1)[0] not in only and name not in only: continue
            x = render(spec, srcroot); write(os.path.join(outdir, name + '.wav'), x)
            print(f'{name:24s} {len(x)/SR:6.3f}s')
