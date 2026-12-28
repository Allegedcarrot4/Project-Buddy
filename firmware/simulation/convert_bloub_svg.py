#!/usr/bin/env python3
"""
Convert Bloub animated SVGs to ESP32-friendly 1-bit Bayer-dithered frame sequences.

Pipeline:
1. Use Playwright to render each SVG animation in a headless Chromium browser
2. Capture frames at TARGET_FPS for CAPTURE_DURATION_SEC seconds
3. Convert each frame to 1-bit Bayer-dithered packed bytes (LSB first)
4. Pack all frames of one expression into a single .bin file
5. Write manifest.json with metadata for ESP32 playback

Usage:
    python convert_bloub_svg.py

Requirements:
    pip install playwright pillow
    python -m playwright install chromium
"""

import asyncio
import io
import json
import math
import os
import struct
from pathlib import Path
from PIL import Image
from playwright.async_api import async_playwright

# ---------------------------------------------------------------------------
# Configuration
# ---------------------------------------------------------------------------

SCREEN_W = 320
SCREEN_H = 172
TARGET_FPS = 15
CAPTURE_DURATION_SEC = 3.5
FRAME_INTERVAL_MS = 1000.0 / TARGET_FPS

# Standard 8x8 Bayer ordered-dither matrix (values 0..63)
BAYER_8 = [
    [0, 32, 8, 40, 2, 34, 10, 42],
    [48, 16, 56, 24, 50, 18, 58, 26],
    [12, 44, 4, 36, 14, 46, 6, 38],
    [60, 28, 52, 20, 62, 30, 54, 22],
    [3, 35, 11, 43, 1, 33, 9, 41],
    [51, 19, 59, 27, 49, 17, 57, 25],
    [15, 47, 7, 39, 13, 45, 5, 37],
    [63, 31, 55, 23, 61, 29, 53, 21],
]

SRC_DIR = r"C:\Users\arjun\Desktop\Project-Buddy\bloub svg"
OUT_DIR = r"C:\Users\arjun\Desktop\Project-Buddy\firmware\src\face_assets"

# Filename -> expression name mapping
EXPRESSIONS = {
    "neutre": "neutre",
    "attentif": "attentif",
    "heureux": "heureux",
    "hilare": "hilare",
    "surpris": "surpris",
    "triste": "triste",
    "colere": "colere",
    "mefiant": "mefiant",
    "confus": "confus",
    "curieux": "curieux",
    "excite": "excite",
    "fier": "fier",
    "timide": "timide",
    "blase": "blase",
    "somnolent": "somnolent",
    "effraye": "effraye",
}


# ---------------------------------------------------------------------------
# Image conversion helpers
# ---------------------------------------------------------------------------

