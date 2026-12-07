# Roadmap and follow-up items

Where the HUD stands after the framework build-out, and what comes next.
The goal is a shared battlefield picture: every sensor, drone and teammate
feeding one picture, and every user seeing it in place. Items are grouped
and roughly ordered by priority within each group. Status as of 2026-12-07.

## Next up (recommended order)

1. Put the project under git before anything else (see Housekeeping).
2. Common entity model and track fusion (Shared picture, items 1-2).
3. Teammate display and target handoff (Shared picture, items 3-4).
4. Quest build, starting with the network and camera pieces (Quest build).
5. Real-hardware verification as gear arrives (Verification debt).

## Needs you (hardware, accounts, keys)

- [ ] Buy a DJI RC-N1 controller and use an Android phone with it. The DJI RC
      that came with the Mini 3 cannot run the bridge app.
- [ ] Register a DJI developer app key (package `com.questhud.djibridge`) and put
      `DJI_API_KEY=...` in `~/.gradle/gradle.properties`.
- [ ] Get the headset back to test on device.
- [ ] Google Maps key for a live tiles and routes test (`export GOOGLE_MAPS_API_KEY=...`, never pasted in chat).
- [ ] Anthropic API key and a spend limit before the Jarvis milestone.
- [ ] Radar hardware when ready: TI IWR6843AOPEVM (about $172 direct from TI), plus a Raspberry Pi.
- [ ] An ATAK or WinTAK device on the same network for interoperability tests.

## Verification debt (built, not yet proven)

- [ ] **DJI bridge on a real Mini 3:**
  - Is gimbal yaw reported against north or against the aircraft?
  - Is aircraft yaw true or magnetic? Fix `bridge/dji/.../DroneBridge.kt` if needed.
  - Video latency and frames per second over the phone's hotspot; JPEG size under 60 KB.
  - Spot accuracy against a surveyed point.
- [ ] **ATAK interoperability:**
  - Spots, own position reports and delete messages, both directions.
  - The UAV sensor cone (`<sensor>` detail).
  - The SALUTE remarks format as ATAK shows it.
- [ ] **Hand pinch input:** hand tracking is off in the simulator; test on the headset.
- [ ] **Triangulation end to end in the simulator:** so far it is unit-tested only.
- [ ] **Radar on real hardware:** the IWR6843 through the Pi bridge, own-motion removal while walking, mounting offset.
- [ ] **Stadiametric ranging on real passthrough frames:** it has only been run against `camera_sim.py`.
- [ ] **Live Google map tiles and routes test.**

## Shared picture (the core)

1. [ ] **Common entity model.** Spots, TAK contacts, teammates, radar tracks
       and drones currently live in separate stores. Unify them into one
       store of entities. Each entity carries:
       - its source and how it was located;
       - when it was last seen and when it goes stale;
       - an error estimate and a confidence;
       - its affiliation.

       Everything that draws (view, map, compass, apps) reads from that one store.
2. [ ] **Track correlation and fusion.** Merge reports of the same object:
       - an own spot and a remote spot;
       - a drone spot and a radar track;
       - several teammates' bearing lines.

       Merge by distance and time, combine the error estimates, and keep
       where each report came from.
3. [x] **Teammates as friendly units.** Received own-position reports
       (`a-f-G-U-C`) currently become generic spots. Draw them as
       friendly-unit markers with heading and a stale state, and give them a
       roster panel.
4. [x] **Target handoff.**
       - Send a spot to one named teammate.
       - Their HUD highlights it in view with an arrow until they acknowledge.
       - Use CoT with a link to the recipient plus a GeoChat-style acknowledgement.
5. [ ] **TAK shapes and routes in view, world-locked.** Routes, boundaries,
       objectives and range rings, including those behind walls and terrain.
6. [x] **GeoChat:** send and receive (`team chat`). Reading it aloud waits for Jarvis.
   - [ ] ATAK's direct "send to contact" goes to the contact's own address,
         which the HUD does not yet advertise or listen on (TCP 4242). Mesh
         handoffs between HUDs, and ones routed through a TAK Server, work.
6a. [x] **Radio over IP (ROIP):** push-to-talk voice through the headset
       microphone over Mumble (`radio connect`). Tested HUD to client both ways
       on a local server.
   - [ ] Quest audio and microphone permission (Android build).
   - [ ] Gateway to a real radio net (Mumble RoIP bridge, AllStar).
   - [ ] Per-channel squelch tones and radio-style audio filter.
7. [ ] **TAK Server over TLS** (streaming, port 8089, client certificates)
       and data packages. Encrypted mesh option.
8. [ ] **Persistence and after-action recording.**
       - Spots and tracks survive a restart.
       - Log own track, spots, radar contacts and drone path.
       - Export to KML or a TAK data package.
