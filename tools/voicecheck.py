#!/usr/bin/env python3
"""Measure drum hits (the reference recordings of the real machines, or tools/hits.cpp's renders) the same way:

  voicecheck.py FILE.wav [FILE2.wav ...]

per file: the peak's time, how long until the level falls 10 / 20 / 40 dB under the peak, the pitch at 5, 20, 50,
100, 200 ms (autocorrelation, tonal sounds), the brightness (spectral centroid) early and late, and the energy in
octave bands over the first 300 ms (dB, relative to the loudest band).
"""
import sys, wave
import numpy as np

BANDS = [31, 63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000]

def load(path):
    w = wave.open(path)
    sr, ch, sw, n = w.getframerate(), w.getnchannels(), w.getsampwidth(), w.getnframes()
    raw = w.readframes(n)
    if sw == 2:
        x = np.frombuffer(raw, dtype="<i2").astype(np.float64) / 32768.0
    elif sw == 3:
        b = np.frombuffer(raw, dtype=np.uint8).reshape(-1, 3)
        v = b[:, 0].astype(np.int32) | (b[:, 1].astype(np.int32) << 8) | (b[:, 2].astype(np.int32) << 16)
        x = np.where(v >= 1 << 23, v - (1 << 24), v) / float(1 << 23)
    elif sw == 1:
        x = (np.frombuffer(raw, dtype=np.uint8).astype(np.float64) - 128.0) / 128.0
    else:
        x = np.frombuffer(raw, dtype="<i4").astype(np.float64) / 2147483648.0
    x = x.reshape(-1, ch).mean(axis=1)
    # start at the hit: the first sample over 2 % of the peak
    pk = np.abs(x).max() + 1e-12
    i0 = int(np.argmax(np.abs(x) > 0.02 * pk))
    x = x[max(0, i0 - 8):]
    return x / pk, sr

def envelope(x, sr, win=0.004):
    """the level a millisecond, in dB: the analytic signal's magnitude (no ripple at low pitches), smoothed"""
    n = len(x)
    X = np.fft.fft(x)
    h = np.zeros(n)
    h[0] = 1
    h[1:(n + 1) // 2] = 2
    if n % 2 == 0:
        h[n // 2] = 1
    a = np.abs(np.fft.ifft(X * h))
    k = max(1, int(sr * win))
    a = np.convolve(a, np.ones(k) / k, "same")
    a = a[::max(1, int(sr * 0.001))]
    return 20 * np.log10(a + 1e-12)

def fall(env, db):
    p = int(np.argmax(env))
    after = np.where(env[p:] < env[p] - db)[0]
    return (p + after[0]) if len(after) else len(env)

def pitch(x, sr, t, lo=30.0, hi=2000.0):
    i = int(t * sr)
    w = int(0.05 * sr)
    seg = x[i:i + w]
    if len(seg) < w or np.sqrt(np.mean(seg ** 2)) < 1e-3:
        return 0.0
    seg = seg - seg.mean()
    n = 1 << int(np.ceil(np.log2(len(seg) * 2)))
    sp = np.fft.rfft(seg, n)
    ac = np.fft.irfft(np.abs(sp) ** 2)[:len(seg)]
    a, b = int(sr / hi), min(len(seg) - 2, int(sr / lo))
    if b <= a:
        return 0.0
    neg = np.where(ac[a:b] < 0)[0]          # past the first dip below zero: the lag-0 lobe is behind us
    if not len(neg):
        return 0.0
    a2 = a + int(neg[0])
    if a2 >= b - 1:
        return 0.0
    k = a2 + int(np.argmax(ac[a2:b]))
    if ac[k] < 0.12 * ac[0]:
        return 0.0
    # parabolic refinement
    y0, y1, y2 = ac[k - 1], ac[k], ac[k + 1]
    den = y0 - 2 * y1 + y2
    d = 0.5 * (y0 - y2) / den if abs(den) > 1e-12 else 0.0
    d = max(-1.0, min(1.0, d))
    return sr / (k + d)

def centroid(x, sr, a, b):
    seg = x[int(a * sr):int(b * sr)]
    if len(seg) < 64:
        return 0.0
    sp = np.abs(np.fft.rfft(seg * np.hanning(len(seg))))
    f = np.fft.rfftfreq(len(seg), 1 / sr)
    return float((sp * f).sum() / (sp.sum() + 1e-20))

def bands(x, sr, dur=0.3):
    seg = x[:int(dur * sr)].copy()
    k = len(seg) // 3                         # (a soft end: no leakage from cutting a ringing tone off)
    seg[-k:] *= 0.5 + 0.5 * np.cos(np.linspace(0, np.pi, k))
    sp = np.abs(np.fft.rfft(seg, 1 << 16)) ** 2
    f = np.fft.rfftfreq(1 << 16, 1 / sr)
    e = []
    for c in BANDS:
        m = (f >= c / 1.414) & (f < c * 1.414)
        e.append(sp[m].sum() + 1e-20)
    e = 10 * np.log10(np.array(e))
    return e - e.max()

def measure(path):
    x, sr = load(path)
    env = envelope(x, sr)
    r = {
        "pk": int(np.argmax(env)), "d10": fall(env, 10), "d20": fall(env, 20), "d40": fall(env, 40),
        "f0": [pitch(x, sr, t) for t in (0.005, 0.02, 0.05, 0.1, 0.2)],
        "c_early": centroid(x, sr, 0.0, 0.03), "c_late": centroid(x, sr, 0.03, 0.2),
        "bands": bands(x, sr),
    }
    return r

def line(path, r):
    f0 = " ".join("%5.0f" % v for v in r["f0"])
    b = " ".join("%4.0f" % v for v in r["bands"])
    return "%-28s pk%3d  -10:%4d -20:%4d -40:%4d ms | f0 %s | c %5.0f %5.0f | %s" % (
        path.split("/")[-1][:28], r["pk"], r["d10"], r["d20"], r["d40"], f0, r["c_early"], r["c_late"], b)

if __name__ == "__main__":
    print("%-28s %s" % ("", "                                    f0 @ 5/20/50/100/200 ms       centroid    bands " + " ".join("%4s" % (str(c) if c < 1000 else "%dk" % (c // 1000)) for c in BANDS)))
    for p in sys.argv[1:]:
        print(line(p, measure(p)))
