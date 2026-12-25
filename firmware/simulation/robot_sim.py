#!/usr/bin/env python3
"""
Pocket-Sized AI Companion Robot - Laptop Simulation
====================================================
Simulates the Waveshare ESP32-S3-Touch-LCD-1.47 display on your laptop.
Shows a 320x172 pixel rectangle (scaled up) with the white-circle face:
- One big upright white circle face on black, bleeding evenly off the top &
  bottom edges
- Two identical upright black pill eyes cut out of the white circle (straight,
  level, symmetric) that blink, wink, and go dizzy; eyes look around when idle
- Pure black (#000000) and white (#FFFFFF) only
- Never smiles
- Landscape orientation (320 wide x 172 tall)

Requirements: Python 3 with tkinter (built-in, no installation needed)

Run: python robot_sim.py
"""

import tkinter as tk
import time
import random
import math

# Screen dimensions (matching Waveshare ESP32-S3-Touch-LCD-1.47, landscape)
SCREEN_WIDTH = 320
SCREEN_HEIGHT = 172

# Scale factor for laptop display (makes it visible on screen)
SCALE = 3

# Monochrome colors (pure black and white only)
COLOR_BLACK = "#000000"
COLOR_WHITE = "#FFFFFF"

# Face geometry (logical 320x172 pixels)
# White circle face on black with two identical upright black pill eyes cut
# out of it: straight, level, and symmetric about the center.
FACE_CENTER_X = SCREEN_WIDTH // 2      # 160
FACE_CENTER_Y = SCREEN_HEIGHT // 2     # 86
FACE_CIRCLE_R = 98                     # > half height: bleeds off top & bottom
# Eye-to-face proportions taken from the Grok Bot white-circle app icon:
#   height 76  ~= 0.78 R  (icon eyes: 0.77-0.79 R)
#   width  30  ~= 0.31 R  (icon eyes: 0.25-0.36 R)
#   spacing 64 ~= 0.65 R  (icon eye centers: 0.65 R apart)
EYE_SEP = 64                           # center-to-center distance
EYE_THICKNESS = 30                     # fully open width
EYE_LENGTH = 76                        # fully open height
EYE_CLOSED_HEIGHT = 5                  # lid fully closed: thin horizontal bar

# Animation timing (ms)
BLINK_DURATION_MS = 170
BLINK_INTERVAL_MIN_MS = 1800
BLINK_INTERVAL_MAX_MS = 6000
WINK_DURATION_MS = 1100
DIZZY_DURATION_MS = 3000
LOOK_INTERVAL_MS = 3000
TRANSITION_MS = 260  # expression switch duration


def smoothstep(t):
    """Smoothstep interpolation: t*t*(3-2t)"""
    t = max(0.0, min(1.0, t))
    return t * t * (3.0 - 2.0 * t)


def lerp(a, b, t):
    """Linear interpolation between a and b."""
    return a + (b - a) * t


def lerp_pose(a, b, t):
    """Interpolate an eye pose (cx, cy, w, h, lid) between two expressions."""
    return (
        int(round(lerp(a[0], b[0], t))),
        int(round(lerp(a[1], b[1], t))),
        int(round(lerp(a[2], b[2], t))),
        int(round(lerp(a[3], b[3], t))),
        lerp(a[4], b[4], t),
    )


def draw_pill(canvas, cx, cy, w, h, fill=COLOR_BLACK):
    """Draw an upright pill: straight sides with semicircular caps.

    tkinter lines with round caps are already pills, so a single round-capped
    line along the pill's longer axis is enough:
    - Tall pill (h >= w): vertical line of diameter w
    - Flat pill (h < w): horizontal line of diameter h (closed / squint eye)

    Args:
        canvas: tkinter Canvas to draw on
        cx, cy: Center of the pill
        w, h: Full width and height of the pill
        fill: Fill color
    """
    if h >= w:
        half = (h - w) / 2.0          # center -> cap center, vertical
        x0, y0 = cx, cy - half
        x1, y1 = cx, cy + half
        width = max(1, int(round(w)))
    else:
        half = (w - h) / 2.0          # center -> cap center, horizontal
        x0, y0 = cx - half, cy
        x1, y1 = cx + half, cy
        width = max(1, int(round(h)))
    canvas.create_line(
        x0, y0, x1, y1,
        fill=fill, width=width, capstyle=tk.ROUND
    )


