#!/usr/bin/env python3
"""The YouTube demo, cut from what tools/film.cpp filmed (the window - the kit bar and the panel - at 3x, every
frame, and its sound).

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
SRC = float(os.environ.get("FILM_SCALE", "3"))   # the window's pixels a unit in the filmed frames
PW, PH = 1280, 986                # the window (the kit bar, 46 high, over the panel), in units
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
# (window units: the kit bar at the top, 46 high; the panel under it)
def close(cx, y=52, w=540):       # one instrument: its head, its knobs (540 x 304 units)
    return (cx - w / 2, y, w, w * 9 / 16)
T = {   # tight: 720 x 405 units, or closer
    "kick": close(282), "sn1": close(401), "sn2": close(521), "tom": close(641), "cym": close(761),
    "hats": close(942), "fm": close(1062), "fm_top": (640, 46, 640, 360),
    "kit": (40, 0, 640, 360),                  # the kit bar and the knobs under it (they jump with the kit)
    "kit_t": (90, 0, 480, 270),                # the kit's name, close
    "output": (560, 581, 720, 405), "display": (40, 581, 720, 405), "drag": (330, 716, 480, 270),
    "roller": (500, 470, 720, 405), "color": (0, 300, 720, 405), "vibe": (60, 581, 720, 405),
    "sends": (560, 581, 720, 405), "steps": (210, 480, 720, 405), "steps_r": (560, 480, 720, 405),
    "pads": (210, 300, 720, 405), "pads_r": (560, 300, 720, 405),
}
M = {   # medium: 960 x 540 units
    "top_l": (0, 0, 960, 540), "top_r": (320, 0, 960, 540), "steps": (230, 446, 960, 540),
    "mid_l": (60, 300, 960, 540), "mid_r": (320, 300, 960, 540),
}
def pane(cx, w=240, y=52):        # a column for a split screen (portrait)
    return (min(max(cx - w / 2, 0), PW - w), y, w, 405)
KIT_PANE = (150, 0, 240, 405)     # the kit's name in a split pane

# ------------------------------------------------------------------------------------------------ the edit
# (start beat, end beat, shot); a shot: dict(kind=crop|split|full|strobe|title|end, ...)
def C(r, **k): return dict(kind="crop", rect=r, **k)
def S(*rs, **k): return dict(kind="split", rects=rs, **k)
def F(**k): return dict(kind="full", **k)

SHOTS = []
def add(b0, b1, shot): SHOTS.append((b0, b1, shot))

# bars 0-1: the cold open - a strobe of close framings on the kicks, then the title slammed in
for i, name in enumerate(["kick", "kit", "output", "pads", "fm_top", "steps"]):
    add(i, i + 1, dict(kind="strobe", rect=T[name]))
add(6, 8, dict(kind="title"))
# bars 2-3: the new look
add(8, 12, F(text="NEW LOOK", sub="the same machine, redrawn", tag="DRUMFRUIT INSECT 1.6"))
add(12, 13, C(M["top_l"]))
add(13, 14, C(T["steps"]))
add(14, 16, S(pane(282), pane(521), pane(882), tag="64-STEP SEQUENCER"))
# bars 4-7: the analog engine, the knobs turned
add(16, 18, C(T["kick"], text="ANALOG ENGINE", sub="warm · round · alive", tag="10 VOICES", spot=282))
add(18, 19, C(T["pads"]))
add(19, 20, S(pane(282), pane(282, 240, 300)))
add(20, 22, C(T["sn1"], text="SNARE", sub="tone / snap · decay", spot=401))
add(22, 24, C(T["steps"]))
add(24, 26, C(T["hats"], text="HI-HATS", sub="tone · open decay · choke", spot=942, spotw=110))
add(26, 28, S(pane(882), pane(1002), pane(1062)))
add(28, 30, C(T["fm"], text="FM DRUM", sub="mod pitch · fm amount", spot=1062))
for j, r in enumerate([T["tom"], T["pads"], T["kick"], T["fm"]]):
    add(30 + j * 0.5, 30.5 + j * 0.5, C(r, glitch=3))
# bars 8-15: KITS - a new kit on every bar, the beat running on
kits = [dict(text="KITS", sub="the sound of all ten drums", tag="NEW IN 1.6"),
        dict(text="SWITCH ON THE FLY", sub="the beat keeps playing"),
        dict(tag="12 FACTORY KITS"),
        dict(text="12 FACTORY KITS", sub="boom bap · techno · acid · dub"),
        dict(tag="HOUSE MANTIS"),
        dict(text="ONE CLICK", sub="trap · industrial · metal"),
        dict(tag="INDUSTRIAL MOTH"),
        dict(tag="METAL SWARM")]
others = [T["kick"], T["sn2"], T["fm"], T["sends"], T["hats"], T["kick"], T["output"], T["cym"]]
for i, k in enumerate(kits):
    b = 32 + 4 * i
    add(b, b + 2, C(T["kit"] if i % 2 == 0 else T["kit_t"], glitch=3, **k))
    add(b + 2, b + 3, C(others[i]))
    add(b + 3, b + 4, S(KIT_PANE, pane([282, 521, 1062, 761][i % 4]), pane([882, 401, 641, 1002][i % 4])))
# bars 16-17: your own kits
add(64, 66, C(T["kit"], text="SAVE YOUR OWN", sub="a * shows the kit was changed", tag="SAVE"))
add(66, 67, C(T["kick"], spot=282))
add(67, 68, C(T["kit_t"]))
add(68, 70, C(T["kit_t"], text="SHARE THEM", sub="kit files · one folder · discord"))
add(70, 72, C(M["top_l"]))
# bars 18-19: drag the pattern out
add(72, 76, C(T["drag"], drag="WAV", text="DRAG INTO YOUR DAW", sub="the pattern as WAV or MIDI", top=True, tag="DRAG & DROP"))
add(76, 77, C(T["steps"]))
add(77, 79, C(T["drag"], drag="MIDI"))
add(79, 80, S(pane(282), pane(521), pane(882)))
# bars 20-21: COLOR and the roller
add(80, 82, C(T["color"], text="COLOR", sub="every drum has a second voice", accent=ORANGE, tag="HOLD COLOR"))
add(82, 83, C(T["steps"], accent=ORANGE))
add(83, 84, S(pane(282), pane(521), pane(1062), accent=ORANGE))
add(84, 86, C(T["roller"], text="ROLLER", sub="1/4 · 1/8 · 1/16 · 1/32", tag="STEPS 9-12"))
add(86, 88, C(T["roller"], glitch=4))
# bars 22-23: VIBE - the breakdown (the DUB WASP kit)
add(88, 90, C(T["kit_t"], tag="DUB WASP"))
add(90, 93, C(T["vibe"], text="VIBE MODE", sub="reverb sends · master filter", tag="ORIGINAL | VIBE", top=True))
add(93, 94, C(T["sends"]))
add(94, 95, C(T["vibe"]))
add(95, 96, C(T["sn1"], glitch=4))
# bars 24-29: the drop and the last run - a kit change on the bars 26, 27, 28 and 29
drop = [F(flash=1.0, shake=2.5, tag="DROP"), C(T["kick"]), S(pane(282), pane(521), pane(882)), C(M["top_r"]),
        C(T["output"], text="DISTORTION", sub="from dirty to oblivion", accent=ORANGE), C(T["output"], accent=ORANGE),
        S(pane(401), pane(641), pane(1062)), C(T["fm"]),
        C(T["kit"]), C(T["kick"]), C(T["pads"]), C(T["hats"]),
        C(T["kit_t"], flash=0.4), C(T["sn1"]), C(T["roller"]), C(T["roller"]),
        F(flash=1.0, shake=2.5), S(pane(282), pane(521), pane(1062)), C(T["kit"]), C(M["mid_l"]),
        C(T["kit_t"]), S(pane(401), pane(882)), C(T["sends"]), C(M["top_l"])]
for j, sh in enumerate(drop):
    sh.setdefault("glitch", 2)
    add(96 + j, 97 + j, sh)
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
def text_layer(text, sub, accent, tag, top=False, tag_low=False):
    key = (text, sub, accent, tag, top, tag_low)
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
        ty = H - 130 if tag_low else 54        # (low: under a framing of the kit bar, which fills the top)
        d.rectangle((60, ty, 72, ty + 36), fill=accent + (255,))
        d.text((88, ty + 2), tag, font=fm, fill=(235, 245, 250, 230))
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

# the pattern dragged out of its key: a cursor, the file under it, into a DAW track that appears at the right
KEYS = {"WAV": (521, 866), "MIDI": (583, 866)}
def drag_overlay(a, rect, which, t):
    x, y, w, h = rect
    kx, ky = KEYS[which]
    sx, sy = (kx - x) / w * W, (ky - y) / h * H
    ex, ey = W * 0.80, H * 0.30
    lay = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(lay)
    # the DAW lane: a dark track, the clip landing in it
    k_lane = min(1.0, max(0.0, (t - 6) / 6))
    if k_lane > 0:
        lx0, ly0, lx1, ly1 = W * 0.60, H * 0.20, W * 0.97, H * 0.40
        d.rounded_rectangle((lx0, ly0, lx1, ly1), 14, fill=(18, 20, 24, int(235 * k_lane)), outline=(80, 90, 100, int(255 * k_lane)), width=3)
        d.text((lx0 + 22, ly0 + 14), "AUDIO 1" if which == "WAV" else "MIDI 1", font=font(FONT_MONO, 28), fill=(200, 210, 220, int(255 * k_lane)))
    T0, T1 = 10, 40
    if t < T0:          # the cursor comes to the key
        u = 1 - (1 - t / T0) ** 3
        cx, cy = sx + (1 - u) * 260, sy + (1 - u) * 180
        chip = False
    elif t < T1:        # pressed: the file follows
        u = (t - T0) / (T1 - T0)
        u = u * u * (3 - 2 * u)
        cx, cy = sx + (ex - sx) * u, sy + (ey - sy) * u - math.sin(u * math.pi) * 120
        chip = True
    else:
        cx, cy = ex + 40, ey + 40
        chip = False
    name = "DRUMFRUIT INSECT.wav" if which == "WAV" else "DRUMFRUIT INSECT.mid"
    col_ = CYAN if which == "WAV" else ORANGE
    fs = font(FONT_SUB, 34)
    if chip:
        tb = d.textbbox((0, 0), name, font=fs)
        cw = tb[2] - tb[0] + 90
        d.rounded_rectangle((cx + 18, cy + 18, cx + 18 + cw, cy + 82), 12, fill=(24, 26, 30, 235), outline=col_ + (255,), width=3)
        d.rectangle((cx + 34, cy + 32, cx + 58, cy + 68), fill=col_ + (255,))
        d.text((cx + 72, cy + 30), name, font=fs, fill=(240, 240, 240, 255))
    if t >= T1:         # the clip in the lane
        lx0, ly0, lx1, ly1 = W * 0.60, H * 0.20, W * 0.97, H * 0.40
        cx0, cy0, cx1, cy1 = lx0 + 20, ly0 + 64, lx1 - 20, ly1 - 18
        d.rounded_rectangle((cx0, cy0, cx1, cy1), 8, fill=col_ + (200,))
        d.text((cx0 + 14, cy0 + 6), name, font=font(FONT_SUB, 26), fill=(10, 12, 14, 255))
        rng = np.random.default_rng(3)
        mid = (cy0 + cy1) / 2 + 12
        for i in range(int(cx1 - cx0) // 18):
            xx = cx0 + 10 + i * 18
            if which == "WAV":
                hh = (0.9 if i % 8 == 0 else 0.35 + 0.3 * rng.random()) * (cy1 - cy0 - 44) / 2
                d.line((xx, mid - hh, xx, mid + hh), fill=(10, 12, 14, 220), width=6)
            elif i % 2 == 0:
                yy = cy0 + 40 + rng.integers(0, int(cy1 - cy0 - 52))
                d.rectangle((xx, yy, xx + 22, yy + 8), fill=(10, 12, 14, 220))
    # the cursor: an arrow
    arrow = [(0, 0), (0, 46), (12, 35), (21, 56), (29, 52), (20, 32), (35, 32)]
    d.polygon([(cx + px, cy + py) for px, py in arrow], fill=(255, 255, 255, 255), outline=(0, 0, 0, 255))
    return over(a, np.asarray(lay).astype(np.float32))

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
    sub = "ANALOG DRUM MACHINE PLUGIN  //  NEW: KITS"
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
    for i, (line, col_) in enumerate((("NEW IN 1.6: KITS  ·  FREE", CYAN), ("VST3 · AU · LV2  ·  WINDOWS · MAC · LINUX", (235, 235, 235)))):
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
    if kind == "crop" and shot.get("drag"):
        a = drag_overlay(a, shot["rect"], shot["drag"], t_in)
    a = shake(a, push[f] * shot.get("shake", 1.0), f)
    g = shot.get("glitch", 2)
    if t_in < g:
        a = glitch(a, f, 1.0 - t_in / max(1, g))
    fl = shot.get("flash", 0.0)
    if fl > 0 and t_in < 4:
        a = a + (255 - a) * fl * (1 - t_in / 4.0) ** 2
    if shot.get("text") or shot.get("tag"):
        a = over(a, wipe(text_layer(shot.get("text"), shot.get("sub"), accent, shot.get("tag"), shot.get("top", False),
                                       kind == "crop" and shot["rect"][1] < 20), t_in, t_out))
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
