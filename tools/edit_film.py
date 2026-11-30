#!/usr/bin/env python3
"""The YouTube demo, cut from what tools/film.cpp filmed (the panel at 3x, every frame, and its sound).

  edit_film.py FILMDIR OUT.mp4 [section ...]

One minute, 32 bars at 128 BPM, 1920x1080 at 30 fps. No zooming: fixed framings of the real panel, hard cuts on
the beat with a short RGB/slice glitch, split screens, the frame kicked by every kick drum, white flashes on the
drops, big kinetic type wiped in and glitched out, a thin HUD. Rendered in sections of two bars (one MP4 each,
joined without encoding again) so one section can be redone alone.
"""
import csv, math, os, subprocess, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

W, H, FPS, BPM = 1920, 1080, 30, 128.0
FPB = FPS * 60.0 / BPM            # frames a beat (14.0625)
SRC = 3.0                         # the panel's pixels a unit in the filmed frames
PW, PH = 1280, 940                # the panel, in units
CYAN = (0, 229, 255)
ORANGE = (255, 122, 40)
FONT_BIG = "/usr/share/fonts/truetype/google-fonts/ofl/anton/Anton-Regular.ttf"
FONT_SUB = "/usr/share/fonts/opentype/inter/InterDisplay-SemiBold.otf"
FONT_MONO = "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf"

FILM = sys.argv[1]
OUT = sys.argv[2]
STILLS = OUT == "--stills"
ONLY = set(int(s) for s in sys.argv[3:]) if not STILLS else set()
STILL_FRAMES = [int(s) for s in sys.argv[3:]] if STILLS else []

# ------------------------------------------------------------------------------------------------ framings
def col(cx, y=398):
    return (min(max(cx - 360, 0), PW - 720), y, 720, 405)
def close(cx, y=402, w=540):      # one instrument: its head, its knobs (540 x 304 units)
    return (cx - w / 2, y, w, w * 9 / 16)
T = {   # tight: 720 x 405 units (1.33x up from the 2x frames)
    "kick": close(282), "sn1": close(401), "sn2": close(521), "tom": close(641), "cym": close(761),
    "hats": close(942), "fm": close(1002), "fm_top": (640, 398, 640, 360),
    "kick_w": col(282), "fm_w": col(1002),
    "output": (548, 0, 720, 405), "display": (40, 0, 720, 405), "strip": (560, 150, 720, 405),
    "swing": (470, 128, 720, 405), "color": (60, 520, 720, 405), "vibe": (90, 535, 720, 405),
    "sends": (520, 535, 720, 405), "steps": (212, 196, 720, 405), "steps_r": (548, 196, 720, 405),
    "pads": (210, 560, 720, 405), "pads_r": (560, 560, 720, 405),
}
M = {   # medium: 960 x 540 units
    "top_l": (40, 0, 960, 540), "top_r": (320, 0, 960, 540), "steps": (230, 200, 960, 540),
    "mid_l": (100, 400, 960, 540), "mid_r": (320, 400, 960, 540),
}
def pane(cx, w=240, y=398):       # a column for a split screen (portrait)
    return (min(max(cx - w / 2, 0), PW - w), y, w, 405)

# ------------------------------------------------------------------------------------------------ the edit
# (start beat, end beat, shot); a shot: dict(kind=crop|split|full|black|title|end, ...)
def C(r, **k): return dict(kind="crop", rect=r, **k)
def S(*rs, **k): return dict(kind="split", rects=rs, **k)
def F(**k): return dict(kind="full", **k)

SHOTS = []
def add(b0, b1, shot): SHOTS.append((b0, b1, shot))

# bars 0-1: the cold open - a strobe of close framings on the kicks, then the title slammed in
intro = ["kick", "output", "display", "pads", "fm_top", "steps", "color", "kick"]
for i, name in enumerate(intro[:6]):
    add(i, i + 1, dict(kind="strobe", rect=T[name]))