def rgba_to_1bit_bayer(pil_img):
    """
    Convert an RGBA PIL image to 1-bit Bayer-dithered packed bytes.

    Each byte stores 8 pixels (MSB first). White = 1, black = 0.
    Result size = width * height / 8 bytes.
    """
    gray = pil_img.convert("L")
    w, h = gray.size
    px = gray.load()

    out_bytes = bytearray((w * h + 7) // 8)
    bit_idx = 0

    for y in range(h):
        for x in range(w):
            gray_val = px[x, y]
            threshold = BAYER_8[y % 8][x % 8]
            bit = 1 if gray_val > threshold else 0

            byte_idx = bit_idx // 8
            bit_pos = 7 - (bit_idx % 8)
            if bit:
                out_bytes[byte_idx] |= (1 << bit_pos)
            bit_idx += 1

    return bytes(out_bytes)


# ---------------------------------------------------------------------------
# SVG capture via Playwright
# ---------------------------------------------------------------------------

async def capture_svg_frames(svg_path, output_dir):
    """
    Render SVG animation in a headless Chromium browser and capture frames.

    Returns list of dicts with per-frame info.
    """
    async with async_playwright() as p:
        browser = await p.chromium.launch(headless=True)
        page = await browser.new_page(
            viewport={"width": SCREEN_W, "height": SCREEN_H},
            device_scale_factor=1,
        )

        # Read SVG source
        with open(svg_path, "r", encoding="utf-8") as f:
            svg_content = f.read()

        # Wrap SVG in HTML that sizes it to fill the viewport while preserving
        # aspect ratio (centered). Background is pure black.
        html = f"""<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<style>
  html, body {{ margin: 0; padding: 0; width: 100%; height: 100%;
                background: #000000; overflow: hidden; }}
  svg {{ width: 100%; height: 100%; display: block; }}
</style>
</head>
<body>
{svg_content}
</body>
</html>
"""

        await page.set_content(html)
        # Wait for animations to initialize and start
        await page.wait_for_timeout(800)

        total_frames = int(CAPTURE_DURATION_SEC * TARGET_FPS)
        os.makedirs(output_dir, exist_ok=True)

        frame_list = []

        for i in range(total_frames):
            screenshot_bytes = await page.screenshot(full_page=False)
            img = Image.open(io.BytesIO(screenshot_bytes)).convert("RGB")

            # Convert to 1-bit Bayer dithered
            frame_bytes = rgba_to_1bit_bayer(img)

            frame_filename = f"frame_{i:03d}.bin"
            frame_path = os.path.join(output_dir, frame_filename)
            with open(frame_path, "wb") as f:
                f.write(frame_bytes)

            frame_list.append({
                "frame": i,
                "file": frame_filename,
                "timestamp_ms": i * FRAME_INTERVAL_MS,
            })

        await browser.close()

    return frame_list


async def main():
    os.makedirs(OUT_DIR, exist_ok=True)

    manifest = {
        "version": 1,
        "screen_w": SCREEN_W,
        "screen_h": SCREEN_H,
        "fps": TARGET_FPS,
        "frame_bytes": (SCREEN_W * SCREEN_H) // 8,
        "expressions": {},
    }

    svg_files = sorted(f for f in os.listdir(SRC_DIR) if f.endswith(".svg"))

    if not svg_files:
        print(f"No SVG files found in {SRC_DIR}")
        return

    print(f"Found {len(svg_files)} SVG files. Starting conversion...\n")

    for svg_file in svg_files:
        # Extract expression name from filename:
        # bloub-cercle-<name>-encre-anime.svg -> <name>
        name = svg_file.replace("bloub-cercle-", "").replace("-encre-anime.svg", "")

        if name not in EXPRESSIONS:
            print(f"  SKIP: {svg_file} (unknown expression '{name}')"
                  )
            continue

        expr_name = EXPRESSIONS[name]
        svg_path = os.path.join(SRC_DIR, svg_file)
        expr_dir = os.path.join(OUT_DIR, EXPRESSIONS[name])

        print(f"  Converting: {svg_file} -> {EXPRESSIONS[name]}")

        frame_data = await capture_svg_frames(svg_path, expr_dir)

        manifest["expressions"][EXPRESSIONS[name]] = {
            "dir": EXPRESSIONS[name],
            "frame_count": len(frame_data),
            "fps": TARGET_FPS,
            "frame_duration_ms": FRAME_INTERVAL_MS,
            "frame_bytes": (SCREEN_W * SCREEN_H) // 8,
            "total_duration_ms": len(frame_data) * FRAME_INTERVAL_MS,
        }

    # Write manifest
    manifest_path = os.path.join(OUT_DIR, "manifest.json")
    with open(manifest_path, "w") as f:
        json.dump(manifest, f, indent=2)

    print(f"\n{'='*50}")
    print(f"Conversion complete!")
    print(f"Output directory: {OUT_DIR}")
    print(f"Total scenarios: {len(manifest['expressions'])}")
    print(f"Manifest: {manifest_path}")
    print(f"\nExpression summary:")
    for name, info in manifest["expressions"].items():
        print(f"  {name:12s}: {info['frame_count']} frames @ {info['fps']} fps "
              f"(~{info['total_duration_ms']:.0f}ms)")


if __name__ == "__main__":
    asyncio.run(main())