#!/usr/bin/env python3
"""Stand-in for another TAK user on the mesh, for testing the HUD's TAK link.

  tools/tak_sim.py listen                       print CoT events seen on the mesh
  tools/tak_sim.py send --lat 38.89 --lon -77.03 [--type a-h-G] [--callsign VIPER]
  tools/tak_sim.py pli --lat 38.89 --lon -77.03 [--callsign VIPER]   own-position report

Uses ATAK's default SA multicast group 239.2.3.1:6969. Traffic stays on the
local network (TTL 1).
"""
import argparse
import datetime as dt
import socket
import struct
import uuid
from xml.sax.saxutils import escape, quoteattr

GROUP, PORT = "239.2.3.1", 6969


def iso(t):
    return t.strftime("%Y-%m-%dT%H:%M:%S.000Z")


def event(uid, type_, how, lat, lon, callsign, remarks="", stale_s=600):
    now = dt.datetime.now(dt.timezone.utc)
    stale = now + dt.timedelta(seconds=stale_s)
    return (
        '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
        f'<event version="2.0" uid={quoteattr(uid)} type={quoteattr(type_)} how={quoteattr(how)} '
        f'time="{iso(now)}" start="{iso(now)}" stale="{iso(stale)}">'
        f'<point lat="{lat:.7f}" lon="{lon:.7f}" hae="9999999.0" ce="10" le="9999999.0"/>'
        f'<detail><contact callsign={quoteattr(callsign)}/><remarks>{escape(remarks)}</remarks></detail>'
        "</event>"
    ).encode()


def send(data):
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_TTL, 1)
    s.sendto(data, (GROUP, PORT))
    print(f"sent {len(data)} bytes to {GROUP}:{PORT}")


def listen():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    if hasattr(socket, "SO_REUSEPORT"):
        s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEPORT, 1)
    s.bind(("", PORT))
    s.setsockopt(socket.IPPROTO_IP, socket.IP_ADD_MEMBERSHIP,
                 struct.pack("4s4s", socket.inet_aton(GROUP), socket.inet_aton("0.0.0.0")))
    print(f"listening on {GROUP}:{PORT}", flush=True)
    while True:
        data, addr = s.recvfrom(65536)
        print(f"--- {addr[0]}\n{data.decode(errors='replace')}", flush=True)


def main():
    p = argparse.ArgumentParser()
    p.add_argument("mode", choices=["listen", "send", "pli"])
    p.add_argument("--lat", type=float)
    p.add_argument("--lon", type=float)
    p.add_argument("--type", default="a-h-G")
    p.add_argument("--callsign", default="VIPER")
    p.add_argument("--remarks", default="")
    a = p.parse_args()
    if a.mode == "listen":
        listen()
    elif a.lat is None or a.lon is None:
        p.error("--lat and --lon are required")
    elif a.mode == "send":
        send(event(f"SIM-{uuid.uuid4()}", a.type, "h-e", a.lat, a.lon, a.callsign, a.remarks))
    else:
        send(event(f"SIM-{a.callsign}", "a-f-G-U-C", "m-g", a.lat, a.lon, a.callsign))


if __name__ == "__main__":
    main()
