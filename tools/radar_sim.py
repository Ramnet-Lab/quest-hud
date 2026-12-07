#!/usr/bin/env python3
"""Fake millimetre-wave radar: sends frames the way the Raspberry Pi bridge
will, so the HUD's radar path can be built and tested without hardware.

The scene is in the sensor frame (x right, y forward, z up, metres, sensor at
eye height): a back wall, a parked car, one person walking across the view and
one walking toward and away. Frames match src/radar/radar_frame.h:
  {"seq": n, "pts": [[x, y, z, doppler, snr], ...], "trk": [[id, x, y, z, vx, vy, vz], ...]}

  tools/radar_sim.py [--host 127.0.0.1] [--port 47810] [--hz 15] [--seconds 0]

The scene is fixed to the sensor, so in the simulator it turns with your head;
a real radar on the headset sees the world, which the HUD keeps world-locked.
"""
import argparse
import json
import math
import random
import socket
import time

EYE = 1.6  # sensor height above the ground, metres


def doppler(pos, vel):
    r = math.sqrt(sum(p * p for p in pos)) or 1e-6
    return sum(p * v for p, v in zip(pos, vel)) / r  # positive = moving away


def noisy(p, s=0.04):
    return [c + random.gauss(0, s) for c in p]


def person(cx, cy, vel, n=7):
    """Returns from a walking person: a few points spread over the body."""
    pts = []
    for _ in range(n):
        pos = noisy([cx, cy, random.uniform(-EYE + 0.1, 0.1)], 0.08)
        pts.append(pos + [doppler(pos, vel) + random.gauss(0, 0.05), random.uniform(12, 25)])
    return pts


def frame(seq, t):
    pts = []
    for _ in range(22):  # back wall, 9 m ahead
        pos = noisy([random.uniform(-5, 5), 9.0, random.uniform(-EYE, 1.0)], 0.03)
        pts.append(pos + [random.gauss(0, 0.03), random.uniform(8, 18)])
    for _ in range(6):  # parked car
        pos = noisy([random.uniform(-3.2, -1.8), random.uniform(5.6, 6.4), random.uniform(-EYE, -0.3)], 0.03)
        pts.append(pos + [random.gauss(0, 0.03), random.uniform(15, 28)])

    ax, ay = 3.0 * math.sin(0.25 * t), 5.0  # walks across
    avel = [0.75 * math.cos(0.25 * t), 0, 0]
    bx, by = 1.2, 4.5 + 2.5 * math.sin(0.18 * t)  # walks toward and away
    bvel = [0, 0.45 * math.cos(0.18 * t), 0]
    pts += person(ax, ay, avel) + person(bx, by, bvel)

    for _ in range(2):  # clutter
        pos = [random.uniform(-6, 6), random.uniform(1, 12), random.uniform(-EYE, 1.5)]
        pts.append(pos + [random.gauss(0, 0.2), random.uniform(5, 9)])

    trk = [[1, ax, ay, -0.7] + avel, [2, bx, by, -0.7] + bvel]
    rnd = lambda v: round(v, 3)
    return {"seq": seq, "pts": [[rnd(v) for v in p] for p in pts], "trk": [[rnd(v) for v in r] for r in trk]}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", default="127.0.0.1")
    ap.add_argument("--port", type=int, default=47810)
    ap.add_argument("--hz", type=float, default=15)
    ap.add_argument("--seconds", type=float, default=0, help="0 = run until stopped")
    a = ap.parse_args()
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    start, seq = time.monotonic(), 0
    while a.seconds <= 0 or time.monotonic() - start < a.seconds:
        t = time.monotonic() - start
        sock.sendto(json.dumps(frame(seq, t)).encode(), (a.host, a.port))
        seq += 1
        time.sleep(1 / a.hz)


if __name__ == "__main__":
    main()
