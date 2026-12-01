#!/usr/bin/env python3
"""Render T000R!'s circuits (tools/hits.cpp, ToorHits) and set them beside the reference recordings:
  voicecal.py HITS_BIN REFDIR [name ...]
REFDIR: Dirt-Samples (808, Michael Fischer's set) and TR-909 (Rob Roy's set) side by side. Only measurements leave
this: the recordings are not part of T000R!."""
import os, subprocess, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from voicecheck import measure, BANDS

HITS, REF = sys.argv[1], sys.argv[2]
D, N = REF + "/Dirt-Samples/", REF + "/TR-909/"
# name: reference, track, mix/model, tune, decay, c1, c2, c3
CASES = [
    ("bd808",  D + "808bd/BD5050.WAV", "bd", 0, .5, .5, .45, .5, 0),
    ("bd808s", D + "808bd/BD5025.WAV", "bd", 0, .5, .2, .45, .5, 0),
    ("bd808t", D + "808bd/BD1050.WAV", "bd", 0, .5, .5, .45, 1., 0),
    ("bd909",  N + "BT3A0D7.WAV", "bd", 1, .5, .5, 0, .3, 0),
    ("bd909b", N + "BT7A0DA.WAV", "bd", 1, .5, .7, 0, .7, 0),
    ("bd909a", N + "BT3AADA.WAV", "bd", 1, .5, .7, 1, .3, 0),
    ("sd808",  D + "808sd/SD5050.WAV", "sd", 0, .5, .45, .5, .5, .45),
    ("sd808t", D + "808sd/SD1000.WAV", "sd", 0, .5, .45, 0, 1, .45),
    ("sd909",  N + "ST3T3S7.WAV", "sd", 1, .367, .45, .7, .3, .45),
    ("sd909b", N + "ST3T0S0.WAV", "sd", 1, .367, .45, 0, .0, .1),
    ("lt808",  D + "808lt/LT50.WAV", "lt", 0, .5, .5, .4, .5, .15),
    ("lt909",  N + "LT7D7.WAV", "lt", 1, .6, .5, .4, .5, .15),
    ("ht808",  D + "808ht/HT50.WAV", "ht", 0, .5, .5, .4, .5, .15),
    ("ht909",  N + "HT7DA.WAV", "ht", 1, .55, .6, .4, .5, .15),
    ("rs808",  D + "808/RS.WAV", "rs", 0, .5, .5, .5, .5, .5),
    ("rs909",  N + "RIM63.WAV", "rs", 1, .5, .5, .5, .5, .5),
    ("hc808",  D + "808/CP.WAV", "hc", 0, .5, .5, .5, .5, .5),
    ("hc909",  N + "HANDCLP1.WAV", "hc", 1, .5, .5, .5, .5, .5),
    ("ch808",  D + "808/CH.WAV", "ch", 0, .5, .45, .5, .5, .5),
    ("ch909",  N + "HHCD4.WAV", "ch", 1, .5, .45, .5, .5, .5),
    ("oh808",  D + "808oh/OH50.WAV", "oh", 0, .5, .5, .5, .5, .5),
    ("oh909",  N + "HHOD4.WAV", "oh", 1, .5, .5, .5, .5, .5),
    ("cc808",  D + "808cy/CY5050.WAV", "cc", 0, .5, .55, .5, .5, .5),
    ("cc909",  N + "CSHD4.WAV", "cc", 1, .5, .55, .5, .5, .5),
    ("rc909",  N + "RIDED4.WAV", "rc", 1, .5, .55, .5, .5, .5),
]
want = sys.argv[3:]
os.makedirs("/tmp/cal", exist_ok=True)
tot = []
for c in CASES:
    name = c[0]
    if want and not any(name.startswith(w) for w in want):
        continue
    out = "/tmp/cal/%s.wav" % name
    subprocess.run([HITS, out, c[2]] + ["%g" % v for v in c[3:9]] + ["1", "2.5", "1"], check=True)
    r, o = measure(c[1]), measure(out)
    bd = o["bands"] - r["bands"]
    # (bands more than 45 dB down in both are noise floor: not counted)
    m = (r["bands"] > -45) | (o["bands"] > -45)
    err = float(np.mean(np.abs(bd[m])))
    tot.append(err)
    print("%-7s ref  -10:%4d -20:%4d -40:%4d  f0 %s  c %5.0f %5.0f  | %s" % (name, r["d10"], r["d20"], r["d40"],
          " ".join("%4.0f" % v for v in r["f0"]), r["c_early"], r["c_late"], " ".join("%4.0f" % v for v in r["bands"])))
    print("%-7s ours -10:%4d -20:%4d -40:%4d  f0 %s  c %5.0f %5.0f  | %s   err %.1f dB" % ("", o["d10"], o["d20"], o["d40"],
          " ".join("%4.0f" % v for v in o["f0"]), o["c_early"], o["c_late"], " ".join("%4.0f" % v for v in o["bands"]), err))
print("bands: " + " ".join("%4s" % (str(b) if b < 1000 else "%dk" % (b // 1000)) for b in BANDS), "  mean err %.2f dB" % np.mean(tot))