9. [ ] **Investigate:** whether an external entity API, such as Anduril's
       Lattice SDK, is reachable for partners, and what a bridge to it would
       take. Access is unverified.

## Sensors and drones

- [ ] **MAVLink drone source.** Feed ArduPilot or PX4 into the same
      `DroneTelemetry` path, and test against ArduPilot SITL (the drone
      simulator) on the Mac.
- [ ] **Drone tasking.** Fly to a spot, orbit, point the gimbal at a spot.
      MAVLink first. For DJI, check what Mobile SDK v5 allows on the Mini 3
      (virtual stick; waypoints may not be supported).
- [ ] **Slew to cue.** A radar track or a teammate's spot points the drone gimbal at it.
- [ ] **Terrain elevation model.** Use offline SRTM or Copernicus data for:
      - drone ground projection, which currently assumes flat ground at take-off height;
      - range from depth;
      - line-of-sight shading.
- [ ] **Object detection.** A YOLO-class person and vehicle detector on the
      passthrough camera and the drone video. It cues a contact with a
      bearing, auto ranges through the stadiametric path, and offers to tag it.
- [ ] **Depth ranging** through `XR_META_environment_depth`, as the Spotter's `RangeFinder`.
- [ ] **Raspberry Pi radar bridge** (the real one, replacing `radar_sim.py`).
- [ ] **Wi-Fi and RF sensing** receiver work (needs no extra hardware).

## Quest build (needed to field anything)

- [ ] NDK and Gradle build of the HUD, deployed with `metavr app install`.
- [ ] **Multicast lock.** Without `WifiManager.MulticastLock`, Android drops
      multicast, so the TAK mesh would receive nothing on the Quest.
- [ ] **JNI platform layer:**
      - Camera2 passthrough frames (for stadiametric ranging and detection);
      - speech-to-text and text-to-speech;
      - Keystore for API keys.
- [ ] **Phone companion app** for position. Consider merging it with the DJI
      bridge: both run on the same phone, so one app could send its own
      position and the drone feed.
- [ ] **Stable device ID and callsign stored on the device.** `deviceUid()`
      is random on every run, so TAK sees a new user each launch.

## Jarvis (voice assistant)

- [ ] Claude client with streaming responses and the tool loop.
- [ ] Tools wired to `CommandRouter` (open apps, spot, drone spot, nav, TAK send).
- [ ] Push-to-talk voice in and spoken replies.
- [ ] Report templates filled from grid, time and spot: SALUTE, 9-line
      MEDEVAC, call for fire.

## Offline and GPS-denied operation

- [ ] **Offline maps:** MBTiles packages and prefetching an area of operations.
- [ ] **Dead reckoning from head tracking** when the external fix is lost,
      corrected by triangulation against known points.

## Security and hardening

- [ ] **Authenticate the UDP inputs.** The drone (47820), radar (47810) and
      phone (47800) ports accept anything from the local network. Add a
      shared key and an HMAC on each datagram, or tie them to the paired device.
- [ ] **Encrypted TAK mesh or TLS only.** The plain mesh exposes position and spots.
- [ ] **Sanity checks on received data:** bounds and rate limits on
      telemetry, so a malformed sender cannot flood the store.

## Interface

- [ ] **Overlay clutter.** In-view spot and drone markers draw over a
      main-view app (seen with the drone video and the map). Dim them or
      clip them to outside the panel.
- [ ] **Label overlap.** The drone label in view overlaps the clock and panel
      title; reuse the spot overlay's edge-label stacking.
- [ ] **Declutter presets** by phase (moving, halted, engaging), on top of
      the safety rules.
- [ ] **Directional audio alerts:** TAK alerts, radar contacts behind you,
      drone low battery.
- [ ] **Off-screen indicators:** an edge arrow for the drone when out of view
      (the spot overlay already has one).

## Housekeeping

- [ ] **`git init`, a `.gitignore` and a first commit.** The project is not
      under version control yet. CI only if you ask for it.
- [ ] **Protocol reference.** One document listing every port and message
      format: the phone position source, radar frames, drone telemetry and
      CoT types used.
- [ ] **Bridge build notes.** JDK 17 is in `~/.local/share/jdk-17.0.21.1+2`
      and the Android SDK is in `/opt/homebrew/share/android-commandlinetools`.
      Set `JAVA_HOME` and `ANDROID_HOME` before `./gradlew`.

## Known limitations (by design for now)

- **Flat ground.** Drone and dialled-range spots assume flat ground; there is
  no terrain model yet.
- **Simulator scene.** The radar simulator's scene turns with the head in the
  Meta XR Simulator.
- **Quest 3 hardware limits:** no thermal camera, poor low-light passthrough,
  displays wash out in sun, about 2 hours of battery, consumer build. This
  is a prototype and training platform. The software layer is meant to carry
  over to better hardware.