add(6, 8, dict(kind="title"))
# bars 2-3: the whole panel, then running
add(8, 11, F(text="10 ANALOG VOICES", sub="after the Arturia DrumBrute Impact", tag="DRUMFRUIT INSECT"))
add(11, 12, C(M["top_l"]))
add(12, 14, C(T["steps"]))
add(14, 16, S(pane(282), pane(521), pane(882), tag="64-STEP SEQUENCER"))
# bars 4-11: the instruments, a bar each
inst = [("kick", "KICK", "PITCH · DECAY · DRIVE", 282), ("sn1", "SNARE 1", "TONE / SNAP · DECAY", 401),
        ("sn2", "SNARE 2", "TONE · DECAY · CLAP", 521), ("tom", "TOMS", "HI / LOW · PITCH", 641),
        ("cym", "CYMBAL · COWBELL", "CYM DECAY · TYPE", 761), ("hats", "HI-HATS", "TONE · OPEN DECAY · CHOKE", 942),
        ("fm", "FM DRUM", "MOD PITCH · FM AMT · CARRIER", 1002)]
for i, (key, name, sub, cx) in enumerate(inst):
    b = 16 + 4 * i
    add(b, b + 2, C(T[key], text=name, sub=sub, tag="%02d / 10" % (i + 1), spot=cx, spotw=(110 if key == "hats" else 62)))
    if i % 2 == 0:
        add(b + 2, b + 3, C(T["steps"] if i % 4 == 0 else T["steps_r"]))
        add(b + 3, b + 4, S(pane(cx), pane(cx, 240, 560)))
    else:
        add(b + 2, b + 3, C(T["pads"] if cx < 700 else T["pads_r"]))
        add(b + 3, b + 4, C(T[key], spot=cx, spotw=(110 if key == "hats" else 62)))
# bar 11: the fill, a cut on every beat
for j, r in enumerate([T["tom"], T["pads"], T["kick"], T["sn1"]]):
    add(44 + j, 45 + j, C(r, glitch=3))
# bars 12-13: COLOR
add(48, 50, C(T["color"], text="COLOR", sub="every drum has a second voice", accent=ORANGE, tag="HOLD COLOR"))
add(50, 51, C(T["steps"], accent=ORANGE))
add(51, 52, S(pane(282), pane(521), pane(1002), accent=ORANGE))
add(52, 54, C(M["steps"], accent=ORANGE))
add(54, 56, C(T["color"], accent=ORANGE))
# bars 14-15: the roller
add(56, 58, C(T["strip"], text="ROLLER", sub="1/4 · 1/8 · 1/16 · 1/32", tag="TOUCH STRIP"))
add(58, 59, C(T["sn2"]))
add(59, 60, C(T["strip"]))
add(60, 62, C(T["hats"]))
add(62, 64, C(T["strip"], glitch=4))
# bars 16-17: swing and random
add(64, 66, C(T["swing"], text="SWING", sub="up to 75 % · per track", tag="GROOVE"))
add(66, 68, C(M["steps"]))
add(68, 70, C(T["swing"], text="RANDOM", sub="steps, accents, velocity"))
add(70, 72, S(pane(282), pane(882), pane(1002)))
# bars 18-19: polyrhythm
add(72, 74, C(M["steps"], text="POLYRHYTHM", sub="every track its own length", tag="SHIFT + 16"))
add(74, 75, C(T["tom"]))
add(75, 76, C(T["pads"]))
add(76, 78, S(pane(641), pane(761), pane(1002)))
add(78, 80, C(T["steps_r"]))
# bars 20-21: the distortion
add(80, 82, C(T["output"], text="OUTPUT DISTORTION", sub="from a little dirty to oblivion", accent=ORANGE, tag="OUTPUT CIRCUIT"))
add(82, 83, F(shake=2.0))
add(83, 84, C(T["kick"]))
add(84, 86, C(T["output"], accent=ORANGE))
add(86, 88, S((548, 0, 360, 405), (100, 560, 360, 405), accent=ORANGE))
# bars 22-23: VIBE - the breakdown
add(88, 92, C(T["vibe"], text="VIBE MODE", sub="reverb sends · master filter", tag="ORIGINAL | VIBE", top=True))
add(92, 94, C(T["sends"]))
add(94, 95, C(T["vibe"]))
add(95, 96, C(T["sn1"], glitch=4))
# bars 24-27: the drop
drop = [F(flash=1.0, shake=2.5), C(T["kick"]), S(pane(282), pane(521), pane(882)), C(M["top_r"]),
        C(T["pads"]), C(T["output"]), S(pane(401), pane(641), pane(1002)), C(T["fm"]),
        C(T["steps"]), C(T["vibe"]), C(T["hats"]), F()]
