#!/usr/bin/env python3
"""T000R!'s 30-second demo, cut from what tools/film.cpp filmed (the editor at 2.4x, every frame, and its sound).

  edit_demo.py FILMDIR OUT.mp4 [--stills FRAME ...]

16 bars at 128 BPM, 1920x1080 at 30 fps. Clean hard cuts on the bar, framings of the real panel with a slow drift,
a soft spotlight on what moves, numbered captions for ten functions, a tag for each of the seven grooves, the goal
on the scoreboard, an end card. Rendered in sections of two bars (one MP4 each, joined without encoding again,
then the sound, untouched apart from a peak trim and the fade at the end).
"""
import csv, os, subprocess, sys, wave
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter

W, H, FPS, BPM = 1920, 1080, 30, 128.0
FPB = FPS * 60.0 / BPM            # frames a beat
SRC = 2.4                         # the filmed frames' pixels a unit
FW, FH = 1600, 1034               # the film in units (the preset bar on top, 46)
RED = (214, 34, 40)
GREEN = (120, 230, 60)
ICE = (205, 228, 245)
BIG = "/usr/share/fonts/opentype/inter/Inter-Black.otf"
SUB = "/usr/share/fonts/opentype/inter/InterDisplay-Bold.otf"

FILM = sys.argv[1]
OUT = sys.argv[2]
STILLS = [int(s) for s in sys.argv[4:]] if len(sys.argv) > 3 and sys.argv[3] == "--stills" else []

def r16(x, y, w):
    h = w * 9.0 / 16.0
    y = min(y, FH - h)
    return (x, y, w, h)

# the shots, by the beat: (from, to, framing, drift (end framing, or None: a slow push in), spotlight rect or None)
SHOTS = [
    (0, 8, r16(0, 0, 1600), r16(60, 40, 1480), None),                                          # 909 techno, the panel
    (8, 16, r16(150, 300, 760), None, (269, 312, 143, 546)),                                    # 01 MIX on the kick layer
    (16, 20, r16(250, 290, 1080), None, (417, 312, 886, 546)),                                  # 02 tune / decay
    (20, 24, r16(760, 120, 840), None, (1320, 130, 240, 550)),                                  # 03 the selected channel
    (24, 28, r16(0, 560, 840), None, (40, 890, 1330, 150)),                                     # 04 TR-REC
    (28, 32, r16(330, 600, 780), None, (560, 890, 700, 150)),                                   # 05 HAT TRICK
    (32, 36, r16(0, 60, 900), None, (20, 110, 250, 760)),                                       # 06 swing / OFFSIDE
    (36, 40, r16(0, 520, 900), None, None),                                                     # 07 probability
    (40, 44, r16(880, 110, 720), None, (1080, 200, 225, 110)),                                  # 08 analog FX
    (44, 48, r16(560, 110, 800), None, (785, 200, 300, 110)),                                   # 09 master FX
    (48, 52, r16(0, 0, 1600), r16(40, 30, 1520), None),                                         # 10 MORPH: all the knobs
    (52, 56, r16(820, 560, 780), None, (1380, 870, 200, 80)),                                   # 10 MORPH: the fader
    (56, 60, r16(60, 40, 1480), r16(0, 0, 1600), None),                                         # the fill
    (60, 61.6, r16(1060, 70, 540), None, None),                                                 # GOAL
    (61.6, 64, r16(0, 0, 1600), None, None),                                                    # the end card
]
# the ten functions: (beat from, to, number, big, small)
WORDS = [
    (8.25, 15.8, "01", "808 + 909 IN ONE LAYER", "MIX blends both circuits on kick, snare and toms"),
    (16.2, 19.8, "02", "TUNE  ·  DECAY  ·  TONE", "every voice shaped live"),
    (20.2, 23.8, "03", "SELECTED CHANNEL", "filter, resonance, comp, pan, reverb and delay sends"),
    (24.2, 27.8, "04", "TR-REC STEP SEQUENCER", "16 steps, 8 variations, chains, accents"),
    (28.2, 31.8, "05", "SUB STEPS", "HAT TRICK: 2, 3 or 4 hits inside one step"),
    (32.2, 35.8, "06", "SWING + NUDGE", "OFFSIDE pushes single hits early or late"),
    (36.2, 39.8, "07", "STEP PROBABILITY", "25 / 50 / 75 / 100 % for every step"),
    (40.2, 43.8, "08", "ANALOG FX", "a resonant filter and drive over the whole kit"),
    (44.2, 47.8, "09", "MASTER FX", "isolator, crusher, saturator, flanger, phaser, vinyl"),
    (48.2, 55.8, "10", "MORPH", "glide the whole kit into a second sound"),
    (56.2, 59.8, "+", "STOPPAGE TIME", "a fill on demand - and the goal after it"),
]
GROOVES = [(0, 8, "909 TECHNO"), (8, 16, "808 ELECTRO"), (16, 24, "909 HOUSE"), (24, 32, "808 TRAP HATS"),
           (32, 40, "2-STEP GARAGE"), (40, 48, "ITALO DISCO"), (48, 56, "808 BREAKBEAT"), (56, 60, "909 TECHNO")]

