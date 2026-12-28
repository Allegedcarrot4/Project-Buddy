#!/usr/bin/env python3
"""
Pocket-Sized AI Companion Robot - Laptop Simulation
====================================================
Bloub Circle robot face, pixel-accurate to https://bloub.vercel.app/
(jeremy-prt/bloub, commit b4bb3c1, MIT).

Renders Bloub's actual engine output in Python: tilted gaze-projected capsule
eyes, arc decor, dot particles, depth alpha, blink schedule, liveliness drift,
state morph transitions, and the default catalog cycle. Output is strict
monochrome white-on-black with ordered 8x8 Bayer dither, matching the ESP32
firmware rasterizer.

Run: python robot_sim.py
"""

import tkinter as tk
import time
import random
import math
from PIL import Image, ImageTk

# ---------------------------------------------------------------------------
# Screen
# ---------------------------------------------------------------------------
SCREEN_WIDTH = 320
SCREEN_HEIGHT = 172
TARGET_FPS = 15
FRAME_INTERVAL_MS = 1000.0 / TARGET_FPS
SCALE = 3  # laptop upscale factor

COLOR_BLACK = "#000000"
COLOR_WHITE = "#FFFFFF"

FACE_CENTER_X = SCREEN_WIDTH // 2      # 160
FACE_CENTER_Y = SCREEN_HEIGHT // 2     # 86
FACE_CIRCLE_R = 70                     # Bloub Circle body radius

# ---------------------------------------------------------------------------
# Bloub math (ported from bloub_math.*)
# ---------------------------------------------------------------------------
kPi = math.pi
kTau = 2.0 * math.pi


def clamp(v, lo=0.0, hi=1.0):
    return max(lo, min(hi, v))


def lerp(a, b, t):
    return a + (b - a) * t


def js_round(v):
    return math.floor(v + 0.5)


def r2(v):
    return js_round(v * 100.0) / 100.0


def wrap(t, period):
    return t - period * math.floor(t / period)


def frac(t):
    return t - math.floor(t)


def ease_out_cubic(t):
    return 1.0 - (1.0 - t) ** 3


def ease_in_out_cubic(t):
    if t < 0.5:
        return 4.0 * t ** 3
    return 1.0 - (-2.0 * t + 2.0) ** 3 / 2.0


def ease_out_quint(t):
    return 1.0 - (1.0 - t) ** 5


def is_finite(v):
    return v == v and abs(v) <= 1.7976931348623157e308


class Rng:
    """mulberry32, bit-for-bit match with Bloub's createRng()."""
    def __init__(self, seed):
        self.a = seed & 0xFFFFFFFF

    def next(self):
        self.a = (self.a + 0x6d2b79f5) & 0xFFFFFFFF
        t = self.a
        t = (t ^ (t >> 15)) * ((1 | t) & 0xFFFFFFFF) & 0xFFFFFFFF
        t = (t + ((t ^ (t >> 7)) * ((61 | t) & 0xFFFFFFFF))) ^ t
        t &= 0xFFFFFFFF
        return (t ^ (t >> 14)) / 4294967296.0


def loop_noise(t, period, seed=0.0):
    p = (t / period) * kTau
    return (0.55 * math.sin(p + seed) +
            0.3 * math.sin(2.0 * p + seed * 1.7 + 1.1) +
            0.15 * math.sin(3.0 * p + seed * 2.3 + 2.4))


# ---------------------------------------------------------------------------
# Bloub constants (ported from bloub_data.*)
# ---------------------------------------------------------------------------
kEyeSplit = 15.46
kEyeW = 0.186
kEyeH = 0.412
kRestGaze = (28.49, 28.62, -13.0)

kDotX = (-0.557, -0.013, 0.532)
kDotR = 0.165
kDotPeak = 1.25
kTearR1 = 0.118
kTearR2 = 0.012
kTearOffset = 0.172
kBarUprightCy = -0.1875
kTriOrbit = 0.213
kCometDot = 0.129
kNotifAngle = -42.0
kNotifDist = 1.003
kNotifR = 0.15
kNotifPop = 1.14
kNotifMargin = 0.054

kProfileSamples = 64

kProfileEgg = (
    0.8369, 0.8424, 0.8497, 0.8585, 0.8674, 0.8775, 0.8878, 0.8983,
    0.9089, 0.9185, 0.9288, 0.9374, 0.9445, 0.9504, 0.9543, 0.9559,
    0.9555, 0.9519, 0.9466, 0.9389, 0.9302, 0.9193, 0.9085, 0.8969,
    0.8852, 0.8734, 0.8625, 0.8513, 0.8411, 0.8325, 0.8243, 0.8179,
    0.8137, 0.8112, 0.8102, 0.8128, 0.8178, 0.8262, 0.8374, 0.8518,
    0.8702, 0.8922, 0.9169, 0.9446, 0.9741, 1.0023, 1.0267, 1.0433,
    1.0481, 1.0393, 1.0216, 0.9970, 0.9697, 0.9418, 0.9169, 0.8949,
    0.8760, 0.8604, 0.8490, 0.8394, 0.8337, 0.8314, 0.8305, 0.8326)

kProfileHexagon = (
    0.9210, 0.9282, 0.9441, 0.9706, 0.9984, 1.0059, 0.9896, 0.9562,
    0.9290, 0.9124, 0.9047, 0.9058, 0.9157, 0.9349, 0.9642, 0.9873,
    0.9882, 0.9665, 0.9336, 0.9105, 0.8968, 0.8918, 0.8955, 0.9080,
    0.9293, 0.9611, 0.9820, 0.9812, 0.9590, 0.9282, 0.9089, 0.8978,
    0.8964, 0.9026, 0.9189, 0.9439, 0.9778, 0.9990, 0.9964, 0.9713,
    0.9439, 0.9274, 0.9196, 0.9206, 0.9308, 0.9502, 0.9799, 1.0121,
    1.0226, 1.0071, 0.9752, 0.9510, 0.9366, 0.9316, 0.9351, 0.9485,
    0.9711, 1.0026, 1.0213, 1.0155, 0.9863, 0.9547, 0.9347, 0.9232)

kProfileTriangle = (
    0.7819, 0.8211, 0.8747, 0.9440, 1.0223, 1.0960, 1.1401, 1.1340,
    1.0808, 1.0047, 0.9265, 0.8603, 0.8104, 0.7730, 0.7450, 0.7273,
    0.7151, 0.7118, 0.7148, 0.7245, 0.7427, 0.7680, 0.8037, 0.8518,
    0.9148, 0.9876, 1.0583, 1.1073, 1.1109, 1.0667, 0.9940, 0.9164,
    0.8482, 0.7948, 0.7555, 0.7261, 0.7056, 0.6925, 0.6859, 0.6869,
    0.6938, 0.7084, 0.7305, 0.7615, 0.8040, 0.8595, 0.9311, 1.0092,
    1.0791, 1.1171, 1.1054, 1.0501, 0.9779, 0.9050, 0.8450, 0.7990,
    0.7656, 0.7413, 0.7258, 0.7160, 0.7146, 0.7204, 0.7330, 0.7528)

kShapeMorph = 0.45
kLookMorph = 0.24
kMinBlock = 0.6
kFrameAlphaFilter = 0.01
kFrameDotRadiusFilter = 0.0005

kStateDefs = [
    # id, name, duration, minDuration, morph, blinkIn, baseBody, baseFace
    ("idle",      2.4, 0.0, 0.45, False, True,  True),
    ("thinking",  2.6, 0.0, 0.4,  True, False, False),
    ("wink",      1.6, 0.0, 0.3,  True, True,  False),
    ("wide",      1.8, 0.0, 0.55, True, True,  False),
    ("alert",     2.4, 2.0, 0.45, False, False, False),
    ("notify",    2.2, 0.0, 0.5,  True, True,  False),
    ("exclaim",   2.0, 0.0, 0.45, False, False, False),
    ("sleep",     2.4, 0.0, 0.5,  False, False, False),
    ("egg",       1.8, 0.0, 0.4,  True, False, False),
    ("hexagon",   1.6, 0.0, 0.4,  True, False, False),
    ("play",      2.0, 0.0, 0.5,  True, False, False),
    ("orbit",     3.4, 2.5, 0.6,  False, False, False),
    ("burst",     2.6, 2.4, 0.4,  False, False, False),
    ("comet",     2.4, 2.4, 0.45, False, False, False),
    ("swirl",     1.3, 1.3, 0.3,  True, True,  True),
]

kStateNames = [d[0] for d in kStateDefs]

kPoseSeconds = (
    1.0,   # idle
    1.1,   # thinking
    0.8,   # wink
    0.8,   # wide
    0.75,  # alert
    0.9,   # notify
    0.8,   # exclaim
    0.45,  # sleep
    0.8,   # egg
    0.8,   # hexagon
    0.9,   # play
    1.2,   # orbit
    0.45,  # burst
    1.15,  # comet
    0.5,   # swirl
)

kSequence = [
    "idle", "thinking", "wink", "wide", "alert", "notify", "exclaim",
    "sleep", "egg", "hexagon", "play", "orbit", "burst", "comet"]

kExpressionNames = [
    "neutre", "attentif", "surpris", "excite", "heureux", "hilare",
    "colere", "triste", "effraye", "mefiant", "confus", "curieux",
    "fier", "timide", "blase", "somnolent"]

# English aliases for Bloub's expression names, so commands accept familiar
# spellings while staying compatible with Bloub's catalogue IDs.
EXPRESSION_ALIASES = {
    "neutral":     "neutre",
    "attentive":   "attentif",
    "surprised":   "surpris",
    "excited":     "excite",
    "happy":       "heureux",
    "hilarious":   "hilare",
    "angry":       "colere",
    "sad":         "triste",
    "afraid":      "effraye",
    "suspicious":  "mefiant",
    "confused":    "confus",
    "curious":     "curieux",
    "proud":       "fier",
    "shy":         "timide",
    "bored":       "blase",
    "sleepy":      "somnolent",
}

# expressions.ts: (id, gaze(yaw,pitch,roll), split, (w,h,open,tilt) x2)
kExpressions = [
    ("neutre",   (28.49, 28.62, -13.0), 15.46, ((0.186, 0.412, 1.0, 0.0),  (0.186, 0.412, 1.0, 0.0))),
    ("attentif", (4.0,   5.0,  -4.0),   16.0, ((0.210, 0.440, 1.0, 0.0),  (0.210, 0.440, 1.0, 0.0))),
    ("surpris",  (3.0,  -3.0,   0.0),   19.0, ((0.450, 0.470, 1.0, 0.0),  (0.450, 0.470, 1.0, 0.0))),
    ("excite",   (6.0, -14.0,   0.0),   19.5, ((0.400, 0.560, 1.0, -10.0), (0.400, 0.560, 1.0, 10.0))),
    ("heureux",  (5.0,   9.0,   0.0),   17.0, ((0.270, 0.170, 1.0, 14.0), (0.270, 0.170, 1.0, -14.0))),
    ("hilare",   (4.0,  14.0,   0.0),   18.0, ((0.340, 0.130, 1.0, 20.0), (0.340, 0.130, 1.0, -20.0))),
    ("colere",   (3.0,   7.0,   0.0),   17.0, ((0.340, 0.150, 1.0, 30.0), (0.340, 0.150, 1.0, -30.0))),
    ("triste",   (3.0, -13.0,   0.0),   16.0, ((0.220, 0.400, 1.0, -28.0), (0.220, 0.400, 1.0, 28.0))),
    ("effraye",  (2.0, -20.0,   0.0),   20.5, ((0.400, 0.600, 1.0, 0.0),  (0.400, 0.600, 1.0, 0.0))),
    ("mefiant",  (12.0,  6.0,  -6.0),   16.0, ((0.210, 0.400, 1.0, 0.0),  (0.220, 0.150, 1.0, 0.0))),
    ("confus",  (-14.0,  3.0,   8.0),   16.5, ((0.200, 0.440, 1.0, -18.0), (0.280, 0.170, 1.0, 14.0))),
    ("curieux",  (16.0,  -9.0, -15.0),  16.5, ((0.240, 0.460, 1.0, -8.0), (0.200, 0.380, 1.0, -8.0))),
    ("fier",     (5.0,  17.0,   0.0),   17.0, ((0.300, 0.150, 1.0, 18.0), (0.300, 0.150, 1.0, -18.0))),
    ("timide",  (-19.0, -14.0,  -7.0),  14.0, ((0.170, 0.300, 1.0, 0.0),  (0.170, 0.300, 1.0, 0.0))),
    ("blase",   (-22.0,   2.0,   0.0),  16.0, ((0.300, 0.120, 1.0, 0.0),  (0.300, 0.120, 1.0, 0.0))),
    ("somnolent",(6.0,  -9.0,  -3.0),  16.0, ((0.200, 0.420, 0.42, 0.0),  (0.200, 0.420, 0.42, 0.0))),
]

# ---------------------------------------------------------------------------
# Bloub decor tables (ported from initTables)
# ---------------------------------------------------------------------------

