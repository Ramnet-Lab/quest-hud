#!/bin/sh
# Builds the desktop HUD and runs it in Meta XR Simulator.
# Usage: tools/run-in-xrsim.sh [seconds]   (seconds: auto-quit after N, for scripted checks)
set -eu

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
METAVR="${METAVR:-$HOME/.metavr/bin/metavr}"
SIM_JSON="/Applications/MetaXRSimulator.app/Contents/Resources/MetaXRSimulator/meta_openxr_simulator.json"

cmake -S "$ROOT" -B "$ROOT/build" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo >/dev/null
cmake --build "$ROOT/build"

"$METAVR" xrsim app ensure-running

# XR_RUNTIME_JSON points this process at the simulator without changing the
# system-wide active runtime (no admin rights needed).
export XR_RUNTIME_JSON="$SIM_JSON"

if [ $# -ge 1 ]; then
  "$ROOT/build/quest_hud_desktop" &
  PID=$!
  sleep "$1"
  kill -INT "$PID" 2>/dev/null || true
  wait "$PID"
else
  exec "$ROOT/build/quest_hud_desktop"
fi
