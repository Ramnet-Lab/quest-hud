#!/usr/bin/env python3
"""Fake DJI bridge: sends drone telemetry and camera frames the way the
Android bridge app (bridge/dji) does, so the HUD's drone path can be built
and tested without a drone.

The drone orbits a point north of the start position at a fixed height with
the gimbal on the orbit centre. Frames are rendered by casting each pixel's
ray to flat ground: a 20 m grid, a road, and a red vehicle at the centre, so
spotting the vehicle in the HUD should land on the orbit centre.

  tools/dji_sim.py --lat 38.8895 --lon -77.0352 [--north 150] [--radius 120]
                   [--alt 60] [--host 127.0.0.1] [--port 47820] [--fps 4]

Telemetry (10 Hz), one JSON object per datagram, see src/drone/drone_telemetry.h.
Video: one PNG per datagram (the real bridge sends JPEG), kept under 60 KB.
"""
import argparse
import json
import math
import socket
import struct
import time
import zlib

R = 6378137.0
W, H = 320, 180
HFOV, VFOV = 74.4, 46.2  # Mini 3 live view, 16:9


def offset(lat, lon, east, north):
    return (lat + math.degrees(north / R), lon + math.degrees(east / (R * math.cos(math.radians(lat)))))


def png(w, h, rows):
    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
    raw = b"".join(b"\x00" + r for r in rows)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def render(cam_e, cam_n, alt, yaw, pitch):
    """Camera at (cam_e, cam_n, alt) relative to the orbit centre, metres."""
    y, p = math.radians(yaw), math.radians(pitch)
    f = (math.sin(y) * math.cos(p), math.cos(y) * math.cos(p), math.sin(p))
    r = (math.cos(y), -math.sin(y), 0.0)
    d = (math.sin(y) * math.sin(p), math.cos(y) * math.sin(p), -math.cos(p))
    tx, ty = math.tan(math.radians(HFOV / 2)), math.tan(math.radians(VFOV / 2))
    rows = []
    for j in range(H):
        v = (2 * (j + 0.5) / H - 1) * ty
        row = bytearray()
        for i in range(W):
            u = (2 * (i + 0.5) / W - 1) * tx
            ru = f[2] + v * d[2]
            if ru >= -1e-6:
                row += bytes((120, 160, 210))  # sky
                continue
            k = alt / -ru
            e = cam_e + k * (f[0] + u * r[0] + v * d[0])
            n = cam_n + k * (f[1] + u * r[1] + v * d[1])
            if abs(e) < 3 and abs(n) < 1.5:
                row += bytes((210, 30, 30))  # vehicle at the centre
            elif abs(n + 6) < 4:
                row += bytes((95, 95, 95))  # road running east-west
            elif abs(e) % 20 < 0.6 or abs(n) % 20 < 0.6:
                row += bytes((200, 200, 170))  # 20 m grid
            else:
                shade = 80 + 30 * ((int(e // 20) + int(n // 20)) % 2)
                row += bytes((50, shade, 45))
        rows.append(bytes(row))
    return png(W, H, rows)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--lat", type=float, required=True)
    ap.add_argument("--lon", type=float, required=True)
    ap.add_argument("--north", type=float, default=150, help="orbit centre, metres north of lat/lon")
    ap.add_argument("--radius", type=float, default=120)
    ap.add_argument("--alt", type=float, default=60)
    ap.add_argument("--host", default="127.0.0.1")
    ap.add_argument("--port", type=int, default=47820)
    ap.add_argument("--fps", type=float, default=4)
    ap.add_argument("--seconds", type=float, default=0)
    a = ap.parse_args()

    centre = offset(a.lat, a.lon, 0, a.north)
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    dest = (a.host, a.port)
    start = time.time()
    next_frame = 0.0
    omega = 4.0 / a.radius  # about 4 m/s
    print(f"drone orbiting {centre[0]:.6f},{centre[1]:.6f} r={a.radius} m at {a.alt} m -> {dest}")
    while a.seconds <= 0 or time.time() - start < a.seconds:
        t = time.time() - start
        ang = omega * t
        e, n = a.radius * math.sin(ang), a.radius * math.cos(ang)
        lat, lon = offset(centre[0], centre[1], e, n)
        yaw = math.degrees(math.atan2(-e, -n)) % 360  # look at the centre
        pitch = -math.degrees(math.atan2(a.alt, a.radius))
        heading = (math.degrees(ang) + 90) % 360  # flying tangentially
        tel = {"t": "tel", "name": "SIM-MINI3", "lat": lat, "lon": lon, "alt": a.alt, "hdg": round(heading, 1),
               "gp": round(pitch, 1), "gy": round(yaw, 1), "hfov": HFOV, "vfov": VFOV, "spd": 4.0,
               "bat": max(5, 95 - int(t / 20)), "sats": 16, "fly": True, "home": [a.lat, a.lon]}
        sock.sendto(json.dumps(tel).encode(), dest)
        if t >= next_frame:
            frame = render(e, n, a.alt, yaw, pitch)
            if len(frame) < 60000:
                sock.sendto(frame, dest)
            next_frame = t + 1.0 / a.fps
        time.sleep(0.1)


if __name__ == "__main__":
    main()