def _build_ring_seeds():
    rng = Rng(0xa11ce)
    seeds = []
    for i in range(6):
        seeds.append({
            "a": 1.3 + rng.next() * 0.1,
            "k": 0.05 + rng.next() * 0.4,
            "tilt": (i / 6.0) * kPi + rng.next() * 0.5,
            "speed": 3.0 + rng.next() * 0.7,
            "phase": rng.next() * kTau,
            "sweep": 0.6 + rng.next() * 0.25,
            "hue": (i * 360.0) / 6.0 + rng.next() * 30.0,
            "hueSpan": 60.0 + rng.next() * 60.0,
            "width": 0.05 + rng.next() * 0.012,
            "cx": 0.0, "cy": 0.1,
        })
    return seeds


def _build_swoosh_seeds():
    seeds = []
    for i in range(4):
        di = float(i)
        seeds.append({
            "a": 0.78 + di * 0.2,
            "k": 0.05 + di * 0.02,
            "tilt": -0.62 + di * 0.05,
            "speed": 0.3,
            "phase": 0.06 * di,
            "sweep": 0.4,
            "hue": 95.0 + di * 62.0,
            "hueSpan": 100.0,
            "width": 0.05,
            "cx": 0.0, "cy": -0.12,
        })
    return seeds


def _build_comet_seeds():
    rng = Rng(0xc0e7)
    seeds = []
    for i in range(4):
        d = float(i) - 1.5
        seeds.append({
            "a": 0.85 * (1.0 + d * 0.03),
            "k": (0.15 / 0.85) * (1.0 + d * 0.16),
            "tilt": (34.0 * kPi) / 180.0 + d * 0.035,
            "speed": 210.0 / 360.0,
            "phase": -float(i) * 0.045 + rng.next() * 0.012,
            "sweep": 0.34,
            "hue": float(i) * 85.0 + rng.next() * 20.0,
            "hueSpan": 80.0,
            "width": 0.095,
            "cx": 0.0, "cy": 0.0,
        })
    return seeds


def _build_particle_seeds():
    rng = Rng(0xbeef)
    seeds = []
    for i in range(5):
        seeds.append({
            "birth": float(i) * 0.2,
            "angle": rng.next() * kTau,
            "rho": 0.58 + rng.next() * 0.18,
        })
    return seeds


def _build_blink_schedule():
    rng = Rng(0x5eed)
    blinks = []
    t = 1.4
    while t < 900.0 and len(blinks) < 1024:
        blinks.append(t)
        t += 1.9 + rng.next() * 2.7
        if rng.next() < 0.18 and len(blinks) < 1024:
            blinks.append(t)
            t += 0.24
    return blinks


RING_SEEDS = _build_ring_seeds()
SWOOSH_SEEDS = _build_swoosh_seeds()
COMET_SEEDS = _build_comet_seeds()
PARTICLE_SEEDS = _build_particle_seeds()
BLINK_SCHEDULE = _build_blink_schedule()

# Tear polygon (96 steps hull of circles)
kTearSteps = 96


def _build_tear_polygon():
    # hullOfCircles(0, -0.505, 0.132, 0, 0.13, 0.075) -> profile from (0, kBarUprightCy)
    # Simpler: build teardrop from hull of two circles then sample
    x1, y1, r1 = 0.0, -0.505, 0.132
    x2, y2, r2v = 0.0, 0.13, 0.075
    dx = x2 - x1
    dy = y2 - y1
    dist = math.hypot(dx, dy)
    if dist == 0.0:
        dist = 1e-6
    base = math.atan2(dy, dx)
    spread = math.acos(clamp((r1 - r2v) / dist, -1.0, 1.0))
    half = kTearSteps // 2
    poly = []
    for i in range(half + 1):
        a = base + spread + ((kTau - 2.0 * spread) * i) / half
        poly.append((x1 + math.cos(a) * r1, y1 + math.sin(a) * r1))
    for i in range(half + 1):
        a = base - spread + ((2.0 * spread) * i) / half
        poly.append((x2 + math.cos(a) * r2v, y2 + math.sin(a) * r2v))
    # profileFromPolygon around (0, kBarUprightCy) with 64 rays -> radii; we want the tear path itself
    # For the tear dot we just need the polygon path in units of radius, centered roughly at origin
    # Shift so centre is near origin
    cx = sum(p[0] for p in poly) / len(poly)
    cy = sum(p[1] for p in poly) / len(poly)
    return [(round(px - cx, 4), round(py - cy, 4)) for px, py in poly]


TEAR_POLYGON = _build_tear_polygon()
TEAR_POLYGON_COUNT = len(TEAR_POLYGON)


# ---------------------------------------------------------------------------
# Bloub helpers
# ---------------------------------------------------------------------------

def radius_at_angle(radii, angle, rot=0.0):
    n = kProfileSamples
    t = wrap(angle - rot, kTau) / kTau * n
    i = int(math.floor(t))
    i0 = i % n
    i1 = (i0 + 1) % n
    return lerp(radii[i0], radii[i1], t - i)


def blink_lid(t):
    for start in BLINK_SCHEDULE:
        if t < start:
            break
        k = (t - start) / 0.18
        if 0.0 <= k <= 1.0:
            if k < 0.45:
                return 1.0 - k / 0.45
            return (k - 0.45) / 0.55
    return 1.0


def blink_scale(lid):
    return 0.06 + 0.94 * clamp(lid)


def dot_pulse(t, index):
    x = (t - float(index) * 0.5) / 1.5
    p = frac(frac(x) + 1.0)
    if p < 0.5:
        k = 0.5 - 0.5 * math.cos(p * kTau)
    else:
        k = 0.0
    return clamp(k * 2.0)


def spin_vec3(u, v, angle):
    c = math.cos(angle)
    s = math.sin(angle)
    out_u = (u[0] * c + v[0] * s, u[1] * c + v[1] * s, u[2] * c + v[2] * s)
    out_v = (v[0] * c - u[0] * s, v[1] * c - u[1] * s, v[2] * c - u[2] * s)
    return out_u, out_v


def eye_poses(gaze, scale, split):
    f = [0.0, 0.0, 1.0]
    right = [1.0, 0.0, 0.0]
    down = [0.0, 1.0, 0.0]
    u, v = spin_vec3(f, right, math.radians(gaze[0]))
    f, right = list(u), list(v)
    u, v = spin_vec3(down, f, math.radians(gaze[1]))
    down, f = list(u), list(v)
    u, v = spin_vec3(right, down, math.radians(gaze[2]))
    right, down = list(u), list(v)

    out = []
    for k in range(2):
        side = -1.0 if k == 0 else 1.0
        ef, er = spin_vec3(f, right, math.radians(split * side))
        e = {
            "x": ef[0] * scale,
            "y": ef[1] * scale,
            "a": er[0],
            "b": er[1],
            "c": down[0],
            "d": down[1],
            "depth": ef[2],
        }
        out.append(e)
    return out


def liveliness(t, wander, blink):
    d_yaw = (loop_noise(t, 11.3, 0.4) * 5.5 + loop_noise(t, 3.7, 2.1) * 1.6) * wander
    d_pitch = (loop_noise(t, 9.1, 1.3) * 4.2 + loop_noise(t, 4.3, 0.7) * 1.3) * wander
    d_roll = loop_noise(t, 13.7, 3.2) * 2.2 * wander
    lid = blink_lid(t) if blink else 1.0
    drift_x = loop_noise(t, 7.9, 1.9) * 0.006
    drift_y = loop_noise(t, 5.3, 0.3) * 0.007
    breath = 1.0 + math.sin((t / 3.4) * kPi * 2.0) * 0.005
    return {
        "dYaw": d_yaw, "dPitch": d_pitch, "dRoll": d_roll,
        "lid": lid, "driftX": drift_x, "driftY": drift_y, "breath": breath,
    }


# ---------------------------------------------------------------------------
# Bloub state poses (ported from statePose)
# ---------------------------------------------------------------------------