class RobotFace:
    """Simulates the white-circle face on the laptop screen.

    One big upright white circle face (bleeding evenly off the top & bottom
    of the screen) with two identical upright black pill eyes cut out of it:
    - They blink (single and double), wink, go dizzy
    - Eyes look around when idle
    - Pure black and white only. Never smiles.
    """

    def __init__(self, canvas):
        self.canvas = canvas
        self.state = "IDLE"  # IDLE, BLINK, WINK_LEFT, WINK_RIGHT, DIZZY,
                             # LOOK_LEFT, LOOK_RIGHT, LOOK_UP, LOOK_DOWN,
                             # LISTENING, THINKING, SPEAKING, ERROR

        # Blink state
        self.eye_open = True
        self.blink_phase = 0          # ms into current blink cycle
        self.blink_double = False     # whether this is a double-blink
        self.last_blink = time.time() * 1000
        self.blink_interval = random.uniform(BLINK_INTERVAL_MIN_MS, BLINK_INTERVAL_MAX_MS)

        # Look state
        self.eye_offset_x = 0
        self.eye_offset_y = 0
        self.last_look = time.time() * 1000
        self.look_interval = LOOK_INTERVAL_MS

        # Wink state
        self.wink_start = 0
        self.wink_side = 0  # 0 = left, 1 = right

        # Dizzy state
        self.dizzy_start = 0

        # Expression-switch transition: poses to morph FROM and what was
        # actually drawn on the last frame. A pose is
        # (cx, cy, width, height, lid) in scaled canvas pixels.
        self.drawn_l = self._rest_pose("L")
        self.drawn_r = self._rest_pose("R")
        self.from_l = self.drawn_l
        self.from_r = self.drawn_r
        self.transition_start = 0.0
        self.transition_active = False
        self.from_listen_amt = 0.0
        self.from_speak_amt = 0.0
        self.drawn_listen_amt = 0.0
        self.drawn_speak_amt = 0.0

    @staticmethod
    def _rest_pose(side, dx=0, dy=0, lid=0.0):
        """Resting pose of one eye ('L' or 'R'), shifted by (dx, dy) logical px.

        Both eyes are identical and level; 'L' sits left of center, 'R' right.
        """
        sign = -1 if side == "L" else 1
        return (
            (FACE_CENTER_X + sign * EYE_SEP // 2 + dx) * SCALE,
            (FACE_CENTER_Y + dy) * SCALE,
            EYE_THICKNESS * SCALE,
            EYE_LENGTH * SCALE,
            lid,
        )

    def set_state(self, state):
        """Change the face animation state (morphs from the current pose)."""
        now = time.time() * 1000
        changed = state != self.state
        self.state = state
        if state in ("WINK_LEFT", "WINK_RIGHT"):
            self.wink_start = now
            self.wink_side = 0 if state == "WINK_LEFT" else 1
        elif state == "DIZZY":
            self.dizzy_start = now

        # Snapshot what is on screen so the new expression morphs out of
        # the old one instead of cutting to it
        if changed:
            self.from_l = self.drawn_l
            self.from_r = self.drawn_r
            self.from_listen_amt = self.drawn_listen_amt
            self.from_speak_amt = self.drawn_speak_amt
            self.transition_start = now
            self.transition_active = True
        print(f"[FACE] State changed to: {state}")

    def _random_blink_interval(self):
        return random.uniform(BLINK_INTERVAL_MIN_MS, BLINK_INTERVAL_MAX_MS)

    def _blink_lid(self, now):
        """Compute blink lid value (0 = fully open, 1 = fully closed)."""
        if self.blink_phase <= 0:
            return 0.0
        elapsed = now - self.blink_phase
        if elapsed >= BLINK_DURATION_MS:
            return 0.0
        # Close fast (40%), open slower (60%)
        if elapsed < BLINK_DURATION_MS * 0.4:
            t = elapsed / (BLINK_DURATION_MS * 0.4)
            return smoothstep(t)
        else:
            t = (elapsed - BLINK_DURATION_MS * 0.4) / (BLINK_DURATION_MS * 0.6)
            return 1.0 - smoothstep(t)

    def _wink_lid(self, now):
        """Compute wink lid value for the winking eye."""
        elapsed = now - self.wink_start
        if elapsed >= WINK_DURATION_MS:
            return 0.0
        if elapsed < WINK_DURATION_MS * 0.4:
            t = elapsed / (WINK_DURATION_MS * 0.4)
            return smoothstep(t)
        else:
            t = (elapsed - WINK_DURATION_MS * 0.4) / (WINK_DURATION_MS * 0.6)
            return 1.0 - smoothstep(t)

    def _dizzy_offset(self, now):
        """Compute spinning offset for dizzy eyes."""
        elapsed = now - self.dizzy_start
        angle = elapsed * 0.013  # radians per ms
        spin_r = 6
        return math.cos(angle) * spin_r, math.sin(angle) * spin_r

    def update(self):
        """Update animation state (blinking, eye movement, winking, dizzy)."""
        now = time.time() * 1000

        # ---- Expire one-shot states (the transition animates the change) ----
        if self.state in ("WINK_LEFT", "WINK_RIGHT"):
            if now - self.wink_start >= WINK_DURATION_MS:
                self.set_state("IDLE")
        elif self.state == "DIZZY":
            if now - self.dizzy_start >= DIZZY_DURATION_MS:
                self.set_state("IDLE")

        # ---- Blink logic (IDLE state only) ----
        if self.state == "IDLE":
            if now - self.last_blink >= self.blink_interval:
                self.blink_double = random.random() < 0.22  # ~22% double-blink
                self.blink_phase = now
                self.last_blink = now
                self.blink_interval = self._random_blink_interval()
            # Handle double-blink: if double and first blink done, start second
            if self.blink_double and now - self.blink_phase >= BLINK_DURATION_MS + 80:
                self.blink_double = False
                self.blink_phase = now

        # ---- Idle look-around ----
        if self.state == "IDLE":
            if now - self.last_look >= self.look_interval:
                self.last_look = now
                self.eye_offset_x = random.randint(-8, 8)
                self.eye_offset_y = random.randint(-4, 4)
                self.look_interval = LOOK_INTERVAL_MS + random.randint(-1000, 1000)
        elif self.state not in ("LOOK_LEFT", "LOOK_RIGHT", "LOOK_UP", "LOOK_DOWN"):
            self.eye_offset_x = 0
            self.eye_offset_y = 0

        self.render()

    def _draw_eye(self, cx, cy, w, h, lid):
        """Draw one upright black pill eye on the white face circle.

        Args:
            cx, cy: Center of the eye (canvas px)
            w: Width of the pill
            h: Open height of the pill
            lid: Lid amount 0.0 (open) to 1.0 (closed as a thin horizontal bar)
        """
        lid = max(0.0, min(1.0, lid))
        closed = EYE_CLOSED_HEIGHT * SCALE
        height = max(closed, h * (1.0 - lid) + closed * lid)
        draw_pill(self.canvas, cx, cy, float(w), height, fill=COLOR_BLACK)

    def _compute_target(self, now):
        """Target eye poses for the current expression (no drawing).

        Returns (left_pose, right_pose), each pose is
        (cx, cy, width, height, lid) in scaled canvas pixels.
        """
        off_x = self.eye_offset_x
        off_y = self.eye_offset_y

        def left(dx=0, dy=0, lid=0.0):
            return self._rest_pose("L", dx, dy, lid)

        def right(dx=0, dy=0, lid=0.0):
            return self._rest_pose("R", dx, dy, lid)

        if self.state == "IDLE":
            lid = self._blink_lid(now)
            return (left(off_x, off_y, lid), right(off_x, off_y, lid))

        if self.state == "BLINK":
            # Both eyes fully closed (lid 1.0 draws as a thin horizontal bar)
            return (left(lid=1.0), right(lid=1.0))

        if self.state == "WINK_LEFT":
            return (left(lid=self._wink_lid(now)), right())

        if self.state == "WINK_RIGHT":
            return (left(), right(lid=self._wink_lid(now)))

        if self.state == "DIZZY":
            # Eyes orbit in opposite directions around their resting spots
            elapsed = now - self.dizzy_start
            angle = elapsed * 0.013  # radians per ms
            spin_r = 8 * SCALE
            ldx = math.cos(angle) * spin_r
            ldy = math.sin(angle) * spin_r
            rdx = math.cos(angle + math.pi) * spin_r
            rdy = math.sin(angle + math.pi) * spin_r
            squash = 0.85 + 0.15 * math.sin(elapsed * 0.005)
            length = EYE_LENGTH * SCALE * squash
            return (
                (left()[0] + ldx, left()[1] + ldy, left()[2], length, 0.0),
                (right()[0] + rdx, right()[1] + rdy, right()[2], length, 0.0),
            )

        if self.state == "LOOK_LEFT":
            return (left(dx=-10), right(dx=-10))

        if self.state == "LOOK_RIGHT":
            return (left(dx=10), right(dx=10))

        if self.state == "LOOK_UP":
            return (left(dy=-6), right(dy=-6))

        if self.state == "LOOK_DOWN":
            return (left(dy=6), right(dy=6))

        # LISTENING / THINKING / SPEAKING: fully open, focused forward
        # ERROR: eyes narrowed into short horizontal slits (lid ~0.8)
        lid = 0.8 if self.state == "ERROR" else 0.0
        return (left(lid=lid), right(lid=lid))

    def render(self):
        """Draw the face, morphing from the previous expression.

        Pure black background -> one big upright white circle face (bleeding
        evenly off the top & bottom) -> two black upright pill eyes cut out of
        it -> black audio indicators in the white chin area.
        Every expression switch eases position, size and lid over
        TRANSITION_MS, and the indicators grow/shrink with it.
        """
        now = time.time() * 1000
        target_l, target_r = self._compute_target(now)

        # Transition progress: 0 at the moment of the switch, 1 when settled
        t = 1.0
        if self.transition_active:
            elapsed = now - self.transition_start
            if elapsed >= TRANSITION_MS:
                self.transition_active = False
                t = 1.0
            else:
                t = smoothstep(elapsed / TRANSITION_MS)

        # Morph between the previous expression and the new one
        left = lerp_pose(self.from_l, target_l, t)
        right = lerp_pose(self.from_r, target_r, t)

        # Decorations grow in (and shrink out) on the same progress curve
        listen_amt = t if self.state == "LISTENING" else 0.0
        listen_amt = max(listen_amt, self.from_listen_amt * (1.0 - t))
        speak_amt = t if self.state == "SPEAKING" else 0.0
        speak_amt = max(speak_amt, self.from_speak_amt * (1.0 - t))

        self.canvas.delete("all")

        # Fill background with pure black
        self.canvas.create_rectangle(
            0, 0, SCREEN_WIDTH * SCALE, SCREEN_HEIGHT * SCALE,
            fill=COLOR_BLACK, outline=COLOR_BLACK
        )

        # Big upright white face circle (extends past the top & bottom of the
        # screen evenly; tkinter clips it to the canvas)
        cx = FACE_CENTER_X * SCALE
        cy = FACE_CENTER_Y * SCALE
        r = FACE_CIRCLE_R * SCALE
        self.canvas.create_oval(
            cx - r, cy - r, cx + r, cy + r,
            fill=COLOR_WHITE, outline=COLOR_WHITE
        )

        # Black upright pill eyes cut out of the white circle
        self._draw_eye(left[0], left[1], left[2], left[3], left[4])
        self._draw_eye(right[0], right[1], right[2], right[3], right[4])
        if listen_amt > 0.0:
            self._draw_listening_bars(listen_amt)
        if speak_amt > 0.0:
            self._draw_speaking_wave(speak_amt)

        # Remember what is on screen for the next expression switch
        self.drawn_l, self.drawn_r = left, right
        self.drawn_listen_amt, self.drawn_speak_amt = listen_amt, speak_amt

    def _draw_listening_bars(self, amount):
        """Two short black bars growing downward in the white chin area."""
        bar_len = int(8 * SCALE * amount)
        if bar_len < 1:
            return
        y0 = (FACE_CENTER_Y + 50) * SCALE
        x = FACE_CENTER_X * SCALE
        for dx in (-14, 14):
            self.canvas.create_line(
                x + dx * SCALE, y0,
                x + dx * SCALE, y0 + bar_len,
                fill=COLOR_BLACK, width=4 * SCALE, capstyle=tk.ROUND
            )

    def _draw_speaking_wave(self, amount):
        """Small black equalizer ticks in the white chin area (straight bars,
        never a smile or a mouth curve)."""
        offsets = (-12, -6, 0, 6, 12)
        heights = (6, 8, 10, 8, 6)
        y0 = (FACE_CENTER_Y + 50) * SCALE
        x = FACE_CENTER_X * SCALE
        for dx, bh in zip(offsets, heights):
            bar_len = int(bh * SCALE * amount)
            if bar_len < 1:
                continue
            self.canvas.create_line(
                x + dx * SCALE, y0,
                x + dx * SCALE, y0 + bar_len,
                fill=COLOR_BLACK, width=4 * SCALE, capstyle=tk.ROUND
            )


class RobotSimulation:
    """Main simulation window."""

    def __init__(self, root):
        self.root = root
        self.root.title("Pocket AI Companion - Laptop Simulation")
        self.root.configure(bg=COLOR_BLACK)

        # Title label
        self.title_label = tk.Label(
            root,
            text="Pocket-Sized AI Companion Robot - Screen Simulation",
            bg=COLOR_BLACK,
            fg=COLOR_WHITE,
            font=("Arial", 12, "bold")
        )
        self.title_label.pack(pady=10)

        # Canvas for the simulated screen
        canvas_width = SCREEN_WIDTH * SCALE
        canvas_height = SCREEN_HEIGHT * SCALE
        self.canvas = tk.Canvas(
            root,
            width=canvas_width,
            height=canvas_height,
            bg=COLOR_BLACK,
            highlightthickness=2,
            highlightbackground=COLOR_WHITE
        )
        self.canvas.pack(pady=10)

        # Bind mouse click as touch input
        self.canvas.bind("<Button-1>", self._on_touch)

        # Status label
        self.status_label = tk.Label(
            root,
            text="State: IDLE | Touch the screen to simulate input",
            bg=COLOR_BLACK,
            fg=COLOR_WHITE,
            font=("Arial", 10)
        )
        self.status_label.pack(pady=5)

        # Instructions
        self.instructions = tk.Label(
            root,
            text="Pure black and white only  |  Never smiles  |  White circle + black pill eyes  |  Landscape 320x172",
            bg=COLOR_BLACK,
            fg=COLOR_WHITE,
            font=("Arial", 9)
        )
        self.instructions.pack(pady=5)

        # State control buttons
        self.button_frame = tk.Frame(root, bg=COLOR_BLACK)
        self.button_frame.pack(pady=10)

        self.btn_idle = tk.Button(
            self.button_frame, text="IDLE", bg=COLOR_WHITE, fg=COLOR_BLACK,
            command=lambda: self._set_state("IDLE"), width=8
        )
        self.btn_idle.pack(side=tk.LEFT, padx=2)

        self.btn_blink = tk.Button(
            self.button_frame, text="BLINK", bg=COLOR_WHITE, fg=COLOR_BLACK,
            command=lambda: self._set_state("BLINK"), width=8
        )
        self.btn_blink.pack(side=tk.LEFT, padx=2)

        self.btn_wink_l = tk.Button(
            self.button_frame, text="WINK L", bg=COLOR_WHITE, fg=COLOR_BLACK,
            command=lambda: self._set_state("WINK_LEFT"), width=8
        )
        self.btn_wink_l.pack(side=tk.LEFT, padx=2)

        self.btn_wink_r = tk.Button(
            self.button_frame, text="WINK R", bg=COLOR_WHITE, fg=COLOR_BLACK,
            command=lambda: self._set_state("WINK_RIGHT"), width=8
        )
        self.btn_wink_r.pack(side=tk.LEFT, padx=2)

        self.btn_dizzy = tk.Button(
            self.button_frame, text="DIZZY", bg=COLOR_WHITE, fg=COLOR_BLACK,
            command=lambda: self._set_state("DIZZY"), width=8
        )
        self.btn_dizzy.pack(side=tk.LEFT, padx=2)

        self.btn_listen = tk.Button(
            self.button_frame, text="LISTEN", bg=COLOR_WHITE, fg=COLOR_BLACK,
            command=lambda: self._set_state("LISTENING"), width=8
        )
        self.btn_listen.pack(side=tk.LEFT, padx=2)

        self.btn_think = tk.Button(
            self.button_frame, text="THINK", bg=COLOR_WHITE, fg=COLOR_BLACK,
            command=lambda: self._set_state("THINKING"), width=8
        )
        self.btn_think.pack(side=tk.LEFT, padx=2)

        self.btn_speak = tk.Button(
            self.button_frame, text="SPEAK", bg=COLOR_WHITE, fg=COLOR_BLACK,
            command=lambda: self._set_state("SPEAKING"), width=8
        )
        self.btn_speak.pack(side=tk.LEFT, padx=2)

        self.btn_error = tk.Button(
            self.button_frame, text="ERROR", bg=COLOR_WHITE, fg=COLOR_BLACK,
            command=lambda: self._set_state("ERROR"), width=8
        )
        self.btn_error.pack(side=tk.LEFT, padx=2)

        # Start animation loop
        self.face = RobotFace(self.canvas)
        self._animate()

    def _set_state(self, state):
        self.face.set_state(state)
        self.status_label.config(text=f"State: {state} | Touch the screen to simulate input")

    def _on_touch(self, event):
        """Handle touch/click on the simulated screen."""
        # Map click to screen coordinates
        sx = event.x // SCALE
        sy = event.y // SCALE
        print(f"[TOUCH] Screen coords: ({sx}, {sy})")

    def _animate(self):
        """Main animation loop - runs at ~60 FPS."""
        self.face.update()
        self.root.after(16, self._animate)


def main():
    root = tk.Tk()
    app = RobotSimulation(root)
    root.mainloop()


if __name__ == "__main__":
    main()