for j, sh in enumerate(drop):
    sh.setdefault("glitch", 2)
    if j == 0:
        sh["tag"] = "DROP"
    add(96 + j * (8 / len(drop)), 96 + (j + 1) * (8 / len(drop)), sh)
# bar 26: the looper - stutter cuts
add(104, 106, C(T["strip"], text="LOOPER", sub="loop the bar on the fly", tag="SHIFT + 9"))
for j in range(4):
    add(106 + j * 0.5, 106.5 + j * 0.5, C([T["kick"], T["strip"], T["pads"], T["strip"]][j], glitch=2))
# bar 27: the roll into the last part
for j in range(8):
    add(108 + j * 0.5, 108.5 + j * 0.5, C([T["sn1"], T["strip"]][j % 2], glitch=2, flash=0.25 * (j / 7)))
# bars 28-29: the last run
fin = [F(flash=1.0, shake=2.5), S(pane(282), pane(521), pane(1002)), C(T["output"]), C(M["mid_l"]),
       C(T["display"]), S(pane(401), pane(882)), C(T["sends"]), C(M["top_l"])]
for j, sh in enumerate(fin):
    sh.setdefault("glitch", 2)
    add(112 + j, 113 + j, sh)
# bars 30-31: the end card
add(120, 128, dict(kind="end"))
SHOTS.sort(key=lambda s: s[0])

# ------------------------------------------------------------------------------------------------ helpers
def font(path, size):
    return ImageFont.truetype(path, size)

meters = []
with open(os.path.join(FILM, "meters.csv")) as f:
    for row in csv.DictReader(f):
        if all(v not in (None, "") for v in row.values()):
            meters.append(row)
NF = len(meters)
kick = np.array([float(r["KICK"]) for r in meters])
onset = np.zeros(NF)
for i in range(1, NF):
    if kick[i] > 0.05 and kick[i] > kick[i - 1] * 1.25 + 0.01:
        onset[i] = min(1.0, kick[i] * 2.0)
# the kick's push, decaying over a few frames
push = np.zeros(NF)
for i in range(NF):
    for k in range(5):
        if i - k >= 0 and onset[i - k] > 0:
            push[i] = max(push[i], onset[i - k] * (1 - k / 5) ** 1.6)

_src_cache = {}
def source(f):
    f = min(max(f, 0), NF - 1)
    if f not in _src_cache:
        if len(_src_cache) > 4:
            _src_cache.clear()
        _src_cache[f] = Image.open(os.path.join(FILM, "f%05d.jpg" % f)).convert("RGB")
    return _src_cache[f]

def crop(src, rect, size):
    x, y, w, h = rect
    x = min(max(x, 0), PW - w)
    y = min(max(y, 0), PH - h)
    im = src.resize(size, Image.LANCZOS, box=(x * SRC, y * SRC, (x + w) * SRC, (y + h) * SRC))
    if size[0] / (w * SRC) > 1.05:
        im = im.filter(ImageFilter.UnsharpMask(radius=1.6, percent=70, threshold=2))
    return im

