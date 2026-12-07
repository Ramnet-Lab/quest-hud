#!/usr/bin/env python3
"""Renders a synthetic camera view with a person at a known distance, as a
stand-in for the Quest passthrough camera on the desktop. Point the HUD at
the file with HUD_CAMERA_IMAGE (and HUD_CAMERA_HFOV to match --hfov); the
image is taken as what the headset sees straight ahead, so "spot mark" with
the gaze lands on the image centre, where the person's chest is drawn.

  tools/camera_sim.py --out /tmp/cam.png --distance 80 [--height 1.75] [--hfov 80] [--noise 6]

Grayscale PNG, written atomically so the HUD never reads half a file.
"""
import argparse
import math
import os
import random
import struct
import zlib


def write_png(path, w, h, rows):
    def chunk(tag, data):
        c = struct.pack(">I", len(data)) + tag + data
        return c + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    raw = b"".join(b"\x00" + bytes(r) for r in rows)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 0, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b"")
    tmp = path + ".tmp"
    with open(tmp, "wb") as f:
        f.write(png)
    os.replace(tmp, path)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", required=True)
    ap.add_argument("--distance", type=float, default=80)
    ap.add_argument("--height", type=float, default=1.75, help="person height, metres")
    ap.add_argument("--hfov", type=float, default=80)
    ap.add_argument("--width", type=int, default=1280)
    ap.add_argument("--rows", type=int, default=960)
    ap.add_argument("--noise", type=int, default=6)
    a = ap.parse_args()

    w, h = a.width, a.rows
    f = (w / 2) / math.tan(math.radians(a.hfov / 2))
    px = f * a.height / a.distance  # person height in pixels
    cx, cy = w // 2, h // 2
    # Chest (60% up the body) on the image centre, where the gaze aims.
    feet = cy + 0.6 * px
    top = feet - px
    horizon = feet - f * 1.6 / a.distance  # eye height above the person's ground

    img = [[0] * w for _ in range(h)]
    for y in range(h):
        base = 150 + int(40 * y / h) if y < horizon else 95 + int(30 * (y - horizon) / max(h - horizon, 1))
        img[y] = [base] * w

    def rect(x0, y0, x1, y1, v):
        for y in range(max(int(round(y0)), 0), min(int(round(y1)), h - 1) + 1):
            row = img[y]
            for x in range(max(int(round(x0)), 0), min(int(round(x1)), w - 1) + 1):
                row[x] = v

    random.seed(3)
    for _ in range(6):  # clutter: boxes and posts away from the person
        bx = random.choice([random.uniform(0, cx - 200), random.uniform(cx + 200, w)])
        bw, bh = random.uniform(20, 120), random.uniform(30, 200)
        rect(bx, horizon - bh, bx + bw, horizon + 10, random.randint(60, 200))

    head_h, head_w = px / 8, max(px / 16, 1)
    torso_w = max(px / 8, 2)
    hip = top + px * 0.52
    leg_w = max(torso_w * 0.4, 1)
    rect(cx - head_w, top, cx + head_w, top + head_h, 225)
    rect(cx - torso_w, top + head_h + 1, cx + torso_w, hip, 45)
    rect(cx - torso_w, hip + 1, cx - torso_w + leg_w, feet - 1, 70)
    rect(cx + torso_w - leg_w, hip + 1, cx + torso_w, feet - 1, 70)

    if a.noise:
        img = [[min(255, max(0, v + random.randint(-a.noise, a.noise))) for v in row] for row in img]
    write_png(a.out, w, h, img)
    print(f"{a.out}: person {a.height} m at {a.distance} m = {px:.1f} px tall, fx {f:.0f}")


if __name__ == "__main__":
    main()