def state_pose(state_id, t):
    """Return a raw Pose dict for the given state at local time t."""
    p = {
        "sil": {"radii": [1.0] * kProfileSamples, "rot": 0.0, "cx": 0.0, "cy": 0.0,
                "sx": 1.0, "sy": 1.0},
        "offX": 0.0, "offY": 0.0,
        "gaze": kRestGaze,
        "split": kEyeSplit,
        "eyes": [{"w": kEyeW, "h": kEyeH, "open": 1.0, "tilt": 0.0},
                 {"w": kEyeW, "h": kEyeH, "open": 1.0, "tilt": 0.0}],
        "eyeAlpha": 1.0, "bodyAlpha": 1.0,
        "dots": [], "dotCount": 0, "dotsBehind": False,
        "arcs": [], "arcCount": 0,
        "hasNotif": False, "notifX": 0.0, "notifY": 0.0, "notifR": 0.0, "notifNotch": 0.0,
    }

    if state_id == "idle":
        pass

    elif state_id == "thinking":
        mid = dot_pulse(t, 1)
        emerge = 0.3 + 0.7 * ease_out_cubic(clamp(t / 0.3))
        r = kDotR * (1.0 + (kDotPeak - 1.0) * mid)
        p["sil"] = {"radii": [r] * kProfileSamples, "rot": 0.0,
                    "cx": kDotX[1], "cy": 0.0, "sx": 1.0, "sy": 1.0}
        p["eyeAlpha"] = 0.0
        for j in range(2):
            i = 0 if j == 0 else 2
            k = dot_pulse(t, i)
            p["dots"].append({
                "x": kDotX[i] * emerge, "y": 0.0,
                "r": kDotR * (1.0 + (kDotPeak - 1.0) * k),
                "opacity": 0.55 + 0.45 * k, "shape": "circle", "rot": 0.0,
                "hasDepth": False, "depth": 0.0,
            })

    elif state_id == "wink":
        p["gaze"] = (-5.37, 4.55, 6.7)
        p["split"] = 16.25
        p["eyes"] = [{"w": 0.236, "h": 0.464, "open": 1.0, "tilt": 0.0},
                     {"w": 0.447, "h": 0.089, "open": 1.0, "tilt": 0.0}]

    elif state_id == "wide":
        p["gaze"] = (6.92, -21.96, 11.6)
        p["split"] = 18.43
        p["eyes"] = [{"w": 0.356, "h": 0.875, "open": 1.0, "tilt": 0.0},
                     {"w": 0.356, "h": 0.875, "open": 1.0, "tilt": 0.0}]

    elif state_id == "alert":
        prog = clamp(t / 1.5)
        travel = ease_in_out_cubic(prog) * 0.82 - 0.087
        back = clamp((t - 1.6) / 0.4) if t > 1.6 else 0.0
        x = travel * (1.0 - back) + 0.1 * back
        buzz = math.sin(t * 2.5 * kTau) * 0.005
        tilt = (17.7 * kPi) / 180.0
        # barItalic profile
        p["sil"] = {"radii": list(kProfileHexagon), "rot": tilt,
                    "cx": x, "cy": -0.325 - buzz, "sx": 1.0, "sy": 1.0}
        # Use barItalic radii (pure capsule) - approximate with hexagon is wrong;
        # build barItalic via hull of circles (simplified here as ellipse)
        p["eyeAlpha"] = 0.0
        p["dots"].append({
            "x": x - math.sin(tilt) * 0.58,
            "y": -0.325 + math.cos(tilt) * 0.58 + buzz * 2.8,
            "r": 0.118, "opacity": 1.0, "shape": "tear",
            "rot": tilt * 180.0 / kPi, "hasDepth": False, "depth": 0.0,
        })

    elif state_id == "notify":
        prog = clamp(t / 0.45)
        pop = 1.0 + (kNotifPop - 1.0) * math.sin(prog * kPi) * (1.0 - prog * 0.35)
        r = kNotifR * (pop if prog < 1.0 else 1.0)
        a = (kNotifAngle * kPi) / 180.0
        p["gaze"] = (-21.94, -5.82, -12.2)
        p["split"] = 18.89
        p["eyes"] = [{"w": 0.505, "h": 0.498, "open": 1.0, "tilt": 0.0},
                     {"w": 0.505, "h": 0.498, "open": 1.0, "tilt": 0.0}]
        p["hasNotif"] = True
        p["notifX"] = math.cos(a) * kNotifDist
        p["notifY"] = math.sin(a) * kNotifDist
        p["notifR"] = r
        p["notifNotch"] = r + kNotifMargin

    elif state_id == "exclaim":
        p["sil"] = {"radii": list(kProfileHexagon), "rot": 0.0,
                    "cx": 0.0, "cy": kBarUprightCy, "sx": 1.0, "sy": 1.0}
        p["eyeAlpha"] = 0.0
        p["dots"].append({"x": -0.012, "y": 0.526, "r": 0.113, "opacity": 1.0,
                          "shape": "circle", "rot": 0.0, "hasDepth": False, "depth": 0.0})

    elif state_id == "sleep":
        cy = 0.11 + math.sin(t * (kTau / 0.6)) * 0.19
        p["sil"] = {"radii": [0.1585] * kProfileSamples, "rot": 0.0,
                    "cx": 0.0, "cy": cy, "sx": 1.0, "sy": 1.0}
        p["eyeAlpha"] = 0.0

    elif state_id == "egg":
        p["sil"] = {"radii": list(kProfileEgg), "rot": 0.0,
                    "cx": 0.0, "cy": 0.0, "sx": 1.0, "sy": 1.0}
        p["gaze"] = (19.97, 26.01, -17.1)
        p["split"] = 11.07
        p["eyes"] = [{"w": 0.164, "h": 0.385, "open": 1.0, "tilt": 0.0},
                     {"w": 0.164, "h": 0.385, "open": 1.0, "tilt": 0.0}]

    elif state_id == "hexagon":
        p["sil"] = {"radii": list(kProfileHexagon), "rot": 0.0,
                    "cx": 0.0, "cy": 0.0, "sx": 1.0, "sy": 1.0}
        p["gaze"] = (23.11, 24.42, -13.3)
        p["split"] = 13.37
        p["eyes"] = [{"w": 0.177, "h": 0.411, "open": 1.0, "tilt": 0.0},
                     {"w": 0.177, "h": 0.411, "open": 1.0, "tilt": 0.0}]

    elif state_id == "play":
        fade = clamp(t / 0.35) * clamp((2.2 - t) / 0.5)
        # spinning triangle profile
        tri_radii = list(kProfileTriangle)
        p["sil"] = {"radii": tri_radii, "rot": 0.0,
                    "cx": -kTriOrbit * math.sin(0.0), "cy": kTriOrbit * math.cos(0.0),
                    "sx": 1.0, "sy": 1.0}
        p["gaze"] = (12.0, -8.0, -6.0)
        p["split"] = 15.0
        p["eyes"] = [{"w": 0.18, "h": 0.34, "open": 1.0, "tilt": 0.0},
                     {"w": 0.18, "h": 0.34, "open": 1.0, "tilt": 0.0}]
        for i in range(4):
            seed = dict(SWOOSH_SEEDS[i])
            seed["cx"] = 0.45 - t * 0.42
            p["arcs"].append({"seed": seed, "t": t, "opacity": fade})

    elif state_id == "orbit":
        ramp = ease_in_out_cubic(clamp(t / 0.35))
        rot = -kTau * 1.25 * t * ramp
        back = ease_in_out_cubic(clamp((t - 1.6) / 0.9))
        # spinning triangle
        tri_radii = list(kProfileTriangle)
        tri_cx = -kTriOrbit * math.sin(rot)
        tri_cy = kTriOrbit * math.cos(rot)
        radii = []
        for i in range(kProfileSamples):
            radii.append(tri_radii[i] + (1.0 - tri_radii[i]) * back)
        p["sil"] = {"radii": radii, "rot": rot,
                    "cx": tri_cx * (1.0 - back), "cy": tri_cy * (1.0 - back),
                    "sx": 1.0, "sy": 1.0}
        fade = clamp(t / 0.8) * clamp((3.6 - t) / 0.9)
        p["gaze"] = (kRestGaze[0] + math.sin(t * 6.5) * 65.0 * (1.0 - back),
                     -4.0 + back * 32.0, -13.0)
        p["split"] = kEyeSplit
        p["eyes"] = [{"w": 0.18, "h": 0.34 + back * 0.07, "open": 1.0, "tilt": 0.0},
                     {"w": 0.18, "h": 0.34 + back * 0.07, "open": 1.0, "tilt": 0.0}]
        for i in range(6):
            seed = dict(RING_SEEDS[i])
            opac = fade * clamp((t - float(i) * 0.13) / 0.3)
            p["arcs"].append({"seed": seed, "t": t, "opacity": opac})

    elif state_id == "burst":
        collapse = 1.0 - 0.834 * ease_out_quint(clamp(t / 0.7))
        regrow = ease_out_quint(clamp((t - 1.7) / 0.7))
        r = collapse + (1.0 - collapse) * regrow
        p["sil"] = {"radii": [r] * kProfileSamples, "rot": 0.0,
                    "cx": 0.0, "cy": 0.0, "sx": 1.0, "sy": 1.0}
        p["eyeAlpha"] = clamp((t - 1.85) / 0.4)
        dots = particles(t)
        for d in dots:
            p["dots"].append(d)
        p["dotsBehind"] = True

    elif state_id == "comet":
        collapse = 1.0 - (1.0 - kCometDot) * ease_out_quint(clamp(t / 0.55))
        regrow = ease_out_quint(clamp((t - 1.85) / 0.6))
        r = collapse + (1.0 - collapse) * regrow
        cy = math.sin(clamp(t / 1.7) * kPi) * 0.035
        p["sil"] = {"radii": [r] * kProfileSamples, "rot": 0.0,
                    "cx": 0.0, "cy": cy, "sx": 1.0, "sy": 1.0}
        p["eyeAlpha"] = clamp((t - 2.0) / 0.35)
        fade = clamp((t - 0.15) / 0.25) * clamp((1.95 - t) / 0.3)
        for i in range(4):
            seed = dict(COMET_SEEDS[i])
            p["arcs"].append({"seed": seed, "t": t, "opacity": fade})

    elif state_id == "swirl":
        for i in range(3):
            opac = clamp((t - float(i) * 0.06) / 0.14) * clamp((1.22 - t) / 0.34)
            seed = dict(RING_SEEDS[i])
            p["arcs"].append({"seed": seed, "t": t, "opacity": opac})

    return p


def particles(t):
    out = []
    for seed in PARTICLE_SEEDS:
        u = t - seed["birth"]
        if u < 0.0 or u > 0.62:
            continue
        rho = seed["rho"] * (0.75 ** (u * 10.0))
        a = seed["angle"] + (u * 100.0 * kPi) / 180.0
        out.append({
            "x": math.cos(a) * rho,
            "y": math.sin(a) * rho,
            "r": 0.04 + 0.028 * clamp(u / 0.55),
            "opacity": clamp(u / 0.06) * clamp((0.62 - u) / 0.08),
            "shape": "circle", "rot": 0.0,
            "hasDepth": True, "depth": clamp(1.0 - rho / 0.8),
        })
    return out


# ---------------------------------------------------------------------------
# Bloub expression blending
# ---------------------------------------------------------------------------

def get_expression(expr_id):
    if isinstance(expr_id, str):
        # Accept both Bloub (French) names and English aliases.
        name = expr_id.lower()
        if name in EXPRESSION_ALIASES:
            name = EXPRESSION_ALIASES[name]
        expr_id = kExpressionNames.index(name)
    return kExpressions[expr_id]


def blend_expression(a, b, t):
    out = list(b)
    out[1] = (lerp(a[1][0], b[1][0], t), lerp(a[1][1], b[1][1], t), lerp(a[1][2], b[1][2], t))
    out[2] = lerp(a[2], b[2], t)
    eyes = []
    for i in range(2):
        ea = a[3][i]
        eb = b[3][i]
        eyes.append((lerp(ea[0], eb[0], t), lerp(ea[1], eb[1], t),
                     lerp(ea[2], eb[2], t), lerp(ea[3], eb[3], t)))
    out[3] = tuple(eyes)
    return tuple(out)


def blend_silhouette(a, b, t):
    radii = [lerp(a["radii"][i], b["radii"][i], t) for i in range(kProfileSamples)]
    d_rot = b["rot"] - a["rot"]
    while d_rot > kPi:
        d_rot -= kTau
    while d_rot < -kPi:
        d_rot += kTau
    rot = a["rot"] + d_rot * t
    return {
        "radii": radii, "rot": rot,
        "cx": lerp(a["cx"], b["cx"], t),
        "cy": lerp(a["cy"], b["cy"], t),
        "sx": lerp(a["sx"], b["sx"], t),
        "sy": lerp(a["sy"], b["sy"], t),
    }


def blend_pose(a, b, t):
    keep_a = 1.0 - t
    out = {}
    a_sil = a.get("sil", {"radii": [1.0] * kProfileSamples, "rot": 0.0,
                          "cx": 0.0, "cy": 0.0, "sx": 1.0, "sy": 1.0})
    b_sil = b.get("sil", {"radii": [1.0] * kProfileSamples, "rot": 0.0,
                          "cx": 0.0, "cy": 0.0, "sx": 1.0, "sy": 1.0})
    out["sil"] = blend_silhouette(a_sil, b_sil, t)
    out["offX"] = lerp(a["offX"], b["offX"], t)
    out["offY"] = lerp(a["offY"], b["offY"], t)
    out["gaze"] = (lerp(a["gaze"][0], b["gaze"][0], t),
                   lerp(a["gaze"][1], b["gaze"][1], t),
                   lerp(a["gaze"][2], b["gaze"][2], t))
    out["split"] = lerp(a["split"], b["split"], t)
    out["eyes"] = []
    for i in range(2):
        ea = a["eyes"][i]
        eb = b["eyes"][i]
        out["eyes"].append({
            "w": lerp(ea["w"], eb["w"], t),
            "h": lerp(ea["h"], eb["h"], t),
            "open": lerp(ea["open"], eb["open"], t),
            "tilt": lerp(ea["tilt"], eb["tilt"], t),
        })
    out["eyeAlpha"] = lerp(a["eyeAlpha"], b["eyeAlpha"], t)
    out["bodyAlpha"] = lerp(a["bodyAlpha"], b["bodyAlpha"], t)

    # dots cross-fade in opacity
    out["dots"] = []
    for d in a["dots"]:
        nd = dict(d)
        nd["opacity"] *= keep_a
        if nd["opacity"] > kFrameAlphaFilter and nd["r"] > kFrameDotRadiusFilter:
            out["dots"].append(nd)
    for d in b["dots"]:
        nd = dict(d)
        nd["opacity"] *= t
        if nd["opacity"] > kFrameAlphaFilter and nd["r"] > kFrameDotRadiusFilter:
            out["dots"].append(nd)

    # arcs cross-fade in opacity
    out["arcs"] = []
    for arc in a["arcs"]:
        na = dict(arc)
        na["opacity"] *= keep_a
        if na["opacity"] > kFrameAlphaFilter:
            out["arcs"].append(na)
    for arc in b["arcs"]:
        na = dict(arc)
        na["opacity"] *= t
        if na["opacity"] > kFrameAlphaFilter:
            out["arcs"].append(na)

    out["hasNotif"] = a["hasNotif"] if t < 0.5 else b["hasNotif"]
    if a["hasNotif"]:
        out["notifX"] = a["notifX"]; out["notifY"] = a["notifY"]
        out["notifR"] = a["notifR"]; out["notifNotch"] = a["notifNotch"]
    else:
        out["notifX"] = b["notifX"]; out["notifY"] = b["notifY"]
        out["notifR"] = b["notifR"]; out["notifNotch"] = b["notifNotch"]
    out["dotsBehind"] = a["dotsBehind"] if t < 0.5 else b["dotsBehind"]
    out["dotCount"] = len(out["dots"])
    out["arcCount"] = len(out["arcs"])
    return out


# ---------------------------------------------------------------------------
# Bloub arc rendering (ported from arcRender)
# ---------------------------------------------------------------------------

def arc_render(seed, t, scale, opacity):
    spin = seed["phase"] + t * seed["speed"] * kTau
    cu = math.cos(seed["tilt"])
    su = math.sin(seed["tilt"])
    kz = math.sqrt(clamp(1.0 - seed["k"] * seed["k"], 0.0, 1.0))
    span = seed["sweep"] * kTau
    n = 64  # kArcSamples
    points = []
    sides = []
    for i in range(n + 1):
        th = spin + (float(i) / float(n)) * span
        ct = math.cos(th)
        st = math.sin(th)
        x = seed["a"] * (ct * cu + st * (-su) * seed["k"]) + seed["cx"]
        y = seed["a"] * (ct * su + st * cu * seed["k"]) + seed["cy"]
        z = seed["a"] * st * kz
        points.append((r2(x * scale), r2(y * scale)))
        sides.append(1 if z < 0.0 else 0)
    return {"points": points, "sides": sides, "count": n + 1,
            "width": seed["width"] * scale, "opacity": opacity}


# ---------------------------------------------------------------------------
# Mirror pose (ported from mirrorPose)
# ---------------------------------------------------------------------------

