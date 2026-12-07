#!/usr/bin/env python3
"""Pretends to be the phone companion app: sends position reports to the HUD.

Walks from a start point along a bearing at walking pace, one UDP datagram
per second, in the HUD's phone wire format (see src/nav/phone_source.h).

  tools/phone_sim.py --lat 51.4778 --lon -0.0015 --bearing 320
  tools/phone_sim.py --host 192.168.1.50 ...   # a Quest on the LAN
"""
import argparse
import json
import math
import socket
import time

EARTH_RADIUS = 6378137.0


def step(lat, lon, bearing_deg, metres):
    b = math.radians(bearing_deg)
    north, east = metres * math.cos(b), metres * math.sin(b)
    lat2 = lat + math.degrees(north / EARTH_RADIUS)
    lon2 = lon + math.degrees(east / (EARTH_RADIUS * math.cos(math.radians(lat))))
    return lat2, lon2


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--lat", type=float, required=True)
    p.add_argument("--lon", type=float, required=True)
    p.add_argument("--bearing", type=float, default=0.0, help="walking direction, degrees true")
    p.add_argument("--speed", type=float, default=1.4, help="metres per second")
    p.add_argument("--host", default="127.0.0.1")
    p.add_argument("--port", type=int, default=47800)
    p.add_argument("--seconds", type=float, default=0, help="stop after this long (0 = forever)")
    args = p.parse_args()

    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    lat, lon, start = args.lat, args.lon, time.time()
    while not args.seconds or time.time() - start < args.seconds:
        msg = {"lat": round(lat, 7), "lon": round(lon, 7), "acc": 5.0, "hdg": args.bearing}
        sock.sendto(json.dumps(msg).encode(), (args.host, args.port))
        print(f"{lat:.6f},{lon:.6f}", flush=True)
        time.sleep(1.0)
        lat, lon = step(lat, lon, args.bearing, args.speed)


if __name__ == "__main__":
    main()