def ease(t):
    t = max(0.0, min(1.0, t))
    return t * t * (3 - 2 * t)

# ------------------------------------------------------------------------------------------------ the meters
bd = []
with open(os.path.join(FILM, "meters.csv")) as f:
    for row in csv.DictReader(f):
        bd.append(float(row["bd"]))
N = len(bd)
kick = np.zeros(N)
for i in range(1, N):
    rise = bd[i] - bd[i - 1]
    kick[i] = max(kick[i - 1] * 0.6, min(1.0, rise * 2.5) if rise > 0.04 else 0.0)

fbig = {s: ImageFont.truetype(BIG, s) for s in (56, 84, 104, 210)}
fsub = {s: ImageFont.truetype(SUB, s) for s in (26, 32, 36, 40, 44)}

yy, xx = np.ogrid[:H, :W]
VIG = (1.0 - 0.22 * (((xx - W / 2) / (W / 2)) ** 2 + ((yy - H / 2) / (H / 2)) ** 2) ** 1.5).astype(np.float32)[..., None]

cache = {}
def src(i):
    i = max(0, min(N - 1, i))
    if i not in cache:
        if len(cache) > 4:
            cache.pop(next(iter(cache)))
        cache[i] = Image.open(os.path.join(FILM, "f%05d.jpg" % i)).convert("RGB")
    return cache[i]

def shot_at(beat):
    for s in SHOTS:
        if s[0] <= beat < s[1]:
            return s
    return SHOTS[-1]

