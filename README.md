# Quest HUD

Heads-up display for Meta Quest 3 in C++ (OpenXR + Vulkan + Dear ImGui).
Developed against Meta XR Simulator on macOS; the Quest (Android) build comes later.

## Run

```sh
tools/run-in-xrsim.sh          # build, start XR Simulator, run the HUD
./build/hud_tests              # unit tests
```

While it runs, type commands on stdin:

| Command | Effect |
|---|---|
| `list` | apps and where they are |
| `open <app> [pip\|main]` | open an app (default `pip`) |
| `close [<app>]` | close an app, or the top one |
| `swap` | exchange main and picture-in-picture |
| `menu` | toggle the app selector |
| `hide` | panic hide / unhide everything |
| `moving on\|off\|auto` | force the walking state (testing) |
| `app <app> <verb> ...` | app command, e.g. `app notes add check radio` |
| `quit` | exit |

### Map and navigation

| Command | Effect |
|---|---|
| `app map zoom in\|out\|<3-19>` | change zoom (or push the right stick up/down) |
| `app map centre <lat> <lon>` | look somewhere else and stay there |
| `app map follow` | follow the current position again |
| `app map up heading\|north` | heading-up (default) or north-up |
| `nav to <lat> <lon>` | walking route there, with turn guidance |
| `nav stop` / `nav status` | end guidance / current state |
| `nav north <deg>` | set true north by hand (bearing of world -Z) |
| `nav calibrate` | set north from the phone's compass (point the phone the way you face) |
| `nav sources` | which position sources have a fix |

With the map focused (main view, or picture-in-picture with nothing in main)
the left stick pans; the map goes back to following you 8 s after the stick
is released.

Providers: set `GOOGLE_MAPS_API_KEY` to use Google (Map Tiles API for the
map, Routes API for walking routes; enable both on the key's Google Cloud
project). Without a key the map uses OpenStreetMap tiles and OSRM foot
routing (routing.openstreetmap.de), both fine for light development use only.
Google's terms are built in: their tiles are never stored on disk or
recoloured (the HUD look comes from a dark map style requested with the
session), and the map shows "Google Maps" plus the copyright for the view.

Position: the phone companion sends UDP JSON reports
(`{"lat":..,"lon":..,"acc":..,"hdg":..}`) to port 47800; while they arrive
they override the manual position. Until the phone app exists,
`tools/phone_sim.py --lat 51.479 --lon -0.004 --bearing 330` stands in for it.
Heading always comes from head tracking plus the north offset.

Environment variables for the desktop build:

| Variable | Default | Meaning |
|---|---|---|
| `GOOGLE_MAPS_API_KEY` | unset (OSM + OSRM) | Google Map Tiles + Routes |
| `HUD_START_POS` | unset (no fix) | `lat,lon` manual start point; walking in the simulator moves it |
| `HUD_NORTH_OFFSET_DEG` | `0` | true bearing of the simulator's forward (-Z) axis |
| `HUD_PHONE_PORT` | `47800` | UDP port for phone reports |
| `HUD_TILE_URL` | OpenStreetMap | fallback tile URL template with `{z}`, `{x}`, `{y}` |
| `HUD_TILE_ATTRIBUTION` | `(c) OpenStreetMap contributors` | shown on the map |
| `HUD_CACHE_DIR` | `~/Library/Caches/quest-hud` | non-Google tiles are kept under `tiles/` |
| `HUD_CALLSIGN` | `JARVIS` | TAK callsign |
| `HUD_RADAR_PORT` | `47810` | UDP port for radar frames |
| `HUD_DRONE_PORT` | `47820` | UDP port for drone telemetry and video |
| `HUD_MUMBLE_HOST` | unset (radio off) | Mumble server to join at start; username is `HUD_CALLSIGN` |
| `HUD_MUMBLE_PORT` | `64738` | Mumble server port |
| `HUD_MUMBLE_CHANNEL` | server default | channel to join |
| `HUD_MUMBLE_PASSWORD` | unset | server password |
| `HUD_MUMBLE_FINGERPRINT` | unset (accept and warn) | SHA-256 of the server certificate to pin |
| `HUD_RADIO_AUDIO` | `1` | `0` runs the radio without speakers or microphone |
| `HUD_RADIO_TONE` | `0` | `1` transmits a 600 Hz test tone instead of the microphone |
| `HUD_CAMERA_IMAGE` | unset | image file standing in for the passthrough camera |
| `HUD_CAMERA_HFOV` | `80` | its horizontal field of view, degrees |

### Spotting and TAK