def full(src):
    """the whole panel, its height filling the frame, on a dark, blurred copy of itself"""
    small = src.resize((240, 176), Image.BILINEAR).filter(ImageFilter.GaussianBlur(6))
    bg = small.resize((W, int(W * 176 / 240)), Image.BILINEAR).crop((0, 0, W, H))
    bg = Image.fromarray((np.asarray(bg).astype(np.float32) * 0.22).astype(np.uint8))
    ph = H - 40
    pw = int(ph * PW / PH)
    pan = src.resize((pw, ph), Image.LANCZOS)
    bg.paste(pan, ((W - pw) // 2, 20))
    return bg

def split(src, rects, accent):
    n = len(rects)
    gap = 6
    pw = (W - gap * (n - 1)) // n
    out = Image.new("RGB", (W, H), (0, 0, 0))
    for i, r in enumerate(rects):
        x, y, w, h = r
        # the pane's own shape: keep its framing's height, fit its width
        want_w = h * pw / H
        r2 = (x + (w - want_w) / 2, y, want_w, h)
        out.paste(crop(src, r2, (pw, H)), (i * (pw + gap), 0))
    d = ImageDraw.Draw(out)
    for i in range(1, n):
        x = i * (pw + gap) - gap // 2 - 1
        d.rectangle((x - 1, 0, x + 1, H), fill=accent)
    return out

_vign = None
_grain = None
def finish(a, f):
    """vignette and a little film grain"""
    global _vign, _grain
    if _vign is None:
        yy, xx = np.mgrid[-1:1:H * 1j, -1:1:W * 1j]
        _vign = (1 - 0.30 * np.clip((xx ** 2 * 0.6 + yy ** 2) - 0.3, 0, 1))[..., None].astype(np.float32)
        rng = np.random.default_rng(7)
        _grain = [rng.normal(0, 4.0, (H // 2, W // 2)).astype(np.float32) for _ in range(6)]
    g = np.repeat(np.repeat(_grain[f % 6], 2, 0), 2, 1)[..., None]
    return a * _vign + g

def glitch(a, f, strength):
    """an RGB split and slices of the frame thrown sideways"""
    rng = np.random.default_rng(f * 31 + 5)
    s = int(14 * strength)
    out = a.copy()
    out[..., 0] = np.roll(a[..., 0], s, axis=1)
    out[..., 2] = np.roll(a[..., 2], -s, axis=1)
    for _ in range(int(3 + 5 * strength)):
        y0 = rng.integers(0, H - 20)
        hh = rng.integers(6, 60)
        out[y0:y0 + hh] = np.roll(out[y0:y0 + hh], int(rng.integers(-90, 90) * strength), axis=1)
    return out

def shake(a, amt, f):
    if amt <= 0.05:
        return a
    rng = np.random.default_rng(f)
    dx, dy = int(rng.integers(-1, 2) * amt * 4), int(amt * 5 + rng.integers(-1, 2) * amt * 2)
    return np.roll(np.roll(a, dy, axis=0), dx, axis=1)

_text_cache = {}
def text_layer(text, sub, accent, tag, top=False):
    key = (text, sub, accent, tag, top)
    if key in _text_cache:
        return _text_cache[key]
    lay = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(lay)
    x0, y0 = (110, 130) if top else (110, 700)
    if text:
        size = 170 if len(text) < 12 else 130
        fb = font(FONT_BIG, size)
        tb = d.textbbox((0, 0), text, font=fb)
        # a dark band under it (legible on anything)
        band = Image.new("L", (W, H), 0)
        bd = ImageDraw.Draw(band)
        bd.rectangle((0, 0, W, y0 + 330) if top else (0, y0 - 40, W, H), fill=150)
        band = band.filter(ImageFilter.GaussianBlur(70))
        dark = Image.new("RGBA", (W, H), (0, 0, 0, 255))
        lay = Image.composite(dark, lay, band)
        d = ImageDraw.Draw(lay)
        d.rectangle((x0 - 40, y0 + 18, x0 - 28, y0 + (tb[3] - tb[1]) + 22), fill=accent + (255,))
        d.text((x0, y0 - tb[1] + 10), text, font=fb, fill=(255, 255, 255, 255))
        if sub:
            fs = font(FONT_SUB, 40)
            d.text((x0 + 4, y0 + (tb[3] - tb[1]) + 40), sub.upper(), font=fs, fill=accent + (255,))
    if tag:
        fm = font(FONT_MONO, 26)
        d.rectangle((60, 54, 72, 90), fill=accent + (255,))
        d.text((88, 56), tag, font=fm, fill=(235, 245, 250, 230))
    _text_cache[key] = lay
    return lay

def wipe(layer, t_in, t_out):
    """the text wiped in from the left (6 frames), glitched out (the last 3)"""
    a = np.asarray(layer).astype(np.float32)
    if t_in < 6:
        k = (t_in + 1) / 6.0
        k = 1 - (1 - k) ** 3
        cut = int(W * k)
        a = a.copy()
        a[:, cut:, 3] = 0
        a = np.roll(a, int((1 - k) * -60), axis=1)
    if t_out < 3:
        rng = np.random.default_rng(t_out + 99)
        a = a.copy()
        for _ in range(8):
            y0 = rng.integers(0, H - 30)
            a[y0:y0 + 30] = np.roll(a[y0:y0 + 30], int(rng.integers(-120, 120)), axis=1)
        a[..., 3] *= t_out / 3.0
    return a

def over(base, a):
    al = a[..., 3:4] / 255.0
    return base * (1 - al) + a[..., :3] * al

# the title and the end card: drawn once
def title_card(src, f, t):
    bg = np.asarray(full(src)).astype(np.float32) * 0.35
    lay = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(lay)
    fb = font(FONT_BIG, 300)
    for i, (word, y) in enumerate((("DRUMFRUIT", 170), ("INSECT", 500))):
        tb = d.textbbox((0, 0), word, font=fb)
        x = (W - (tb[2] - tb[0])) // 2
        d.text((x, y - tb[1]), word, font=fb, fill=(255, 255, 255, 255))
    fs = font(FONT_MONO, 30)
    sub = "ANALOG DRUM MACHINE PLUGIN  //  VST3 · AU · LV2"
    tb = d.textbbox((0, 0), sub, font=fs)
    d.text(((W - tb[2]) // 2, 880), sub, font=fs, fill=CYAN + (255,))
    a = np.asarray(lay).astype(np.float32)
    # slammed in: a hard RGB split that settles in 6 frames, a jitter on every kick
    s = int(max(0, 6 - t) * 9 + push[f] * 10)
    out = over(bg, a)
    if s > 0:
        out[..., 0] = np.roll(out[..., 0], s, axis=1)
        out[..., 2] = np.roll(out[..., 2], -s, axis=1)
    return out

def end_card(src, f, t):
    bg = np.asarray(full(src)).astype(np.float32)
    k = min(1.0, t / 10.0)
    bg *= 1.0 - 0.7 * k
    lay = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(lay)
    fb = font(FONT_BIG, 190)
    tb = d.textbbox((0, 0), "DRUMFRUIT INSECT", font=fb)
    d.text(((W - (tb[2] - tb[0])) // 2, 250 - tb[1]), "DRUMFRUIT INSECT", font=fb, fill=(255, 255, 255, 255))
    fs = font(FONT_SUB, 46)
    for i, (line, col_) in enumerate((("FREE  ·  VST3 · AU · LV2 · STANDALONE", CYAN), ("WINDOWS  ·  MAC  ·  LINUX", (235, 235, 235)))):
        tb = d.textbbox((0, 0), line, font=fs)
        d.text(((W - tb[2]) // 2, 520 + i * 70), line, font=fs, fill=col_ + (255,))
    fm = font(FONT_MONO, 34)
    line = "swtdr34mz-afk.github.io   ·   link in the description"
    tb = d.textbbox((0, 0), line, font=fm)
    d.text(((W - tb[2]) // 2, 770), line, font=fm, fill=(200, 230, 240, 255))
    a = np.asarray(lay).astype(np.float32)
    a[..., 3] *= min(1.0, t / 6.0)
    return over(bg, a)

# ------------------------------------------------------------------------------------------------ a frame
def frame(f):
    beat = f / FPB
    shot, b0, b1 = None, 0, 0
    for s0, s1, sh in SHOTS:
        if s0 <= beat < s1:
            shot, b0, b1 = sh, s0, s1
    if shot is None:
        shot, b0, b1 = SHOTS[-1][2], SHOTS[-1][0], SHOTS[-1][1]
    f0, f1 = int(round(b0 * FPB)), int(round(b1 * FPB))
    t_in, t_out = f - f0, f1 - 1 - f
    src = source(f)
    kind = shot["kind"]
    accent = shot.get("accent", CYAN)
    if kind == "title":
        a = title_card(src, f, t_in)
        return finish(a, f)
    if kind == "end":
        a = end_card(src, f, t_in)
        return finish(a, f)
    if kind == "strobe":
        # a close framing lit for a few frames on the kick, black between
        a = np.asarray(crop(src, shot["rect"], (W, H))).astype(np.float32)
        k = 1.0 if t_in < 5 else max(0.0, 1.0 - (t_in - 5) / 3.0)
        a *= k
        if t_in < 2:
            a = a + (255 - a) * (0.55 if t_in == 0 else 0.2)
        a = glitch(a, f, 0.8) if t_in < 2 else a
        return finish(shake(a, push[f] * 1.5, f), f)
    if kind == "crop":
        im = crop(src, shot["rect"], (W, H))
    elif kind == "split":
        im = split(src, shot["rects"], accent)
    else:
        im = full(src)
    a = np.asarray(im).astype(np.float32)
    if kind == "crop" and shot.get("spot"):
        # the spotlight: the instrument's column lit, the rest of the panel in shade
        x, y, w, h = shot["rect"]
        x = min(max(x, 0), PW - w)
        cx = (shot["spot"] - x) / w * W
        hw = shot.get("spotw", 62) / w * W
        d = np.abs(np.arange(W, dtype=np.float32) - cx)
        m = np.clip((d - hw) / (hw * 0.6), 0, 1)
        m = m * m * (3 - 2 * m)
        a = a * (1 - 0.55 * m)[None, :, None]
    a = shake(a, push[f] * shot.get("shake", 1.0), f)
    g = shot.get("glitch", 2)
    if t_in < g:
        a = glitch(a, f, 1.0 - t_in / max(1, g))
    fl = shot.get("flash", 0.0)
    if fl > 0 and t_in < 4:
        a = a + (255 - a) * fl * (1 - t_in / 4.0) ** 2
    if shot.get("text") or shot.get("tag"):
        a = over(a, wipe(text_layer(shot.get("text"), shot.get("sub"), accent, shot.get("tag"), shot.get("top", False)), t_in, t_out))
    # the HUD: the bar counter and a thin progress line
    return finish(a, f)

_hud = {}
def hud(a, f):
    bar = int(f / FPB / 4) + 1
    key = bar
    if key not in _hud:
        lay = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        d = ImageDraw.Draw(lay)
        fm = font(FONT_MONO, 22)
        d.text((W - 300, 58), "BAR %02d / 32   128 BPM" % bar, font=fm, fill=(230, 240, 245, 170))
        d.text((W - 200, H - 70), "swtdr34mz", font=fm, fill=(230, 240, 245, 150))
        _hud.clear()
        _hud[key] = np.asarray(lay).astype(np.float32)
    a = over(a, _hud[key])
    p = int(W * f / NF)
    a[H - 6:H - 2, :p] = a[H - 6:H - 2, :p] * 0.3 + np.array(CYAN, np.float32) * 0.7
    return a

# ------------------------------------------------------------------------------------------------ render
def render_section(i, f0, f1, path):
    tmp = path + ".part.mp4"
    p = subprocess.Popen(["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", "%dx%d" % (W, H),
                          "-r", str(FPS), "-i", "-", "-c:v", "libx264", "-crf", "17", "-preset", "veryfast",
                          "-pix_fmt", "yuv420p", "-r", str(FPS), tmp], stdin=subprocess.PIPE)
    for f in range(f0, f1):
        a = frame(f)
        beat = f / FPB
        if beat < 120 and beat >= 8:
            a = hud(a, f)
        p.stdin.write(np.clip(a, 0, 255).astype(np.uint8).tobytes())
    p.stdin.close()
    if p.wait() == 0:
        os.replace(tmp, path)
    else:
        raise SystemExit("ffmpeg failed in section %d" % i)

if __name__ == "__main__" and STILLS:
    for f in STILL_FRAMES:
        a = frame(f)
        if 8 <= f / FPB < 120:
            a = hud(a, f)
        Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).save(os.path.join(FILM, "still_%05d.jpg" % f), quality=90)
        print("still", f)
    sys.exit(0)

if __name__ == "__main__":
    work = os.path.join(FILM, "sections")
    os.makedirs(work, exist_ok=True)
    bounds = [int(round(b * 8 * FPB)) for b in range(17)]
    bounds[-1] = NF
    files = []
    for i in range(16):
        path = os.path.join(work, "s%02d.mp4" % i)
        files.append(path)
        if (not ONLY and not os.path.exists(path)) or i in ONLY:
            render_section(i, bounds[i], bounds[i + 1], path)
            print("section", i, "done", flush=True)
    with open(os.path.join(work, "list.txt"), "w") as f:
        for p in files:
            f.write("file '%s'\n" % os.path.abspath(p))
    video = os.path.join(work, "video.mp4")
    subprocess.check_call(["ffmpeg", "-y", "-loglevel", "error", "-f", "concat", "-safe", "0", "-i", os.path.join(work, "list.txt"), "-c", "copy", video])
    # the sound: as the plugin played it, brought to YouTube's loudness
    subprocess.check_call(["ffmpeg", "-y", "-loglevel", "error", "-i", video, "-i", os.path.join(FILM, "audio.wav"), "-map", "0:v", "-map", "1:a",
                           "-c:v", "copy", "-af", "loudnorm=I=-14:TP=-1.0:LRA=9", "-ar", "48000", "-c:a", "aac", "-b:a", "320k", "-shortest", OUT])
    print("done:", OUT)