spot_cache = {}
def spotlight(rect, view):
    """a soft mask: 1 inside rect (film units), 0.55 outside, in screen pixels of this view"""
    key = (rect, tuple(round(v, 1) for v in view))
    if key in spot_cache:
        return spot_cache[key]
    x, y, w, h = view
    sx, sy = W / w, H / h
    m = Image.new("L", (W // 4, H // 4), 0)
    d = ImageDraw.Draw(m)
    rx, ry, rw, rh = rect
    pad = 14
    d.rounded_rectangle((((rx - pad) - x) * sx / 4, ((ry - pad) - y) * sy / 4, ((rx + rw + pad) - x) * sx / 4,
                         ((ry + rh + pad) - y) * sy / 4), radius=10, fill=255)
    m = m.filter(ImageFilter.GaussianBlur(9)).resize((W, H), Image.BILINEAR)
    a = np.asarray(m).astype(np.float32)[..., None] / 255.0
    out = 0.55 + 0.45 * a
    if len(spot_cache) > 40:
        spot_cache.clear()
    spot_cache[key] = out
    return out

def caption(d, beat):
    for (b0, b1, num, big, small) in WORDS:
        if not (b0 <= beat < b1):
            continue
        a = ease(min((beat - b0) / 0.3, (b1 - beat) / 0.25))
        x = 88 - 36 * (1 - ease((beat - b0) / 0.3))
        y = 120 if num in ("04", "05", "07") else H - 250
        f = fbig[84] if len(big) > 16 else fbig[104]
        tw = d.textlength(big, font=f)
        sw = d.textlength(small, font=fsub[36])
        nw = d.textlength(num, font=fbig[56])
        right = x + nw + 28 + max(tw, sw) + 56
        d.rectangle((0, y - 34, right, y + f.size + 70), fill=(8, 9, 16, int(190 * a)))
        d.rectangle((0, y - 34, right * ease((beat - b0) / 0.45), y - 28), fill=RED + (int(255 * a),))
        d.text((x, y + 2), num, font=fbig[56], fill=RED + (int(255 * a),))
        d.text((x + nw + 28, y - f.size * 0.12), big, font=f, fill=(255, 255, 255, int(255 * a)))
        d.text((x + nw + 30, y + f.size + 10), small, font=fsub[36], fill=ICE + (int(235 * a),))

def groove_tag(d, beat):
    for k, (b0, b1, name) in enumerate(GROOVES):
        if not (b0 <= beat < b1):
            continue
        a = ease(min((beat - b0) / 0.25, (b1 - beat) / 0.2)) if b0 > 0 else ease((beat - 2.0) / 0.3) * ease((b1 - beat) / 0.2)
        n = "GROOVE %d / 7" % (min(k, 6) + 1) if k < 7 else "BACK TO"
        f1, f2 = fsub[26], fsub[40]
        w = max(d.textlength(n, font=f1), d.textlength(name, font=f2)) + 56
        x, y = W - w - 56, 56
        d.rectangle((x, y, x + w, y + 104), fill=(8, 9, 16, int(185 * a)))
        d.rectangle((x, y, x + 7, y + 104), fill=GREEN + (int(255 * a),))
        d.text((x + 28, y + 14), n, font=f1, fill=GREEN + (int(255 * a),))
        d.text((x + 28, y + 46), name, font=f2, fill=(255, 255, 255, int(255 * a)))

def title(img, d, beat):
    """the opening: the name over the panel"""
    if not (0.4 <= beat < 6.6):
        return
    a = ease(min((beat - 0.4) / 0.4, (6.6 - beat) / 0.35))
    img.alpha_composite(Image.new("RGBA", (W, H), (6, 6, 12, int(120 * a))))
    s = "T000R!"
    f = fbig[210]
    tw = d.textlength(s, font=f, features=["zero"])
    x, y = (W - tw) / 2, H / 2 - 190
    d.text((x + 8, y + 10), s, font=f, fill=(0, 0, 0, int(170 * a)), features=["zero"])
    d.text((x, y), s, font=f, fill=(255, 255, 255, int(255 * a)), features=["zero"])
    d.rectangle((x, y + 250, x + tw * ease((beat - 0.4) / 1.2), y + 262), fill=RED + (int(255 * a),))
    for k, (line, fs, col) in enumerate([("FREE TEN-CHANNEL DRUM MACHINE PLUGIN", fsub[44], (255, 255, 255)),
                                         ("808 + 909 IN EVERY LAYER  ·  VST3  ·  AU  ·  LV2", fsub[32], ICE)]):
        aa = a * ease((beat - 1.0 - 0.3 * k) / 0.4)
        lw = d.textlength(line, font=fs)
        d.text(((W - lw) / 2, y + 296 + 64 * k), line, font=fs, fill=col + (int(255 * aa),))

def end_card(img, beat):
    t = beat - 61.6
    a = ease(t / 0.4)
    img.alpha_composite(Image.new("RGBA", (W, H), (6, 6, 12, int(200 * a))))
    d = ImageDraw.Draw(img)
    s = "T000R!"
    f = fbig[210]
    tw = d.textlength(s, font=f, features=["zero"])
    x = (W - tw) / 2
    d.text((x, 250), s, font=f, fill=(255, 255, 255, int(255 * a)), features=["zero"])
    d.rectangle((x, 500, x + tw * ease(t / 0.8), 512), fill=RED + (int(255 * a),))
    for k, (line, fs, col) in enumerate([("FREE  ·  VST3  ·  AU  ·  LV2  ·  STANDALONE", fsub[44], (255, 255, 255)),
                                         ("WINDOWS  ·  MAC  ·  LINUX", fsub[36], ICE),
                                         ("swtdr34mz-afk.github.io", fsub[40], GREEN)]):
        aa = ease((t - 0.2 - 0.12 * k) / 0.3)
        lw = d.textlength(line, font=fs)
        d.text(((W - lw) / 2, 560 + 66 * k), line, font=fs, fill=col + (int(255 * aa),))

def frame(i):
    beat = i / FPB
    b0, b1, fa, fb, spot = shot_at(beat)
    t = (beat - b0) / max(1e-6, b1 - b0)
    if fb is None:                                   # a slow push in, 5 %
        x, y, w, h = fa
        k = 0.05 * t
        view = (x + w * k / 2, y + h * k / 2, w * (1 - k), h * (1 - k))
    else:
        e = ease(t) if beat >= 4 or b0 > 0 else t
        view = tuple(fa[j] + (fb[j] - fa[j]) * e for j in range(4))
    # the kick: the picture breathes a little (never more than 0.6 %)
    x, y, w, h = view
    k = kick[min(i, N - 1)] * 0.006
    cx, cy = x + w / 2, y + h / 2
    w, h = w * (1 - k), h * (1 - k)
    x, y = max(0.0, cx - w / 2), max(0.0, cy - h / 2)
    x, y = min(x, FW - w), min(y, FH - h)
    im = src(i).crop((round(x * SRC), round(y * SRC), round((x + w) * SRC), round((y + h) * SRC))).resize((W, H), Image.LANCZOS)
    a = np.asarray(im).astype(np.float32)
    a = (a - 128.0) * 1.05 + 127.0
    a *= VIG
    if spot is not None:
        a *= spotlight(spot, (x, y, w, h)) * min(1.0, 0.0 + ease((beat - b0) / 0.5)) + (1.0 - ease((beat - b0) / 0.5))
    if beat < 0.6:
        a *= ease(beat / 0.6)
    im = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).convert("RGBA")
    layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    if beat < 8:
        title(im, d, beat)
    if beat < 61.6:
        caption(d, beat)
        groove_tag(d, beat)
    im.alpha_composite(layer)
    if beat >= 61.6:
        end_card(im, beat)
    if beat > 63.0:
        im = Image.blend(Image.new("RGBA", (W, H), (0, 0, 0, 255)), im, max(0.0, 1.0 - (beat - 63.0)))
    return im.convert("RGB")

if STILLS:
    for i in STILLS:
        frame(i).save("still_%05d.jpg" % i, quality=90)
    sys.exit(0)

# ------------------------------------------------------------------------------------------------ render
sec = int(round(FPB * 8))
parts = []
for p, s0 in enumerate(range(0, N, sec)):
    s1 = min(N, s0 + sec)
    name = "part%02d.mp4" % p
    tmp = "part%02d.tmp.mp4" % p
    if not os.path.exists(name):
        cmd = ["ffmpeg", "-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", "%dx%d" % (W, H), "-r", str(FPS),
               "-i", "-", "-c:v", "libx264", "-preset", "veryfast", "-crf", "16", "-pix_fmt", "yuv420p", "-g", "30", tmp]
        pr = subprocess.Popen(cmd, stdin=subprocess.PIPE)
        for i in range(s0, s1):
            pr.stdin.write(frame(i).tobytes())
        pr.stdin.close()
        if pr.wait() != 0:
            sys.exit("encode failed")
        os.replace(tmp, name)
    parts.append(name)
    print("section", p, s0, s1, flush=True)
with open("parts.txt", "w") as f:
    for n in parts:
        f.write("file '%s'\n" % n)
subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "concat", "-safe", "0", "-i", "parts.txt", "-c", "copy", "video.mp4"], check=True)
# the sound: as the plugin made it, trimmed to -3 dBFS peak (under -1 dBTP after AAC), faded over the last second
wf = wave.open(os.path.join(FILM, "audio.wav"))
sr, n = wf.getframerate(), wf.getnframes()
raw = np.frombuffer(wf.readframes(n), dtype=np.uint8).reshape(-1, 3)
x = (raw[:, 0].astype(np.int32) | (raw[:, 1].astype(np.int32) << 8) | (raw[:, 2].astype(np.int32) << 16))
x = np.where(x >= 2 ** 23, x - 2 ** 24, x).astype(np.float64) / 2 ** 23
x = x.reshape(-1, 2)
x *= 0.70 / max(1e-9, np.abs(x).max())
tt = np.arange(len(x)) / sr
x *= np.clip((30.0 - tt) / 1.0, 0.0, 1.0)[:, None] ** 1.5
pcm = (x * 8388607).astype(np.int32)
b = np.zeros((pcm.size, 3), dtype=np.uint8)
flat = pcm.reshape(-1)
b[:, 0], b[:, 1], b[:, 2] = flat & 255, (flat >> 8) & 255, (flat >> 16) & 255
with wave.open("mix.wav", "wb") as o:
    o.setnchannels(2); o.setsampwidth(3); o.setframerate(sr); o.writeframes(b.tobytes())
subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-i", "video.mp4", "-i", "mix.wav", "-map", "0:v", "-map", "1:a",
                "-c:v", "copy", "-c:a", "aac", "-b:a", "320k", "-ar", "48000", "-movflags", "+faststart", "-shortest", OUT], check=True)
print("done", OUT)