Point at something and pull the right trigger to spot it. With hand tracking,
point with the right hand and pinch with the left. With neither, the gaze is
used. Each spot carries a SALUTE report: Location (MGRS grid) and Time (DTG)
are filled in when it is tagged. Size, Activity, Unit and Equipment are added
by command now and by Jarvis later.

Ranging is hybrid. A depth range places the spot at once; the Quest depth API
is not wired yet, so for now every spot pends. While a spot pends, the right
stick dials the range, the trigger places it, A keeps it as a bearing line and
B cancels. A second bearing line from at least 10 m away that crosses the
first at 20 degrees or more turns both into one triangulated spot.

Spots show as MIL-STD-2525 frames (hostile red diamond, friend blue rectangle,
neutral green square, unknown yellow quatrefoil) in three places: in view
where they are in the world (or as an edge arrow), on the compass tape, and on
the map. The Spots app lists them nearest first with the nearest one's report.

    spot mark [range_m]          spot along the pointing ray; with a range, place it now
    spot range <m> | place | line | cancel
    spot at <lat> <lon>
    spot aff hostile|friend|neutral|unknown [id]
    spot size|activity|unit|equipment <id> <text>     id: S3, a uid, or last
    spot list | info <id> | del <id>|all
    tak on | off | status | callsign <name>

Stadiametric ranging: a pending spot shows brackets as tall as the target
type would look at the dialled range (`spot target person|kneeling|head|vehicle|car|truck|door|<metres>`,
person 1.75 m by default). Dial until they touch the top and bottom of the
target. With a camera the HUD does this itself: tagging finds the target's
top and bottom edges in the image under the aim point and sets the range
(yellow brackets, AUTO). Check the brackets fit, then pull the trigger; the
spot is marked `stadia`. `spot auto` measures again, and `spot aim gaze`
aims with the head instead of the controller.

There is no camera in the simulator: `HUD_CAMERA_IMAGE` points the HUD at an
image taken as the straight-ahead view, and `tools/camera_sim.py` renders a
person at a chosen distance into one:

    tools/camera_sim.py --out /tmp/cam.png --distance 80
    HUD_CAMERA_IMAGE=/tmp/cam.png tools/run-in-xrsim.sh
    spot aim gaze
    spot mark                     # auto range 79 m (person, 17 px tall)

Expect roughly 5-10 % error out to 150-200 m for a standing adult; height
varies, and a kneeling or partly hidden person needs the matching preset.

`tak on` joins the TAK mesh: Cursor-on-Target over UDP multicast
239.2.3.1:6969, which ATAK, WinTAK and iTAK use with no server. The HUD sends
its own position every 10 s and each spot as an `a-h-G` (etc.) event with the
SALUTE report in its remarks. It shows other users' markers and positions, and
honours their deletes. Bearing lines stay local. Mesh traffic is
**unencrypted**: anyone on the network sees your position and spots, so only
turn it on on a network you trust. TAK Server (TLS) is not implemented yet.
`tools/tak_sim.py` stands in for another TAK user (`listen`, `send`, `pli`).

Controllers: left Y opens the selector, a thumbstick picks an app, right trigger
opens it picture-in-picture, A opens it in the main view, B cancels or closes
the top app, left X hides everything. With the selector closed the right
trigger spots (see below).

### Radar (simulated for now)

The radar path is built for a TI IWR6843AOP 60 GHz mmWave board on the
headset, read over USB by a Raspberry Pi that forwards each frame to the HUD
as UDP JSON (format in `src/radar/radar_frame.h`). No hardware yet:
`tools/radar_sim.py` sends a fake scene (wall, parked car, two people walking).

    tools/radar_sim.py &          # then, in the HUD:
    radar on | off | range <m> | status
    open radar pip                # top-down scope

`radar on` draws returns where they are in view: small dim dots for static
returns, bright orange for moving ones, red brackets with range and speed
around tracked targets. Own motion is removed from each return's Doppler
using the head's velocity, so walking does not make walls look like they
are moving. The radar sees through smoke, darkness, fabric and thin
drywall, not concrete, brick or metal. It gives a sparse point cloud, not
an image.

The fake scene is fixed to the sensor, so in the simulator it turns with
your head; a real radar on the headset reports the world, which the HUD
keeps world-locked.

### Drone (DJI)

DJI drones do not speak MAVLink. The `bridge/dji` Android app reads the
aircraft through DJI Mobile SDK v5 (position, height above take-off,
heading, gimbal angles, battery, live camera) and sends it to the HUD over
UDP: JSON telemetry at 10 Hz and one small JPEG per datagram (format in
`src/drone/drone_telemetry.h`). Anything else that sends the same format
(a MAVLink bridge later) works the same way.

    tools/dji_sim.py --lat 38.8895 --lon -77.0352 &   # fake drone, no hardware
    open drone main               # video, crosshair, telemetry
    drone status | spot [u v] | aim <u> <v>