def mirror_pose(pose):
    p = dict(pose)
    sil = dict(pose["sil"])
    radii = list(pose["sil"]["radii"])
    n = kProfileSamples
    mirrored_radii = [0.0] * n
    for i in range(n):
        src = (n // 2 - i + n) % n
        mirrored_radii[i] = radii[src]
    sil["radii"] = mirrored_radii
    sil["rot"] = -pose["sil"]["rot"]
    sil["cx"] = -pose["sil"]["cx"]
    p["sil"] = sil

    p["offX"] = -pose["offX"]
    p["gaze"] = (-pose["gaze"][0], pose["gaze"][1], -pose["gaze"][2])

    eyes = list(pose["eyes"])
    left = eyes[0]
    right = eyes[1]
    p["eyes"] = [
        dict(right, tilt=-right["tilt"]),
        dict(left,  tilt=-left["tilt"]),
    ]

    dots = []
    for d in pose["dots"]:
        nd = dict(d)
        nd["x"] = -d["x"]
        nd["rot"] = -d["rot"]
        dots.append(nd)
    p["dots"] = dots

    if pose["hasNotif"]:
        p["notifX"] = -pose["notifX"]
    else:
        p["notifX"] = 0.0

    arcs = []
    for arc in pose["arcs"]:
        na = dict(arc)
        seed = dict(arc["seed"])
        seed["tilt"] = -seed["tilt"]
        seed["speed"] = -seed["speed"]
        seed["phase"] = kPi - seed["phase"]
        seed["sweep"] = -seed["sweep"]
        seed["cx"] = -seed["cx"]
        na["seed"] = seed
        arcs.append(na)
    p["arcs"] = arcs
    return p


# ---------------------------------------------------------------------------
# Bloub BotEngine (ported from bloub_engine.*)
# ---------------------------------------------------------------------------

class BotEngine:
    def __init__(self, scale=70.0, initial="idle", initial_expression="neutre"):
        self.scale = scale
        self.cur = initial
        self.prev = initial
        self.mirror = False
        self.prev_mirror = False
        self.mirror_from_mix = 0.0
        self.has_prev = False
        self.has_depart_fige = False
        self.t_cur = 0.0
        self.t_prev = 0.0
        self.blink_at = -10.0
        self._blink_held = False
        self.blink_hold_at = -10.0
        self.lid_from = 1.0

        self.expr = initial_expression
        self.expr_prev = initial_expression
        self.has_expr_prev = False
        self.expr_at = -10.0

        self.look = {"yaw": 0.0, "pitch": 0.0, "mix": 0.0, "spin": 0.0, "wander": 1.0}
        self.look_prev = dict(self.look)
        self.look_at = -10.0
        self.look_morph = kLookMorph

    def state(self):
        return self.cur

    def expression(self):
        return self.expr

    def mirrored(self):
        return self.mirror

    def blink_held(self):
        return self._blink_held

    def set_state(self, state_id, now, mirror=False):
        if state_id == self.cur and mirror == self.mirror:
            return
        current_mix = self.mirror_mix_at(now)
        morph = self._state_morph(self.cur)
        en_plein_fondu = self.has_prev and (now - self.t_cur) < morph
        if en_plein_fondu:
            depart = self.pose_composee(now)
        else:
            depart = None
        self.prev = self.cur
        self.prev_mirror = self.mirror
        self.has_prev = True
        self.t_prev = self.t_cur
        self.cur = state_id
        self.mirror = mirror
        self.mirror_from_mix = current_mix
        self.t_cur = now
        if self._state_blink_in(state_id):
            self.blink_at = now

    def reset(self, state_id, now, mirror=False):
        self.cur = state_id
        self.mirror = mirror
        self.prev_mirror = mirror
        self.mirror_from_mix = 1.0 if mirror else 0.0
        self.has_prev = False
        self.has_depart_fige = False
        self.t_cur = now
        self.t_prev = now
        self.blink_at = -10.0
        self._blink_held = False
        self.blink_hold_at = -10.0
        self.lid_from = 1.0

    def set_expression(self, expr_id, now):
        if expr_id == self.expr:
            return
        self.expr_prev = self.expr
        self.has_expr_prev = True
        self.expr = expr_id
        self.expr_at = now

    def set_look(self, look, now, morph=kLookMorph):
        s = look["yaw"] + look["pitch"] + look["mix"] + look["spin"] + look["wander"]
        if not is_finite(s):
            return
        self.look_prev = self.look_at_time(now)
        self.look = dict(look)
        self.look_at = now
        self.look_morph = morph

    def clear_look(self, now, morph=kLookMorph):
        self.look_prev = self.look_at_time(now)
        self.look = {"yaw": 0.0, "pitch": 0.0, "mix": 0.0, "spin": 0.0, "wander": 1.0}
        self.look_at = now
        self.look_morph = morph

    def set_blink_hold(self, hold, now):
        if hold == self._blink_held:
            return
        current = self.blink_hold_overlay(now)
        self._blink_held = hold
        self.lid_from = current
        self.blink_hold_at = now

    # ---------- internals ----------

    def _state_def(self, state_id):
        if state_id in kStateNames:
            idx = kStateNames.index(state_id)
        else:
            idx = 0
        d = kStateDefs[idx]
        return {"name": d[0], "duration": d[1], "minDuration": d[2],
                "morph": d[3], "blinkIn": d[4], "baseBody": d[5], "baseFace": d[6]}

    def _state_morph(self, state_id):
        return self._state_def(state_id)["morph"]

    def _state_blink_in(self, state_id):
        return self._state_def(state_id)["blinkIn"]

    def mirror_mix_at(self, now):
        target = 1.0 if self.mirror else 0.0
        since = now - self.t_cur
        morph = self._state_morph(self.cur)
        if since >= morph:
            return target
        return lerp(self.mirror_from_mix, target, ease_out_quint(clamp(since / morph)))

    def blink_hold_overlay(self, now):
        target = 0.0 if self._blink_held else 1.0
        if self.lid_from == target:
            return target
        duration = (0.081 if self._blink_held else 0.099) * abs(target - self.lid_from)
        if duration <= 0.0:
            return target
        k = clamp((now - self.blink_hold_at) / duration)
        return lerp(self.lid_from, target, k)

    def expr_at_time(self, now):
        if not self.has_expr_prev:
            return get_expression(self.expr)
        k = (now - self.expr_at) / kShapeMorph
        if k >= 1.0:
            return get_expression(self.expr)
        t = ease_out_quint(clamp(k))
        return blend_expression(get_expression(self.expr_prev),
                                get_expression(self.expr), t)

    def look_at_time(self, now):
        k = (now - self.look_at) / self.look_morph
        if k >= 1.0:
            return dict(self.look)
        t = ease_out_quint(clamp(k))
        return {key: lerp(self.look_prev[key], self.look[key], t)
                for key in self.look}

    def origine(self, now, expr):
        if self.has_depart_fige:
            return self.depart_fige
        if not self.has_prev:
            return None
        return self.pose_for_state(self.prev, now - self.t_prev, expr, self.prev_mirror)

    def pose_for_state(self, state_id, t, expr, mirror):
        defn = self._state_def(state_id)
        pose = state_pose(state_id, t)
        if defn["baseFace"]:
            # gaze/split/eyes from expression tuple (id, gaze, split, eyes)
            ex = expr
            pose["gaze"] = ex[1]
            pose["split"] = ex[2]
            pose["eyes"] = [
                {"w": e[0], "h": e[1], "open": e[2], "tilt": e[3]} for e in ex[3]
            ]
        if mirror:
            pose = mirror_pose(pose)
        return pose

    def pose_composee(self, now):
        defn = self._state_def(self.cur)
        expr = self.expr_at_time(now)
        pose_cur = self.pose_for_state(self.cur, max(0.0, now - self.t_cur), expr, self.mirror)
        since = now - self.t_cur
        if since >= defn["morph"]:
            return pose_cur
        orig = self.origine(now, expr)
        if orig is None:
            return pose_cur
        ratio = ease_out_quint(clamp(since / defn["morph"]))
        ratio = max(ratio, 0.3)  # Minimum visible morph so transitions don't look frozen
        return blend_pose(orig, pose_cur, ratio)

    def sample(self, now):
        defn = self._state_def(self.cur)
        expr = self.expr_at_time(now)
        pose_cur = self.pose_for_state(self.cur, max(0.0, now - self.t_cur), expr, self.mirror)
        pose = pose_cur
        since = now - self.t_cur
        if since < defn["morph"]:
            orig = self.origine(now, expr)
            if orig is not None:
                ratio = ease_out_quint(clamp(since / defn["morph"]))
                ratio = max(ratio, 0.3)  # Minimum visible morph so transitions don't look frozen
                pose = blend_pose(orig, pose_cur, ratio)
        return self.build_frame(pose, now)

    def build_frame(self, pose, now):
        R = self.scale
        alive = pose["eyeAlpha"] > kFrameAlphaFilter
        look = self.look_at_time(now)
        life = liveliness(now, look["wander"] if alive else 0.0, alive)
        mirror_factor = self.mirror_mix_at(now)
        if mirror_factor > 0.0:
            sign = 1.0 - 2.0 * mirror_factor
            life["dYaw"] *= sign
            life["dRoll"] *= sign
            life["driftX"] *= sign

        gaze = (lerp(pose["gaze"][0], look["yaw"], look["mix"]) + life["dYaw"] - look["spin"],
                lerp(pose["gaze"][1], look["pitch"], look["mix"]) + life["dPitch"],
                pose["gaze"][2] + life["dRoll"])

        forced = clamp((now - self.blink_at) / 0.2)
        forced_lid = abs(forced * 2.0 - 1.0) if forced < 1.0 else 1.0
        lid = min(life["lid"], forced_lid)
        hold_overlay = self.blink_hold_overlay(now)
        if hold_overlay < lid:
            lid = hold_overlay

        off_x = pose["offX"] + life["driftX"]
        off_y = pose["offY"] + life["driftY"]

        # body
        psil = pose["sil"]
        cr = math.cos(psil["rot"])
        sr = math.sin(psil["rot"])
        pts = []
        scx = psil["cx"] + off_x
        scy = psil["cy"] + off_y
        ssy = psil["sy"] * life["breath"]
        for i in range(kProfileSamples):
            angle = (float(i) / float(kProfileSamples)) * kTau
            x = psil["radii"][i] * math.cos(angle)
            y = psil["radii"][i] * math.sin(angle)
            rx = x * cr - y * sr
            ry = x * sr + y * cr
            pts.append(((rx * psil["sx"] + scx) * R, (ry * ssy + scy) * R))

        tension = 1.0 / 6.0
        body_p = []
        body_c1 = []
        body_c2 = []
        n = kProfileSamples
        for i in range(n):
            p0 = pts[(i + n - 1) % n]
            p1 = pts[i]
            p2 = pts[(i + 1) % n]
            p3 = pts[(i + 2) % n]
            body_p.append((r2(p1[0]), r2(p1[1])))
            body_c1.append((r2(p1[0] + (p2[0] - p0[0]) * tension),
                            r2(p1[1] + (p2[1] - p0[1]) * tension)))
            body_c2.append((r2(p2[0] - (p3[0] - p1[0]) * tension),
                            r2(p2[1] - (p3[1] - p1[1]) * tension)))

        # eyes
        eye_poses_list = eye_poses(gaze, R, pose["split"])
        eyes = []
        eye_count = 0
        if pose["eyeAlpha"] > kFrameAlphaFilter:
            for i in range(2):
                e = eye_poses_list[i]
                if e["depth"] <= 0.02:
                    continue
                cfg = pose["eyes"][i]
                fit = radius_at_angle(psil["radii"], math.atan2(e["y"], e["x"]) - psil["rot"])
                phi = math.radians(cfg["tilt"])
                cp = math.cos(phi)
                sp = math.sin(phi)
                ax = e["a"] * cp + e["c"] * sp
                ay = e["b"] * cp + e["d"] * sp
                cx2 = -e["a"] * sp + e["c"] * cp
                cy2 = -e["b"] * sp + e["d"] * cp
                k = blink_scale(min(lid, cfg["open"]))
                eyes.append({
                    "a": r2(ax), "b": r2(ay * k), "c": r2(cx2), "d": r2(cy2 * k),
                    "e": r2(e["x"] * fit + (off_x * R)), "f": r2(e["y"] * fit + (off_y * R)),
                    "w": cfg["w"] * R, "h": cfg["h"] * R,
                    "alpha": pose["eyeAlpha"] * clamp(e["depth"] / 0.12),
                })
                eye_count += 1

        # dots
        dots = []
        for d in pose["dots"]:
            if not (d["opacity"] > kFrameAlphaFilter and d["r"] > kFrameDotRadiusFilter):
                continue
            nd = dict(d)
            nd["x"] = (d["x"] + off_x) * R
            nd["y"] = (d["y"] + off_y) * R
            nd["r"] = d["r"] * R
            dots.append(nd)

        # notif / notch
        has_notif = False
        notif_x = notif_y = notif_r = 0.0
        has_notch = False
        notch_x = notch_y = notch_r = 0.0
        if pose["hasNotif"]:
            n_fit = radius_at_angle(psil["radii"],
                                    math.atan2(pose["notifY"], pose["notifX"]) - psil["rot"])
            nx = (pose["notifX"] * n_fit + off_x) * R
            ny = (pose["notifY"] * n_fit + off_y) * R
            has_notif = True
            notif_x, notif_y = nx, ny
            notif_r = pose["notifR"] * R
            has_notch = True
            notch_x, notch_y = nx, ny
            notch_r = pose["notifNotch"] * R

        # arcs
        arcs = []
        for arc in pose["arcs"]:
            if arc["opacity"] > kFrameAlphaFilter:
                arcs.append(dict(arc))

        return {
            "bodyP": body_p, "bodyC1": body_c1, "bodyC2": body_c2,
            "bodyAlpha": pose["bodyAlpha"],
            "eyes": eyes, "eyeCount": eye_count,
            "dots": dots, "dotCount": len(dots), "dotsBehind": pose["dotsBehind"],
            "arcs": arcs, "arcCount": len(arcs),
            "hasNotif": has_notif, "notifX": notif_x, "notifY": notif_y,
            "notifR": notif_r, "hasNotch": has_notch,
            "notchX": notch_x, "notchY": notch_y, "notchR": notch_r,
        }


# ---------------------------------------------------------------------------
# Rasterizer (ported from bloub_raster.*)
# ---------------------------------------------------------------------------

BAYER8 = [
    [0, 32, 8, 40, 2, 34, 10, 42],
    [48, 16, 56, 24, 50, 18, 58, 26],
    [12, 44, 4, 36, 14, 46, 6, 38],
    [60, 28, 52, 20, 62, 30, 54, 22],
    [3, 35, 11, 43, 1, 33, 9, 41],
    [51, 19, 59, 27, 49, 17, 57, 25],
    [15, 47, 7, 39, 13, 45, 5, 37],
    [63, 31, 55, 23, 61, 29, 53, 21],
]


def _circle_coverage(cx, cy, r, px, py):
    """Area coverage of a circle over unit pixel centered at (px,py) via 16x16
    supersampling, matching the C++ rasterizer."""
    if r <= 0.0:
        return 0.0
    pixel_x = px - 0.5
    pixel_y = py - 0.5
    dx_min = pixel_x - cx
    dx_max = dx_min + 1.0
    dy_min = pixel_y - cy
    dy_max = dy_min + 1.0
    r2 = r * r
    if (dx_min * dx_min + dy_min * dy_min > r2 and
            dx_max * dx_max + dy_min * dy_min > r2 and
            dx_min * dx_min + dy_max * dy_max > r2 and
            dx_max * dx_max + dy_max * dy_max > r2):
        nx = max(min(cx, pixel_x + 1.0), pixel_x) - cx
        ny = max(min(cy, pixel_y + 1.0), pixel_y) - cy
        if nx * nx + ny * ny >= r2:
            return 0.0
    if (max(min(cx, pixel_x + 1.0), pixel_x) == cx and
            max(min(cy, pixel_y + 1.0), pixel_y) == cy):
        fx = dx_max if cx < pixel_x + 0.5 else dx_min
        fy = dy_max if cy < pixel_y + 0.5 else dy_min
        far = math.hypot(fx, fy)
        if far <= r:
            return 1.0

    n = 16
    inv_n = 1.0 / n
    hits = 0
    for sy in range(n):
        dy = pixel_y + (sy + 0.5) * inv_n - cy
        dy2 = dy * dy
        for sx in range(n):
            dx = pixel_x + (sx + 0.5) * inv_n - cx
            if dx * dx + dy2 <= r2:
                hits += 1
    return hits * (inv_n * inv_n)


def _polygon_coverage(pts, width, height):
    """Scanline polygon coverage, returns a width*height list of 0-255 coverage."""
    cover = [0.0] * (width * height)
    if len(pts) < 3:
        return cover

    # bounding box
    min_x = min(p[0] for p in pts)
    max_x = max(p[0] for p in pts)
    min_y = min(p[1] for p in pts)
    max_y = max(p[1] for p in pts)
    x0 = max(0, int(math.floor(min_x)))
    x1 = min(width - 1, int(math.ceil(max_x)) - 1)
    y0 = max(0, int(math.floor(min_y)))
    y1 = min(height - 1, int(math.ceil(max_y)) - 1)
    if x0 > x1 or y0 > y1:
        return cover

    # build edges
    edges = []
    m = len(pts)
    for i in range(m):
        ax, ay = pts[i]
        bx, by = pts[(i + 1) % m]
        if ay == by:
            continue
        if ay > by:
            ax, ay, bx, by = bx, by, ax, ay
        edges.append({"yMin": ay, "yMax": by, "x0": ax,
                      "dxdy": (bx - ax) / (by - ay)})
    if len(edges) < 2:
        return cover

    edges.sort(key=lambda e: e["yMin"])

    k_sub = 32
    inv_s = 1.0 / k_sub
    active = []
    next_edge = 0

    for y in range(y0, y1 + 1):
        row_cover = [0.0] * (x1 - x0 + 1)
        for s in range(k_sub):
            ys = float(y) + (s + 0.5) * inv_s
            while next_edge < len(edges) and edges[next_edge]["yMin"] <= ys:
                active.append(next_edge)
                next_edge += 1
            xs = []
            new_active = []
            for ei in active:
                e = edges[ei]
                if ys >= e["yMax"]:
                    continue
                new_active.append(ei)
                xs.append(e["x0"] + (ys - e["yMin"]) * e["dxdy"])
            active = new_active
            xs.sort()
            for k in range(0, len(xs) - 1, 2):
                xa = xs[k]
                xb = xs[k + 1]
                if xb <= x0 or xa >= x1 + 1:
                    continue
                if xa < x0:
                    xa = float(x0)
                if xb > x1 + 1:
                    xb = float(x1 + 1)
                if xb <= xa:
                    continue
                ix0 = max(x0, int(math.floor(xa)))
                ix1 = min(x1, int(math.ceil(xb)) - 1)
                for ix in range(ix0, ix1 + 1):
                    l = max(xa, float(ix))
                    r = min(xb, float(ix + 1))
                    if r > l:
                        row_cover[ix - x0] += (r - l) * inv_s

        row_offset = y * width
        for x in range(x0, x1 + 1):
            cov = row_cover[x - x0]
            if cov <= 0.0:
                continue
            if cov > 1.0:
                cov = 1.0
            cover[row_offset + x] = cov * 255.0
    return cover


def _composite_polygon(accum, pts, width, height, alpha, cx, cy):
    """Add white polygon coverage * alpha to accum."""
    if alpha <= 0.0:
        return
    cover = _polygon_coverage(pts, width, height)
    for i in range(width * height):
        c = cover[i]
        if c == 0:
            continue
        v = accum[i] + (255.0 - accum[i]) * alpha * (c / 255.0)
        accum[i] = max(0.0, min(255.0, v))


def _composite_circle(accum, cx, cy, r, width, height, alpha, off_cx, off_cy):
    if r <= 0.0 or alpha <= 0.0:
        return
    x0 = max(0, int(math.floor(cx - r - 1.0)))
    x1 = min(width - 1, int(math.ceil(cx + r + 1.0)) - 1)
    y0 = max(0, int(math.floor(cy - r - 1.0)))
    y1 = min(height - 1, int(math.ceil(cy + r + 1.0)) - 1)
    if x0 > x1 or y0 > y1:
        return
    for y in range(y0, y1 + 1):
        py = float(y) + 0.5
        row = y * width
        for x in range(x0, x1 + 1):
            px = float(x) + 0.5
            cov = _circle_coverage(off_cx + cx, off_cy + cy, r, px, py)
            if cov <= 0.0:
                continue
            idx = row + x
            v = accum[idx] + (255.0 - accum[idx]) * alpha * cov
            accum[idx] = max(0.0, min(255.0, v))


def _rasterize_arc_segment(accum, ax, ay, bx, by, half_width, width, height,
                           off_cx, off_cy, sub_mask):
    """Stroke a line segment with round caps into sub_mask (coverage 0-255 per
    4x4 sub-sample), matching the C++ arc rasterizer."""
    n = 4
    k_count = 16
    k_cell = 1.0 / n
    half_width2 = half_width * half_width
    full_dist = half_width - k_cell * 0.5
    full_dist2 = full_dist * full_dist if full_dist > 0.0 else 0.0
    zero_dist = half_width + k_cell * 0.5
    zero_dist2 = zero_dist * zero_dist
    k_slope = 1.0 / (zero_dist - full_dist) if zero_dist > full_dist else 0.0
    pad = half_width + 1.0

    vx = bx - ax
    vy = by - ay
    len2 = vx * vx + vy * vy
    inv_len2 = 1.0 / len2 if len2 > 1e-12 else 0.0

    min_x = min(ax, bx) - pad
    max_x = max(ax, bx) + pad
    min_y = min(ay, by) - pad
    max_y = max(ay, by) + pad

    x0 = max(0, int(math.floor(min_x)))
    x1 = min(width - 1, int(math.ceil(max_x)) - 1)
    y0 = max(0, int(math.floor(min_y)))
    y1 = min(height - 1, int(math.ceil(max_y)) - 1)
    if x0 > x1 or y0 > y1:
        return

    for y in range(y0, y1 + 1):
        cy = float(y) + 0.5
        for x in range(x0, x1 + 1):
            cx = float(x) + 0.5
            t = ((cx - ax) * vx + (cy - ay) * vy) * inv_len2
            t = max(0.0, min(1.0, t))
            cdx = cx - (ax + t * vx)
            cdy = cy - (ay + t * vy)
            center_d2 = cdx * cdx + cdy * cdy
            if center_d2 > zero_dist2 + 2.0 * zero_dist + 1.0:
                continue
            base = (y * width + x) * k_count
            si = 0
            for sy in range(n):
                py = cy + ((sy + 0.5) * k_cell - 0.5)
                for sx in range(n):
                    px = cx + ((sx + 0.5) * k_cell - 0.5)
                    st = ((px - ax) * vx + (py - ay) * vy) * inv_len2
                    st = max(0.0, min(1.0, st))
                    dx = px - (ax + st * vx)
                    dy = py - (ay + st * vy)
                    dist2 = dx * dx + dy * dy
                    if dist2 >= zero_dist2:
                        continue
                    if dist2 <= full_dist2:
                        q = 255
                    else:
                        dist = math.sqrt(dist2)
                        cov = (zero_dist - dist) * k_slope
                        q = int(clamp(cov) * 255.0 + 0.5)
                    if q > sub_mask[base + si]:
                        sub_mask[base + si] = q
                    si += 1


def _composite_arc_mask(accum, sub_mask, bbox, width, height, opacity, off_cx, off_cy):
    k_count = 16
    inv_total = 1.0 / (255.0 * k_count)
    x0, y0, x1, y1 = bbox
    for y in range(y0, y1 + 1):
        row = y * width
        base = ((row + x0) * k_count)
        for x in range(x0, x1 + 1):
            total = 0
            for i in range(k_count):
                total += sub_mask[base + i]
            if total == 0:
                base += k_count
                continue
            cov = total * inv_total
            idx = row + x
            v = accum[idx] + (255.0 - accum[idx]) * opacity * cov
            accum[idx] = max(0.0, min(255.0, v))
            base += k_count


def _arc_bbox(points, sides, wanted_side, half_width, width, height):
    min_x = float("inf")
    min_y = float("inf")
    max_x = float("-inf")
    max_y = float("-inf")
    any_ = False
    for i in range(len(points)):
        if sides[i] != wanted_side:
            continue
        sx, sy = points[i]
        if sx < min_x: min_x = sx
        if sx > max_x: max_x = sx
        if sy < min_y: min_y = sy
        if sy > max_y: max_y = sy
        any_ = True
    if not any_:
        return None
    pad = half_width + 0.75
    bx0 = max(0, int(math.floor(min_x - pad)))
    by0 = max(0, int(math.floor(min_y - pad)))
    bx1 = min(width - 1, int(math.ceil(max_x + pad)) - 1)
    by1 = min(height - 1, int(math.ceil(max_y + pad)) - 1)
    if bx0 > bx1 or by0 > by1:
        return None
    return (bx0, by0, bx1, by1)


# ---------------------------------------------------------------------------
# BloubRenderer - turns a BotFrame into a 1-bit PIL image
# ---------------------------------------------------------------------------

class BloubRenderer:
    def __init__(self, width=320, height=172, scale=70.0):
        self.width = width
        self.height = height
        self.scale = scale
        self.cx = width * 0.5
        self.cy = height * 0.5

    def render(self, frame):
        accum = [0.0] * (self.width * self.height)
        sub_mask = [0] * (self.width * self.height * 16)

        # 1. Back arcs (side=1)
        for arc in frame["arcs"]:
            if arc["opacity"] <= 0.0:
                continue
            render = arc_render(arc["seed"], arc["t"], self.scale, arc["opacity"])
            if render["opacity"] <= 0.0:
                continue
            half_w = render["width"] * 0.5
            # back = side 1
            bbox = _arc_bbox(render["points"], render["sides"], 1, half_w,
                             self.width, self.height)
            if bbox:
                # clear sub_mask in bbox
                for y in range(bbox[1], bbox[3] + 1):
                    base = ((y * self.width + bbox[0]) * 16)
                    for i in range((bbox[2] - bbox[0] + 1) * 16):
                        sub_mask[base + i] = 0
                # stroke segments
                pts = render["points"]
                sides = render["sides"]
                i = 0
                while i < render["count"]:
                    if sides[i] != 1:
                        i += 1
                        continue
                    j = i + 1
                    while j < render["count"] and sides[j] == 1:
                        j += 1
                    if j - i >= 2:
                        ax, ay = pts[i]
                        for k in range(i + 1, j):
                            bx, by = pts[k]
                            _rasterize_arc_segment(accum, ax, ay, bx, by, half_w,
                                                   self.width, self.height,
                                                   self.cx, self.cy, sub_mask)
                            ax, ay = bx, by
                    i = j
                _composite_arc_mask(accum, sub_mask, bbox, self.width, self.height,
                                    render["opacity"], self.cx, self.cy)

        # 2. dotsBehind
        if frame["dotsBehind"]:
            for d in frame["dots"]:
                if d["opacity"] <= 0.0:
                    continue
                depth = 1.0
                if d["hasDepth"]:
                    depth = math.floor(d["depth"] * 255.0 + 0.5) / 255.0
                alpha = min(1.0, d["opacity"]) * depth
                if alpha <= 0.0:
                    continue
                _composite_circle(accum, d["x"], d["y"], d["r"],
                                  self.width, self.height, alpha,
                                  self.cx, self.cy)

        # 3. Body: black backing + white ink masked by silhouette minus eyes/notch
        body_alpha = min(1.0, max(0.0, frame["bodyAlpha"]))
        if body_alpha > 0.0:
            # Build body polygon points (screen space)
            body_pts = [(self.cx + p[0], self.cy + p[1]) for p in frame["bodyP"]]
            # coverage of body silhouette
            body_cover = _polygon_coverage(body_pts, self.width, self.height)

            # black backing: acc *= (1 - B * g)
            for i in range(self.width * self.height):
                b = body_cover[i] / 255.0
                if b <= 0.0:
                    continue
                acc = accum[i]
                out = acc * (1.0 - b * body_alpha)
                accum[i] = max(0.0, min(255.0, out))

            # carve eyes out of mask
            mask = list(body_cover)  # copy
            for eye in frame["eyes"]:
                eye_alpha = min(1.0, max(0.0, eye["alpha"]))
                if eye_alpha <= 0.0:
                    continue
                # build eye capsule polygon
                eye_pts = self._eye_polygon(eye)
                if len(eye_pts) < 3:
                    continue
                eye_cover = _polygon_coverage(eye_pts, self.width, self.height)
                for i in range(self.width * self.height):
                    if mask[i] == 0:
                        continue
                    cov = eye_cover[i] / 255.0
                    if cov <= 0.0:
                        continue
                    v = mask[i] * (1.0 - cov * eye_alpha)
                    mask[i] = max(0.0, min(255.0, v))

            # notch
            if frame["hasNotch"] and frame["notchR"] > 0.0:
                ncx = self.cx + frame["notchX"]
                ncy = self.cy + frame["notchY"]
                nr = frame["notchR"]
                for y in range(self.height):
                    py = float(y) + 0.5
                    row = y * self.width
                    for x in range(self.width):
                        if mask[row + x] == 0:
                            continue
                        px = float(x) + 0.5
                        cov = _circle_coverage(ncx, ncy, nr, px, py)
                        if cov <= 0.0:
                            continue
                        v = mask[row + x] * (1.0 - cov)
                        mask[row + x] = max(0.0, min(255.0, v))

            # add white ink
            for i in range(self.width * self.height):
                ink = mask[i]
                if ink == 0:
                    continue
                idx = i
                v = accum[idx] + ink * body_alpha
                accum[idx] = max(0.0, min(255.0, v))

        # 4. Front dots
        if not frame["dotsBehind"]:
            for d in frame["dots"]:
                if d["opacity"] <= 0.0:
                    continue
                depth = 1.0
                if d["hasDepth"]:
                    depth = math.floor(d["depth"] * 255.0 + 0.5) / 255.0
                alpha = min(1.0, d["opacity"]) * depth
                if alpha <= 0.0:
                    continue
                _composite_circle(accum, d["x"], d["y"], d["r"],
                                  self.width, self.height, alpha,
                                  self.cx, self.cy)

        # 5. Notification pastille
        if frame["hasNotif"] and frame["notifR"] > 0.0:
            _composite_circle(accum, self.cx + frame["notifX"],
                              self.cy + frame["notifY"], frame["notifR"],
                              self.width, self.height, 1.0, self.cx, self.cy)

        # 6. Front arcs (side=0)
        for arc in frame["arcs"]:
            if arc["opacity"] <= 0.0:
                continue
            render = arc_render(arc["seed"], arc["t"], self.scale, arc["opacity"])
            if render["opacity"] <= 0.0:
                continue
            half_w = render["width"] * 0.5
            bbox = _arc_bbox(render["points"], render["sides"], 0, half_w,
                             self.width, self.height)
            if bbox:
                for y in range(bbox[1], bbox[3] + 1):
                    base = ((y * self.width + bbox[0]) * 16)
                    for i in range((bbox[2] - bbox[0] + 1) * 16):
                        sub_mask[base + i] = 0
                pts = render["points"]
                sides = render["sides"]
                i = 0
                while i < render["count"]:
                    if sides[i] != 0:
                        i += 1
                        continue
                    j = i + 1
                    while j < render["count"] and sides[j] == 0:
                        j += 1
                    if j - i >= 2:
                        ax, ay = pts[i]
                        for k in range(i + 1, j):
                            bx, by = pts[k]
                            _rasterize_arc_segment(accum, ax, ay, bx, by, half_w,
                                                   self.width, self.height,
                                                   self.cx, self.cy, sub_mask)
                            ax, ay = bx, by
                    i = j
                _composite_arc_mask(accum, sub_mask, bbox, self.width, self.height,
                                    render["opacity"], self.cx, self.cy)

        # 7. Bayer dither -> 1-bit
        img = Image.new("1", (self.width, self.height), 0)
        pixels = img.load()
        for y in range(self.height):
            row = y * self.width
            for x in range(self.width):
                v = accum[row + x]
                threshold = BAYER8[y & 7][x & 7]
                if v * 64 > 255 * threshold + 127:
                    pixels[x, y] = 1
        return img

    def _eye_polygon(self, eye):
        hw = eye["w"] * 0.5
        hh = eye["h"] * 0.5
        if hw <= 1e-4 or hh <= 1e-4:
            return []
        a, b = eye["a"], eye["b"]
        c, d = eye["c"], eye["d"]
        tx = self.cx + eye["e"]
        ty = self.cy + eye["f"]
        steps = 24
        pts = []
        if hh >= hw:
            r = hw
            core = hh - hw
            for i in range(steps + 1):
                theta = math.pi * i / steps
                u = r * math.cos(theta)
                v = core + r * math.sin(theta)
                pts.append((tx + a * u + c * v, ty + b * u + d * v))
            for i in range(steps + 1):
                theta = math.pi + math.pi * i / steps
                u = r * math.cos(theta)
                v = -core + r * math.sin(theta)
                pts.append((tx + a * u + c * v, ty + b * u + d * v))
        else:
            r = hh
            core = hw - hh
            for i in range(steps + 1):
                theta = -0.5 * math.pi + math.pi * i / steps
                u = core + r * math.cos(theta)
                v = r * math.sin(theta)
                pts.append((tx + a * u + c * v, ty + b * u + d * v))
            for i in range(steps + 1):
                theta = 0.5 * math.pi + math.pi * i / steps
                u = -core + r * math.cos(theta)
                v = r * math.sin(theta)
                pts.append((tx + a * u + c * v, ty + b * u + d * v))
        return pts


# ---------------------------------------------------------------------------
# FaceAnimation wrapper (legacy API matching firmware)
# ---------------------------------------------------------------------------

class FaceAnimation:
    def __init__(self, renderer):
        self.renderer = renderer
        self.engine = BotEngine(scale=FACE_CIRCLE_R)
        self.legacy_state = "IDLE"
        self.using_legacy = True
        self.look_active = False
        self.auto_return_pending = False
        self.auto_return_start = 0.0
        self.auto_return_duration = 0.0
        self._cycle_enabled = False
        self.cycle_index = 0
        self.cycle_start = time.time()
        self._start_time = time.time()
        self.depart_fige = None
        self._last_state = None
        self._last_expr = None
        self._demo_enabled = False
        self._demo_index = 0
        self._demo_start = 0.0
        self._demo_states = ["idle", "thinking", "wink", "wide", "alert", "notify",
                             "exclaim", "sleep", "egg", "hexagon", "play", "orbit",
                             "burst", "comet", "swirl"]
        self._demo_expressions = ["neutre", "attentif", "surpris", "excite",
                                  "heureux", "hilare", "colere", "triste",
                                  "effraye", "mefiant", "confus", "curieux",
                                  "fier", "timide", "blase", "somnolent"]

        # SimpleFace pre-rendered player
        self.simple_face = SimpleFacePlayer()
        self.use_simple_face = True

        self.simple_face = SimpleFacePlayer()

        # Legacy mapping (matches firmware/face_animation.cpp)
        self._legacy_map = {
            "IDLE":        ("idle",        "neutre",    False, False),
            "BLINK":       ("idle",        None,        False, True),
            "WINK_LEFT":   ("wink",        None,        True,  False),
            "WINK_RIGHT":  ("wink",        None,        False, False),
            "DIZZY":       ("orbit",       None,        False, False),
            "LOOK_LEFT":   ("idle",        None,        False, False),
            "LOOK_RIGHT":  ("idle",        None,        False, False),
            "LOOK_UP":     ("idle",        None,        False, False),
            "LOOK_DOWN":   ("idle",        None,        False, False),
            "LISTENING":   ("idle",        "attentif",  False, False),
            "THINKING":    ("thinking",    None,        False, False),
            "SPEAKING":    ("idle",        "heureux",   False, False),
            "ERROR":       ("alert",       None,        False, False),
        }

        # Bloub cycle (from firmware)
        self._cycle = [
            ("idle",     2.4), ("thinking", 2.6), ("wink",     1.6),
            ("wide",     1.8), ("alert",    2.4), ("notify",   2.2),
            ("exclaim",  2.0), ("sleep",    2.4), ("egg",      1.8),
            ("hexagon",  1.6), ("play",     2.0), ("orbit",    3.4),
            ("burst",    2.6), ("comet",    2.4),
        ]
        self._cycle_total = sum(d for _, d in self._cycle)

    def set_state(self, state_name):
        """Legacy Project-Buddy state name."""
        if self.use_simple_face:
            self.simple_face.set_state(state_name)
            return

        now = time.time() - self._start_time
        if state_name in self._legacy_map:
            bloub_state, expr, mirror, hold_blink = self._legacy_map[state_name]
        else:
            bloub_state = state_name.lower()
            expr = None
            mirror = False
            hold_blink = False

        if expr is not None:
            self.engine.set_expression(expr, now)

        # look handling
        if state_name in ("LOOK_LEFT", "LOOK_RIGHT", "LOOK_UP", "LOOK_DOWN"):
            if state_name == "LOOK_LEFT":
                yaw, pitch = -32.0, 28.62
            elif state_name == "LOOK_RIGHT":
                yaw, pitch = 56.0, 28.62
            elif state_name == "LOOK_UP":
                yaw, pitch = 28.49, 44.0
            else:
                yaw, pitch = 28.49, 4.0
            self.engine.set_look({"yaw": yaw, "pitch": pitch, "mix": 1.0,
                                  "spin": 0.0, "wander": 0.0}, now)
            self.look_active = True
        else:
            if self.look_active:
                self.engine.clear_look(now)
                self.look_active = False

        self.engine.set_state(bloub_state, now, mirror)
        self.engine.set_blink_hold(hold_blink, now)

        self.legacy_state = state_name
        self.using_legacy = True
        self._cycle_enabled = False
        self.auto_return_pending = False
        self.auto_return_start = 0.0
        self.auto_return_duration = 0.0
        if state_name in ("WINK_LEFT", "WINK_RIGHT"):
            self.auto_return_pending = True
            self.auto_return_start = now
            self.auto_return_duration = 1.6
        elif state_name == "DIZZY":
            self.auto_return_pending = True
            self.auto_return_start = now
            self.auto_return_duration = 3.4

    def set_bloub_state(self, state_id, mirror=False):
        now = time.time() - self._start_time
        if self.look_active:
            self.engine.clear_look(now)
            self.look_active = False
        self.engine.set_state(state_id, now, mirror)
        self.engine.set_blink_hold(False, now)
        self.auto_return_pending = False
        self._cycle_enabled = False
        self.using_legacy = False
        self.use_simple_face = False

    def set_expression(self, expr_name):
        if self.use_simple_face:
            self.simple_face.set_expression(expr_name)
            return
        now = time.time() - self._start_time
        self.engine.set_expression(expr_name, now)

    def set_blink_hold(self, hold, now):
        if self.use_simple_face:
            self.simple_face.set_blink_hold(hold, now)
            return
        if not self.engine:
            return
        self.engine.set_blink_hold(hold, now)

    def set_look(self, yaw, pitch, mix, now):
        if self.use_simple_face:
            self.simple_face.set_look(yaw, pitch, mix, now)
            return
        if not self.engine:
            return
        self.engine.set_look({"yaw": yaw, "pitch": pitch, "mix": mix,
                              "spin": 0.0, "wander": 0.0}, now)

    def clear_look(self, now):
        if self.use_simple_face:
            self.simple_face.clear_look(now)
            return
        if not self.engine:
            return
        self.engine.clear_look(now)

    def set_cycle_enabled(self, enabled):
        if enabled == self._cycle_enabled:
            return
        self._cycle_enabled = enabled
        if enabled:
            self.cycle_index = 0
            self.cycle_start = time.time() - self._start_time
            state_name, _ = self._cycle[0]
            self.set_bloub_state(state_name, False)

    def advance_cycle(self, now):
        if not self._cycle_enabled:
            return
        wrapped = (now - self.cycle_start) % self._cycle_total
        acc = 0.0
        for index, (state_name, duration) in enumerate(self._cycle):
            if wrapped < acc + duration:
                if index != self.cycle_index:
                    self.cycle_index = index
                    self.cycle_start = now - (wrapped - acc)
                    self.set_bloub_state(state_name, False)
                return
            acc += duration

    def update(self):
        now = time.time() - self._start_time
        if self.use_simple_face:
            self.simple_face.update(now)
            return self.simple_face.render()
        if self._cycle_enabled:
            self.advance_cycle(now)
        elif self.auto_return_pending and (now - self.auto_return_start) >= self.auto_return_duration:
            self.set_state("IDLE")
        elif self._demo_enabled:
            self.advance_demo(now)
        return self.render()

    def render(self):
        if self.use_simple_face:
            return self.simple_face.render()
        now = time.time() - self._start_time
        frame = self.engine.sample(now)
        return self.renderer.render(frame)

    def current_state_name(self):
        if self.using_legacy:
            return self.legacy_state
        return self.engine.state()

    def blink_held(self):
        return self.engine.blink_held()

    def cycle_enabled(self):
        return self._cycle_enabled

    # ------------------------------------------------------------------
    # Morph / transition tracking (for smooth emotion/state animations)
    # ------------------------------------------------------------------

    def morph_state_progress(self, now=None):
        """Return morph progress (0.0-1.0) for the current state transition,
        or None if no morph is active."""
        if not self.engine:
            return None
        defn = self.engine._state_def(self.engine.cur)
        since = now - self.engine.t_cur if now is not None else \
            (time.time() - self._start_time) - self.engine.t_cur
        if since < defn["morph"]:
            return since / defn["morph"]
        return None

    def morph_expr_progress(self, now=None):
        """Return morph progress (0.0-1.0) for the current expression transition,
        or None if no morph is active."""
        if not self.engine or not self.engine.has_expr_prev:
            return None
        if now is None:
            now = time.time() - self._start_time
        k = (now - self.engine.expr_at) / kShapeMorph
        if k < 1.0:
            return k
        return None

    def is_morphing(self, now=None):
        """True if either a state or expression morph is active."""
        return (self.morph_state_progress(now) is not None or
                self.morph_expr_progress(now) is not None)

    # ------------------------------------------------------------------
    # Auto-demo mode: cycle through expressions/states to showcase morphs
    # ------------------------------------------------------------------

    def set_demo_enabled(self, enabled):
        """Enable/disable the auto-demo that cycles through expressions
        and states to showcase Bloub's smooth morph animations."""
        if enabled == self._demo_enabled:
            return
        self._demo_enabled = enabled
        if enabled:
            self._demo_index = 0
            self._demo_start = time.time() - self._start_time
            self._demo_next_at = self._demo_start + 2.0  # first demo after 2s

    def advance_demo(self, now):
        """Advance the auto-demo if enabled. Cycles through expressions
        and states every ~2 seconds, showcasing smooth morphs."""
        if not self._demo_enabled:
            return
        if now < self._demo_next_at:
            return
        # Cycle: expressions first, then states
        if self._demo_index < len(self._demo_expressions):
            expr = self._demo_expressions[self._demo_index]
            self.set_expression(expr)
            self._demo_index += 1
        elif self._demo_index < len(self._demo_expressions) + len(self._demo_states):
            st = self._demo_states[self._demo_index - len(self._demo_expressions)]
            self.set_bloub_state(st, False)
            self._demo_index += 1
        else:
            # Loop back to start
            self._demo_index = 0
            expr = self._demo_expressions[0]
            self.set_expression(expr)
            self._demo_index = 1
        self._demo_next_at = now + 2.0

    # ------------------------------------------------------------------


# ---------------------------------------------------------------------------
# SimpleFacePlayer - renders pre-rendered monochrome frames from .bin files
# ---------------------------------------------------------------------------

class SimpleFacePlayer:
    """Renders pre-rendered monochrome frames from face_assets/.

    Each frame is 320x172 1-bit Bayer-dithered packed as 6,880 bytes.
    Frames are stored as face_assets/<expression>/frame_NNN.bin.
    """

    # Map legacy state names to expression directory names
    LEGACY_TO_EXPR = {
        "IDLE": "idle",
        "BLINK": "idle",
        "WINK_LEFT": "idle",
        "WINK_RIGHT": "idle",
        "DIZZY": "orbit",        # no orbit frames yet -> idle fallback
        "LOOK_LEFT": "idle",
        "LOOK_RIGHT": "idle",
        "LOOK_UP": "idle",
        "LOOK_DOWN": "idle",
        "LISTENING": "attentif",
        "THINKING": "curieux",    # closest to thinking
        "SPEAKING": "heureux",
        "ERROR": "colere",
    }

    def __init__(self, width=SCREEN_WIDTH, height=SCREEN_HEIGHT):
        self.width = width
        self.height = height
        self.frame_bytes = (width * height) // 8  # 55,040 bytes

        self.frame_count = 0
        self.current_frame = 0
        self.current_expr = None
        self.frame_buffer = None

        # Blink state
        self.blink_held = False
        self.blink_lid = 1.0
        self.blink_hold_lid = 1.0
        self.blink_hold_at = -10.0
        self.blink_phase = -10.0
        self.blink_interval = 3.0

        # Idle gaze drift
        self.gaze_from_yaw = 0.0
        self.gaze_from_pitch = 0.0
        self.gaze_to_yaw = 0.0
        self.gaze_to_pitch = 0.0
        self.gaze_start = 0.0
        self.gaze_interval = 3.0

        # Auto-return timers
        self.auto_return_pending = False
        self.auto_return_start_sec = 0.0
        self.auto_return_duration_sec = 0.0

        # Eye geometry
        self.eye_w = 0.186
        self.eye_h = 0.412
        self.eye_tilt_l = 0.0
        self.eye_tilt_r = 0.0

        # Frame timing
        self.frame_period_ms = 1000.0 / TARGET_FPS
        self.last_frame_ms = 0.0

        self.face_cx = SCREEN_WIDTH / 2.0   # 160
        self.face_cy = SCREEN_HEIGHT / 2.0  # 86
        self.face_radius = FACE_CIRCLE_R     # 70

        self._start_time = time.time()

        # Look target
        self.look_yaw = 0.0
        self.look_pitch = 0.0
        self.look_mix = 0.0
        self.look_active = False
        self.look_from_yaw = 0.0
        self.look_from_pitch = 0.0
        self.look_at = -10.0
        self.look_morph = 0.24

    def begin(self):
        """Load first frame (idle/neutre)."""
        self.set_state("IDLE")

    def update(self, now):
        """Advance blink/gaze/auto-return timers and advance frame if due."""
        self._update_blink(now)
        self._update_gaze(now)

        changed = False
        if self.frame_count > 0:
            if now - self.last_frame_ms >= self.frame_period_ms:
                self.last_frame_ms = now
                self.current_frame = (self.current_frame + 1) % self.frame_count
                changed = True
        return changed

    def render(self):
        """Return current frame as PIL Image (mode '1')."""
        if not self.frame_buffer:
            return Image.new("1", (self.width, self.height), 0)
        return Image.frombytes("1", (self.width, self.height),
                               self.frame_buffer)

    def set_state(self, state_name):
        """Change state - loads new expression frames."""
        now = time.time() - self._start_time

        # Map legacy state name to expression directory
        expr_name = self.LEGACY_TO_EXPR.get(state_name, "neutre")
        self.load_state(expr_name)

        self.m_legacy_state = state_name
        self.m_look_active = False
        self.m_autoReturnPending = False
        self.auto_return_start_sec = 0.0
        self.auto_return_duration_sec = 0.0

        if state_name in ("WINK_LEFT", "WINK_RIGHT"):
            self.auto_return_pending = True
            self.auto_return_start_sec = now
            self.auto_return_duration_sec = 1.6
        elif state_name == "DIZZY":
            self.auto_return_pending = True
            self.auto_return_start_sec = now
            self.auto_return_duration_sec = 3.4

    def set_expression(self, expr_name):
        """Change expression."""
        self.load_state(expr_name)

    def set_blink_hold(self, hold, now):
        """Hold eyes closed (or release)."""
        if hold == self.blink_held:
            return
        self.blink_held = hold
        self.blink_hold_lid = self.blink_lid
        self.blink_hold_at = now

    def set_look(self, yaw, pitch, mix, now):
        """Apply absolute look target."""
        self.look_yaw = yaw
        self.look_pitch = pitch
        self.look_active = True
        self.look_from_yaw = self.look_yaw
        self.look_from_pitch = self.look_pitch
        self.look_at = now

    def clear_look(self, now):
        self.look_active = False

    # ------------------------------------------------------------------
    # Internal helpers
    # ------------------------------------------------------------------

    def load_state(self, expr_name):
        """Load frames for a given expression directory."""
        if self.current_expr == expr_name:
            return  # already loaded

        self.current_expr = expr_name
        self.current_frame = 0
        self.frame_buffer = None

        expr_dir = os.path.join(FACE_ASSETS_DIR, expr_name)
        # Count frames
        frame_count = 0
        while True:
            path = os.path.join(expr_dir, f"frame_{frame_count:03d}.bin")
            if os.path.exists(path):
                frame_count += 1
            else:
                break

        self.frame_count = frame_count
        if frame_count > 0:
            self.load_frame(0)

    def load_frame(self, index):
        """Load a specific frame from disk into self.frame_buffer."""
        if self.frame_count == 0:
            return
        index = index % self.frame_count
        self.current_frame = index

        path = os.path.join(FACE_ASSETS_DIR, self.current_expr,
                            f"frame_{index:03d}.bin")
        try:
            with open(path, "rb") as f:
                data = f.read(self.frame_bytes)
        except FileNotFoundError:
            return

        self.frame_buffer = data

    def _update_blink(self, now):
        """Blink animation logic."""
        if self.blink_held:
            target = 0.0
            if self.blink_hold_lid != target:
                duration = 0.081 * abs(target - self.blink_hold_lid)
                if duration > 0.0:
                    k = clamp((now - self.blink_hold_at) / duration,
                              0.0, 1.0)
                    self.blink_lid = (self.blink_hold_lid +
                                      (target - self.blink_hold_lid) * k)
            return

        # Natural blink schedule: deterministic, starts at 1.4 s
        for start in BLINK_SCHEDULE:
            if now < start:
                break
            k = (now - start) / 0.18
            if 0.0 <= k <= 1.0:
                if k < 0.45:
                    self.blink_lid = 1.0 - k / 0.45
                else:
                    self.blink_lid = (k - 0.45) / 0.55
                return
        self.blink_lid = 1.0

    def _update_gaze(self, now):
        """Blend look target with gaze drift."""
        target_yaw = self.look_yaw
        target_pitch = self.look_pitch

        if not self.look_active:
            elapsed = now - self.gaze_start
            if elapsed >= self.gaze_interval:
                self.gaze_start = now
                self.gaze_from_yaw = self.gaze_to_yaw
                self.gaze_from_pitch = self.gaze_to_pitch
                self.gaze_to_yaw = (random.random() * 200 - 100) * 0.1  # -10..10 deg
                self.gaze_to_pitch = (random.random() * 100 - 50) * 0.1  # -5..5 deg
                self.gaze_interval = 3.0 + random.random() * 200 * 0.01  # 3-5 s

            elapsed_ratio = (now - self.gaze_start) / self.gaze_interval
            eased = ease_out_quint(clamp(elapsed_ratio, 0.0, 1.0))
            target_yaw = (self.gaze_from_yaw +
                          (self.gaze_to_yaw - self.gaze_from_yaw) * eased)
            target_pitch = (self.gaze_from_pitch +
                            (self.gaze_to_pitch - self.gaze_from_pitch) *
                            eased)
        else:
            elapsed = now - self.look_at
            k = clamp(elapsed / self.lookMorph, 0.0, 1.0)
            eased = easeOutQuint(k)
            target_yaw = (self.look_from_yaw +
                          (self.look_yaw - self.look_from_yaw) * eased)
            target_pitch = (self.look_from_pitch +
                            (self.look_pitch - self.look_from_pitch) * eased)

        self.eye_tilt_l = target_yaw * 0.5   # tilt follows gaze
        self.eye_tilt_r = -target_yaw * 0.5   # opposite tilt

    def update_expression_geometry(self):
        """Map expression ID to eye geometry."""
        w, h = 0.186, 0.412  # default neutre
        if self.current_expr == "neutre":
            w, h = 0.186, 0.412
        elif self.current_expr == "attentif":
            w, h = 0.210, 0.440
        elif self.current_expr == "surpris":
            w, h = 0.450, 0.470
        elif self.current_expr == "excite":
            w, h = 0.400, 0.560
        elif self.current_expr == "heureux":
            w, h = 0.270, 0.170
        elif self.current_expr == "hilare":
            w, h = 0.340, 0.130
        elif self.current_expr == "colere":
            w, h = 0.340, 0.150
        elif self.current_expr == "triste":
            w, h = 0.220, 0.400
        elif self.current_expr == "effraye":
            w, h = 0.400, 0.600
        elif self.current_expr == "mefiant":
            w, h = 0.210, 0.400
        elif self.current_expr == "confus":
            w, h = 0.200, 0.440
        elif self.current_expr == "curieux":
            w, h = 0.240, 0.460
        elif self.current_expr == "fier":
            w, h = 0.300, 0.150
        elif self.current_expr == "timide":
            w, h = 0.170, 0.300
        elif self.current_expr == "blase":
            w, h = 0.300, 0.120
        elif self.current_expr == "somnolent":
            w, h = 0.200, 0.420
        self.eye_w, self.eye_h = w, h

# ---------------------------------------------------------------------------
# tkinter UI
# ---------------------------------------------------------------------------


class RobotSimulation:
    def __init__(self, root):
        self.root = root
        self.root.title("Pocket AI Companion - Bloub Circle (Pixel-Accurate)")
        self.root.configure(bg=COLOR_BLACK)

        self.renderer = BloubRenderer(SCREEN_WIDTH, SCREEN_HEIGHT, FACE_CIRCLE_R)
        self.face = FaceAnimation(self.renderer)

        # Title
        tk.Label(root, text="Bloub Circle Face - Pixel-Accurate Simulation",
                 bg=COLOR_BLACK, fg=COLOR_WHITE,
                 font=("Arial", 12, "bold")).pack(pady=8)

        # Canvas
        self.canvas = tk.Canvas(root, width=SCREEN_WIDTH * SCALE,
                                height=SCREEN_HEIGHT * SCALE,
                                bg=COLOR_BLACK, highlightthickness=0)
        self.canvas.pack(pady=8)
        self.canvas.bind("<Button-1>", self._on_touch)
        self._canvas_image_id = None

        # Status
        self.status_label = tk.Label(root, text="State: IDLE",
                                     bg=COLOR_BLACK, fg=COLOR_WHITE,
                                     font=("Arial", 10))
        self.status_label.pack(pady=4)

        # Instructions
        tk.Label(root, text="Pure monochrome  |  Bloub Circle face  |  Smooth morphs  |  320x172  |  Type HELP for commands",
                 bg=COLOR_BLACK, fg=COLOR_WHITE, font=("Arial", 9)).pack(pady=2)

        # Command entry
        cmd_frame = tk.Frame(root, bg=COLOR_BLACK)
        cmd_frame.pack(pady=6)
        tk.Label(cmd_frame, text="Command:", bg=COLOR_BLACK,
                 fg=COLOR_WHITE, font=("Arial", 9)).pack(side=tk.LEFT, padx=2)
        self.cmd_entry = tk.Entry(cmd_frame, width=26, font=("Consolas", 9))
        self.cmd_entry.pack(side=tk.LEFT, padx=2)
        self.cmd_entry.bind("<Return>", self._on_command)

        # Buttons
        btn_frame = tk.Frame(root, bg=COLOR_BLACK)
        btn_frame.pack(pady=8)

        for label, state in [
            ("IDLE", "IDLE"), ("BLINK", "BLINK"),
            ("WINK L", "WINK_LEFT"), ("WINK R", "WINK_RIGHT"),
            ("DIZZY", "DIZZY"),
        ]:
            tk.Button(btn_frame, text=label, bg=COLOR_WHITE, fg=COLOR_BLACK,
                      command=lambda s=state: self._set_state(s), width=8).pack(side=tk.LEFT, padx=2)

        for label, state in [
            ("LOOK L", "LOOK_LEFT"), ("LOOK R", "LOOK_RIGHT"),
            ("LOOK U", "LOOK_UP"), ("LOOK D", "LOOK_DOWN"),
            ("LISTEN", "LISTENING"), ("THINK", "THINKING"),
            ("SPEAK", "SPEAKING"), ("ERROR", "ERROR"),
        ]:
            tk.Button(btn_frame, text=label, bg=COLOR_WHITE, fg=COLOR_BLACK,
                      command=lambda s=state: self._set_state(s), width=8).pack(side=tk.LEFT, padx=2)

        # Bloub states
        bloub_frame = tk.Frame(root, bg=COLOR_BLACK)
        bloub_frame.pack(pady=6)
        tk.Label(bloub_frame, text="Bloub states:", bg=COLOR_BLACK,
                 fg=COLOR_WHITE, font=("Arial", 9)).pack(side=tk.LEFT, padx=2)
        for st in kStateNames:
            tk.Button(bloub_frame, text=st, bg=COLOR_WHITE, fg=COLOR_BLACK,
                      command=lambda s=st: self._set_bloub_state(s), width=7).pack(side=tk.LEFT, padx=1)

        # Cycle
        cycle_frame = tk.Frame(root, bg=COLOR_BLACK)
        cycle_frame.pack(pady=6)
        tk.Label(cycle_frame, text="Cycle:", bg=COLOR_BLACK,
                 fg=COLOR_WHITE, font=("Arial", 9)).pack(side=tk.LEFT, padx=2)
        tk.Button(cycle_frame, text="CYCLE ON", bg=COLOR_WHITE, fg=COLOR_BLACK,
                  command=lambda: self.face.set_cycle_enabled(True), width=8).pack(side=tk.LEFT, padx=2)
        tk.Button(cycle_frame, text="CYCLE OFF", bg=COLOR_WHITE, fg=COLOR_BLACK,
                  command=lambda: self.face.set_cycle_enabled(False), width=8).pack(side=tk.LEFT, padx=2)

        # Demo (auto morph showcase)
        demo_frame = tk.Frame(root, bg=COLOR_BLACK)
        demo_frame.pack(pady=6)
        tk.Label(demo_frame, text="Demo:", bg=COLOR_BLACK,
                 fg=COLOR_WHITE, font=("Arial", 9)).pack(side=tk.LEFT, padx=2)
        tk.Button(demo_frame, text="DEMO ON", bg=COLOR_WHITE, fg=COLOR_BLACK,
                  command=lambda: self.face.set_demo_enabled(True), width=8).pack(side=tk.LEFT, padx=2)
        tk.Button(demo_frame, text="DEMO OFF", bg=COLOR_WHITE, fg=COLOR_BLACK,
                  command=lambda: self.face.set_demo_enabled(False), width=8).pack(side=tk.LEFT, padx=2)

        # Expressions
        expr_frame = tk.Frame(root, bg=COLOR_BLACK)
        expr_frame.pack(pady=6)
        tk.Label(expr_frame, text="Expressions:", bg=COLOR_BLACK,
                 fg=COLOR_WHITE, font=("Arial", 9)).pack(side=tk.LEFT, padx=2)
        for english, bloub in sorted(EXPRESSION_ALIASES.items()):
            tk.Button(expr_frame, text=english, bg=COLOR_WHITE, fg=COLOR_BLACK,
                      command=lambda e=bloub: self._set_expression(e), width=8).pack(side=tk.LEFT, padx=1)

        self.photo = None
        self._animate()

    # -- command handlers --

    def _set_state(self, state):
        self.face.set_state(state)
        img = self.face.render()
        self._draw_image(img)
        self.status_label.config(text=f"State: {state}")

    def _set_bloub_state(self, state):
        self.face.set_bloub_state(state, False)
        img = self.face.render()
        self._draw_image(img)
        self.status_label.config(text=f"Bloub: {state}")

    def _set_expression(self, expr):
        self.face.set_expression(expr)
        img = self.face.render()
        self._draw_image(img)
        self.status_label.config(text=f"Expr: {expr}")

    def _on_command(self, event):
        cmd = self.cmd_entry.get().strip()
        self.cmd_entry.delete(0, tk.END)
        if not cmd:
            return
        parts = cmd.split()
        first = parts[0].upper()
        rest = parts[1:] if len(parts) > 1 else []

        if first in ("HELP", "?"):
            print("[CMD] IDLE BLINK WINK_LEFT WINK_RIGHT DIZZY")
            print("[CMD]   LOOK_LEFT LOOK_RIGHT LOOK_UP LOOK_DOWN")
            print("[CMD]   LISTENING THINKING SPEAKING ERROR")
            print("[CMD]   Bloub:", ", ".join(kStateNames))
            print("[CMD]   Expr:", ", ".join(kExpressionNames),
                  "(" + ", ".join(sorted(EXPRESSION_ALIASES.keys())) + ")")
            print("[CMD]   STATE <name> | EXPR <name> | CYCLE ON|OFF | DEMO ON|OFF | HELP | STATUS")
            return
        if first == "STATUS":
            print(f"[STATUS] state={self.face.current_state_name()}")
            print(f"[STATUS] blinkHeld={self.face.blink_held()} cycle={self.face.cycle_enabled()} demo={self.face._demo_enabled}")
            sp = self.face.morph_state_progress()
            ep = self.face.morph_expr_progress()
            if sp is not None:
                print(f"[STATUS] stateMorph={sp*100:.1f}%")
            if ep is not None:
                print(f"[STATUS] exprMorph={ep*100:.1f}%")
            return
        if first == "CYCLE":
            if not rest:
                print("[CMD] ERR: CYCLE ON|OFF")
                return
            if rest[0].upper() == "ON":
                self.face.set_cycle_enabled(True)
            elif rest[0].upper() == "OFF":
                self.face.set_cycle_enabled(False)
            else:
                print("[CMD] ERR: use CYCLE ON or CYCLE OFF")
            return
        if first == "DEMO":
            if not rest:
                print("[CMD] ERR: DEMO ON|OFF")
                return
            if rest[0].upper() == "ON":
                self.face.set_demo_enabled(True)
            elif rest[0].upper() == "OFF":
                self.face.set_demo_enabled(False)
            else:
                print("[CMD] ERR: use DEMO ON or DEMO OFF")
            return
        if first in ("STATE", "SET"):
            if not rest:
                print("[CMD] ERR: missing name")
                return
            self._set_state(rest[0].upper())
            return
        if first in ("EXPR", "EXPRESSION"):
            if not rest:
                print("[CMD] ERR: missing expression")
                return
            self._set_expression(rest[0].lower())
            return
        name_up = first.upper()
        if name_up in self.face._legacy_map:
            self._set_state(name_up)
            return
        if first.lower() in kStateNames:
            self._set_bloub_state(first.lower())
            return
        expr_name = first.lower()
        if expr_name in EXPRESSION_ALIASES:
            expr_name = EXPRESSION_ALIASES[expr_name]
        if expr_name in kExpressionNames:
            self._set_expression(expr_name)
            return
        print(f"[CMD] ERR: unknown: {cmd}")

    def _on_touch(self, event):
        sx = event.x // SCALE
        sy = event.y // SCALE
        print(f"[TOUCH] ({sx}, {sy})")

    def _animate(self):
        img = self.face.update()
        if img is not None:
            self._draw_image(img)

        # Build status line with morph progress and blink state
        state_name = self.face.current_state_name()
        parts = [f"State: {state_name}"]
        if self.face.is_morphing():
            sp = self.face.morph_state_progress()
            ep = self.face.morph_expr_progress()
            prog = max(p for p in (sp, ep) if p is not None)
            parts.append(f"morphing {prog*100:.0f}%")
        if self.face.blink_held():
            parts.append("blinkHELD")
        if self.face.cycle_enabled():
            parts.append("CYCLE")
        if self.face._demo_enabled:
            parts.append("DEMO")
        self.status_label.config(text=" | ".join(parts))
        self.root.after(16, self._animate)

    def _draw_image(self, img):
        # upscale for display
        big = img.resize((SCREEN_WIDTH * SCALE, SCREEN_HEIGHT * SCALE),
                         Image.Resampling.NEAREST)
        # convert "1" mode to RGB for PhotoImage
        rgb = big.convert("RGB")
        self.photo = ImageTk.PhotoImage(rgb)
        if self._canvas_image_id is None:
            self._canvas_image_id = self.canvas.create_image(
                0, 0, image=self.photo, anchor=tk.NW)
        else:
            self.canvas.itemconfig(self._canvas_image_id, image=self.photo)


def main():
    root = tk.Tk()
    RobotSimulation(root)
    root.mainloop()


if __name__ == "__main__":
    main()
