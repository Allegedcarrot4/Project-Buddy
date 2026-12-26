#!/usr/bin/env python3
"""
Pocket-Sized AI Companion Robot - Laptop Simulation
====================================================
Simulates the Waveshare ESP32-S3-Touch-LCD-1.47 display on your laptop.
Shows a 320x172 pixel rectangle (scaled up) with the white-circle face:
- One big upright white circle face on black, bleeding evenly off the top &
  bottom edges
- Two identical upright black pill eyes cut out of the white circle (straight,
  level, symmetric; sized and spaced to the Grok Bot white-circle icon's
  eye-to-face ratios) that blink, wink, and go dizzy; eyes look around when
  idle
- Seamless state switching: every switch morphs the eyes (position, size,
  lid) out of the pose currently on screen with an ease-in-out curve, even
  when it interrupts a running transition; idle gaze glides between random
  look targets and the dizzy spin ramps in smoothly
- No mouth or other marks in any state - only the circle and the eyes
- Pure black (#000000) and white (#FFFFFF) only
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
# out of it: straight, level, and symmetric about the center. Eye size and
# spacing follow the Grok Bot white-circle app icon's eye-to-face ratios
# (R = face radius 98):
#   height  56 ~= 0.57 R  (icon eyes: 0.55-0.57 R)
#   width   22 ~= 0.22 R  (icon eyes: 0.18 R thin / 0.26 R thick; 22 is
#                          their average, used for both straight eyes)
#   spacing 52 ~= 0.53 R  (icon eye centers: 0.52-0.53 R)
#   clear gap = spacing - width = 30 ~= 0.31 R (icon gap: 0.305-0.315 R)
FACE_CENTER_X = SCREEN_WIDTH // 2      # 160
FACE_CENTER_Y = SCREEN_HEIGHT // 2     # 86
FACE_CIRCLE_R = 70                     # fits entirely within screen (16px margin top/bottom)
EYE_SEP = 52                           # center-to-center distance
EYE_THICKNESS = 22                     # fully open width
EYE_LENGTH = 56                        # fully open height
EYE_CLOSED_HEIGHT = 4                  # lid fully closed: thin horizontal bar

# Animation timing (ms)
BLINK_DURATION_MS = 170
BLINK_INTERVAL_MIN_MS = 1800
BLINK_INTERVAL_MAX_MS = 6000
WINK_DURATION_MS = 1100
DIZZY_DURATION_MS = 3000
LOOK_INTERVAL_MS = 3000
TRANSITION_MS = 260       # expression switch morph duration
GAZE_MOVE_MS = 420        # idle gaze glide to a new random look target
DIZZY_SPIN_RAMP_MS = 360  # dizzy orbit spin-up (radius eases 0 -> full)

# Subtle state motion (angular frequency in rad/ms)
LISTEN_WAVE_FREQ = 0.003927   # listening eye height pulse, ~1.6 s cycle
THINK_DRIFT_X_FREQ = 0.0021   # thinking gaze drift (x)
THINK_DRIFT_Y_FREQ = 0.0029   # thinking gaze drift (y)
SPEAK_BOB_FREQ = 0.011        # speaking eye bob, ~0.57 s cycle


def smoothstep(t):
    """Smoothstep interpolation: t*t*(3-2t)"""
    t = max(0.0, min(1.0, t))
    return t * t * (3.0 - 2.0 * t)


def ease_in_out(t):
    """Quintic ease-in-out (smootherstep): zero velocity and acceleration at
    both ends, so morphs start and settle without a perceptible jerk."""
    t = max(0.0, min(1.0, t))
    return t * t * t * (t * (t * 6.0 - 15.0) + 10.0)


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
    - No mouth or other marks in any state
    - Pure black and white only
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

        # State timing (start of the current state, drives state motion)
        self.state_start = time.time() * 1000

        # Look timing
        self.last_look = time.time() * 1000
        self.look_interval = LOOK_INTERVAL_MS

        # Idle gaze offset, eased from (from) to (to) over GAZE_MOVE_MS so
        # the eyes glide to a new random look target instead of teleporting
        self.gaze_from = (0, 0)
        self.gaze_to = (0, 0)
        self.gaze_start = 0.0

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

    @staticmethod
    def _rest_pose(side, dx=0, dy=0, lid=0.0, height=EYE_LENGTH):
        """Resting pose of one eye ('L' or 'R'), shifted by (dx, dy) logical px.

        Both eyes are identical and level; 'L' sits left of center, 'R' right.
        Height defaults to the fully open EYE_LENGTH.
        """
        sign = -1 if side == "L" else 1
        return (
            (FACE_CENTER_X + sign * EYE_SEP // 2 + dx) * SCALE,
            (FACE_CENTER_Y + dy) * SCALE,
            EYE_THICKNESS * SCALE,
            height * SCALE,
            lid,
        )

    def set_state(self, state):
        """Change the face animation state.

        The switch is seamless: the pose currently on screen is snapshotted
        and morphed to the new state's pose, even if it interrupts a running
        transition.
        """
        now = time.time() * 1000
        changed = state != self.state
        self.state = state
        if state in ("WINK_LEFT", "WINK_RIGHT"):
            self.wink_start = now
            self.wink_side = 0 if state == "WINK_LEFT" else 1
        elif state == "DIZZY":
            self.dizzy_start = now

        # Snapshot what is on screen so the new expression morphs out of
        # the old one instead of cutting to it. Because the snapshot is the
        # pose drawn on the last frame, a switch that interrupts a running
        # transition simply continues from wherever the eyes are right now.
        if changed:
            self.state_start = now
            self.from_l = self.drawn_l
            self.from_r = self.drawn_r
            self.transition_start = now
            self.transition_active = True

            # Idle gaze only exists in IDLE: start centered so the eyes ease
            # out of rest instead of inheriting a stale offset
            self.gaze_from = (0, 0)
            self.gaze_to = (0, 0)
            self.gaze_start = now

            if state == "IDLE":
                # Give a freshly entered IDLE a quiet moment before the first
                # blink / random glance, and let the entry morph settle first
                self.last_blink = now
                self.blink_phase = 0
                self.last_look = now
                self.look_interval = LOOK_INTERVAL_MS
        print(f"[FACE] State changed to: {state}")

    def _gaze_offset(self, now):
        """Current eased idle gaze offset (dx, dy) in logical px.

        Glides from gaze_from to gaze_to over GAZE_MOVE_MS with an
        ease-in-out curve so idle look-around never jumps.
        """
        elapsed = now - self.gaze_start
        if elapsed >= GAZE_MOVE_MS:
            t = 1.0
        else:
            t = ease_in_out(elapsed / GAZE_MOVE_MS)
        return (
            int(round(lerp(self.gaze_from[0], self.gaze_to[0], t))),
            int(round(lerp(self.gaze_from[1], self.gaze_to[1], t))),
        )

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
        # Pick a new random gaze target; the eyes glide toward it over
        # GAZE_MOVE_MS (see _gaze_offset) instead of jumping there
        if self.state == "IDLE":
            if now - self.last_look >= self.look_interval:
                self.last_look = now
                self.gaze_from = self._gaze_offset(now)
                self.gaze_to = (random.randint(-8, 8), random.randint(-4, 4))
                self.gaze_start = now
                self.look_interval = LOOK_INTERVAL_MS + random.randint(-1000, 1000)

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
        def left(dx=0, dy=0, lid=0.0, height=EYE_LENGTH):
            return self._rest_pose("L", dx, dy, lid, height)

        def right(dx=0, dy=0, lid=0.0, height=EYE_LENGTH):
            return self._rest_pose("R", dx, dy, lid, height)

        if self.state == "IDLE":
            gx, gy = self._gaze_offset(now)
            lid = self._blink_lid(now)
            return (left(gx, gy, lid), right(gx, gy, lid))

        if self.state == "BLINK":
            # Both eyes fully closed (lid 1.0 draws as a thin horizontal bar)
            return (left(lid=1.0), right(lid=1.0))

        if self.state == "WINK_LEFT":
            return (left(lid=self._wink_lid(now)), right())

        if self.state == "WINK_RIGHT":
            return (left(), right(lid=self._wink_lid(now)))

        if self.state == "DIZZY":
            # Eyes orbit in opposite directions around their resting spots.
            # The orbit radius (and squash) ramp in smoothly from zero so
            # entering DIZZY accelerates out of the resting pose instead of
            # snapping sideways into the spin.
            elapsed = now - self.dizzy_start
            ramp = ease_in_out(min(1.0, elapsed / DIZZY_SPIN_RAMP_MS))
            angle = elapsed * 0.013  # radians per ms
            spin_r = 8 * SCALE * ramp
            ldx = math.cos(angle) * spin_r
            ldy = math.sin(angle) * spin_r
            rdx = math.cos(angle + math.pi) * spin_r
            rdy = math.sin(angle + math.pi) * spin_r
            squash = 1.0 - 0.15 * ramp * (0.5 - 0.5 * math.cos(elapsed * 0.006))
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

        if self.state == "ERROR":
            # Eyes narrowed into short horizontal slits (lid ~0.8)
            return (left(lid=0.8), right(lid=0.8))

        elapsed = now - self.state_start

        if self.state == "LISTENING":
            # Attentive eyes: both identical eyes gently widen and relax
            # (~1.6 s cycle) so LISTENING reads as alive and visibly
            # different from the other states. No mouth.
            wave = 0.5 - 0.5 * math.cos(elapsed * LISTEN_WAVE_FREQ)
            height = EYE_LENGTH + int(round(4.0 * wave))
            return (left(height=height), right(height=height))

        if self.state == "THINKING":
            # Thinking gaze: both eyes glance up-left and drift there
            # slowly, like pondering. Both eyes stay identical and level.
            dx = int(round(-3.0 + 2.0 * math.sin(elapsed * THINK_DRIFT_X_FREQ)))
            dy = int(round(-5.0 + 1.5 * math.sin(elapsed * THINK_DRIFT_Y_FREQ)))
            return (left(dx=dx, dy=dy), right(dx=dx, dy=dy))

        if self.state == "SPEAKING":
            # Speaking: both eyes bob together in a gentle talk rhythm
            # (~0.57 s cycle) - eyes only, no mouth, never a smile.
            dy = int(round(2.0 * math.sin(elapsed * SPEAK_BOB_FREQ)))
            return (left(dy=dy), right(dy=dy))

        # Unknown state: both eyes open and focused forward
        return (left(), right())

    def render(self):
        """Draw the face, morphing from the previous expression.

        Pure black background -> one big upright white circle face (bleeding
        evenly off the top & bottom) -> two black upright pill eyes cut out of
        it. Nothing else is drawn: the face has no mouth in any state.
        Every expression switch eases position, size and lid over
        TRANSITION_MS.
        """
        now = time.time() * 1000
        target_l, target_r = self._compute_target(now)

        # Transition progress: 0 at the moment of the switch, 1 when settled.
        # ease_in_out has zero velocity and acceleration at both ends, so the
        # morph blends out of the old motion and into the new one without a
        # visible start/stop jerk.
        t = 1.0
        if self.transition_active:
            elapsed = now - self.transition_start
            if elapsed >= TRANSITION_MS:
                self.transition_active = False
                t = 1.0
            else:
                t = ease_in_out(elapsed / TRANSITION_MS)

        # Morph between the previous expression and the new one
        left = lerp_pose(self.from_l, target_l, t)
        right = lerp_pose(self.from_r, target_r, t)

        self.canvas.delete("all")

        # Fill background with pure black
        self.canvas.create_rectangle(
            0, 0, SCREEN_WIDTH * SCALE, SCREEN_HEIGHT * SCALE,
            fill=COLOR_BLACK, outline=COLOR_BLACK
        )

        # White face circle, centered and fully inside the screen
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

        # Remember what is on screen for the next expression switch
        self.drawn_l, self.drawn_r = left, right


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
            text="Pure black and white only  |  No mouth  |  White circle + black eyes  |  Landscape 320x172",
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