With the drone view in main, the left stick moves the crosshair and the
trigger tags a spot where it meets the ground (method `uav`, sent over TAK
like any spot); A re-centres. The drone also shows in view (air symbol with
distance and height, plus a marker where its camera looks), on the compass,
and on the map with the camera footprint. With `tak on` the drone is
reported as a friendly UAV (`a-f-A-M-H-Q`) with a sensor field of view, so
ATAK draws its camera cone. Ground is assumed flat at take-off height.

The bridge must run on an Android device plugged into the remote
controller. The DJI RC and RC 2 (built-in screen) are locked and cannot
install apps; use an RC-N1 (the phone-holder controller the Mini 3 supports) with an Android phone. Build: put
`DJI_API_KEY=...` (from developer.dji.com, package
`com.questhud.djibridge`) in `~/.gradle/gradle.properties`, then
`cd bridge/dji && ./gradlew assembleDebug`. Connect the phone and the Quest
to the same Wi-Fi or the phone's hotspot and enter the Quest's IP in the app.

### Radio (Mumble)

Push-to-talk voice over IP through a Mumble server (Murmur), so the HUD
talks to the Mumble desktop and phone apps and to radio gateways that
bridge Mumble to RF (RoIP boxes, AllStar, a Raspberry Pi with a radio).
Voice is Opus at 48 kHz, tunnelled inside the TLS control connection.
Hold the left trigger to talk.

    docker run -d --name hud-mumble -p 64738:64738 -p 64738:64738/udp mumblevoip/mumble-server
    radio connect 127.0.0.1 [port] [channel]
    radio join <channel> | ptt on|off | text <msg> | status | users | disconnect

The bottom-right widget shows TX while you transmit and RX with who is
talking; the RADIO app lists channels and users. `build/mumble_probe <host>
[port] [name] [tone-seconds]` is a second client for testing without
another person. The server certificate is accepted and its fingerprint
logged unless `HUD_MUMBLE_FINGERPRINT` pins it.

## Safety rules

While walking (head speed over 0.5 m/s), an app in the main view moves to
picture-in-picture, picture-in-picture shrinks toward the edge, and new
main-view requests open picture-in-picture instead. `AppHost` enforces this, so
every input path obeys it.

## Adding modules

Every widget and app registers itself from its own `.cpp` file. To add one,
write the file and list it under `hud_modules` in `CMakeLists.txt`. Nothing
else changes.

- **Widget** (always-on HUD element): subclass `HudWidget` (`src/hud/widget.h`),
  pick an `Anchor`, end the file with `HUD_REGISTER_WIDGET(hud::MyWidget)`.
  Example: `src/hud/widgets/clock_widget.cpp`.
- **App** (opens picture-in-picture or main): subclass `HudApp`
  (`src/apps/hud_app.h`), end with `HUD_REGISTER_APP(hud::MyApp)`. Override
  `handleCommand` to accept `app <id> ...` commands. Example:
  `src/apps/notes_app.cpp`.
- **Position source** (phone, GPS puck): implement `PositionSource`
  (`src/nav/position_source.h`) and hand it to `PlatformServices`.

Modules read the world only through `HudContext` and never touch the engine.

## Layout

| Directory | Holds | Depends on |
|---|---|---|
| `src/core` | math, commands, safety governor, image decode (pure logic, tested) | stb_image |
| `src/nav` | position sources, Web Mercator and MGRS math, tile store, routing | core |
| `src/spot` | spots, SALUTE, tagging, triangulation | core, nav |
| `src/vision` | camera frames, target edge detection for stadiametric ranging | core |
| `src/radar` | radar frame protocol, UDP source, world placement and own-motion removal | core, nlohmann/json |
| `src/drone` | drone bridge protocol, UDP link, camera-to-ground projection, drone spotting | core, spot |
| `src/radio` | Mumble client (TLS, protobuf), Opus voice, audio device, push-to-talk | OpenSSL, opus, miniaudio |
| `src/tak` | Cursor-on-Target codec, TAK mesh (UDP multicast) | spot, pugixml |
| `src/net` | HTTPS GET (libcurl) | curl |
| `src/hud`, `src/apps` | widgets, apps, selector, app host | core, ImGui |
| `src/xr`, `src/render` | OpenXR session, input, quad layers, ImGui surfaces | Vulkan, OpenXR |
| `src/app` | `HudApplication` (wires everything), `CommandRouter` | all of the above |
| `src/platform` | desktop stand-ins; Android/JNI later | interfaces in `src/platform` |
