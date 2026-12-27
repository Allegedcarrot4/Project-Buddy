# Firmware — Bloub Circle Robot Face

Pocket-Sized AI Companion Robot firmware for the Waveshare ESP32-S3-Touch-LCD-1.47
(320×172 landscape touchscreen). The face is a port of Bloub's **Circle** robot
face (commit `b4bb3c1`, MIT) into portable C++, rasterised to strict monochrome
white-on-black.

## What this implements

- **Bloub's Circle body**: `R = 70 px`, centre `(160, 86)`, matching Bloub's
  shape, rest pose, movement, eye geometry/tilt, expressions, transitions and
  behaviours for side-by-side comparison.
- **All 16 expressions**: `neutre attentif surpris excite heureux hilare
  colere triste effraye mefiant confus curieux fier timide blase somnolent`.
- **All 14 catalogue states + hidden `swirl`**: `idle thinking wink wide alert
  notify exclaim sleep egg hexagon play orbit burst comet swirl`.
- **Legacy Project-Buddy state mapping** (13 states, see below).
- **Monochrome output**: white body/ink on black background/eyes; Bloub's
  coloured decor becomes white; partial alpha uses ordered 8×8 Bayer dithering.
- **Auto-return**: `WINK_LEFT`/`WINK_RIGHT` → `IDLE` after 1.6 s; `DIZZY` →
  `IDLE` after 3.4 s. All other states held until the next command.
- **Held blink** (`BLINK`): eyes held closed via Bloub's own blink lid curve
  (0.081 s close / 0.099 s open halves).
- **Serial console** at 115200 baud (USB Serial/JTAG): state/expression names,
  `STATE <name>`, `EXPR <name>`, `HELP`, `STATUS`.
- **~60 FPS non-blocking** frame pacing; no `while (!Serial)` block.
- **PSRAM** allocation for the engine, rasterizer and scratch buffers (never on
  the ESP32 task stack).

## Legacy state mapping

| Legacy state | Bloub mapping | Auto-return |
|--------------|---------------|-------------|
| `IDLE` | `idle` + `neutre` | held |
| `BLINK` | `idle` + held blink | held |
| `WINK_LEFT` | `wink` (mirrored) | → IDLE after 1.6 s |
| `WINK_RIGHT` | `wink` | → IDLE after 1.6 s |
| `DIZZY` | `orbit` | → IDLE after 3.4 s |
| `LOOK_LEFT/RIGHT/UP/DOWN` | `idle` + absolute look target | held |
| `LISTENING` | `idle` + `attentif` | held |
| `THINKING` | `thinking` | held |
| `SPEAKING` | `idle` + `heureux` | held |
| `ERROR` | `alert` | held |

## Serial console examples

```
IDLE
LISTENING
THINKING
SPEAKING
ERROR
BLINK
WINK_LEFT
WINK_RIGHT
DIZZY
LOOK_LEFT
STATE orbit
STATE swirl          # hidden Bloub state
EXPR heureux
EXPR attentif
HELP
STATUS
```

## Memory (320×172 target)

| Buffer | Size |
|--------|------|
| coverage accumulator | 55,040 B (PSRAM) |
| body/eye mask | 55,040 B (PSRAM) |
| arc union sub-samples (4×4) | 880,640 B (PSRAM) |
| RGB565 framebuffer | 110,080 B (PSRAM) |
| engine + rasterizer objects | ~18 KB (internal RAM) |

Total PSRAM: ~1,100 KB of the board's 8 MB PSRAM.

## Build

```
pio run
pio run --target upload
pio device monitor
```

The `platformio.ini` declares `lvgl@8.4.0` and assumes `Arduino_GFX` plus the
`AXS5106L` touch driver are available offline (see the dependency notes in
`platformio.ini`). The Waveshare demo package provides `AXS5106L.h`.

## Source layout

```
firmware/
├── include/
│   ├── app_state.h        # SystemMode enum + state
│   ├── display_manager.h  # PSRAM framebuffer + drawing, getFramebuffer()
│   ├── face_animation.h   # Bloub engine + rasterizer integration (legacy API)
│   └── touch_manager.h    # AXS5106L touch wrapper
├── src/
│   ├── app_state.cpp
│   ├── display_manager.cpp
│   ├── face_animation.cpp # Bloub BotEngine + Rasterizer wiring, legacy mapping
│   ├── main.cpp           # boot/loop, serial console, 60 FPS pacing
│   └── touch_manager.cpp
├── lib/bloub/             # Portable Bloub port (MIT, jeremy-prt/bloub b4bb3c1)
│   ├── bloub_types.h      # StateId, ExpressionId, Pose, BotFrame, ...
│   ├── bloub_math.h/.cpp  # libm wrappers, RNG, noise, easing
│   ├── bloub_data.h/.cpp  # catalog states, expressions, decor tables, poses
│   ├── bloub_engine.h/.cpp# pure-time BotEngine (mirror, blink-hold)
│   └── bloub_raster.h/.cpp# monochrome coverage rasterizer (Bayer dither)
├── simulation/
│   └── robot_sim.py       # tkinter laptop mirror of firmware behavior
├── platformio.ini
└── README.md
```

## License

The Bloub engine/rasterizer port in `firmware/lib/bloub/` is derived from
jeremy-prt/bloub (commit `b4bb3c1b5f93c7b87a2e8d620f667c4093d97749`), MIT
licensed. The rest of the firmware is the Project-Buddy codebase.
