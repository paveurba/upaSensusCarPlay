# Car-style directions on the driver display (plan, not started)

Goal: animated turn arrows with lane lines on the Volvo driver display, drawn by the app itself, like Skoda's
Virtual Cockpit shows them with CarPlay (Kodiaq 2022, MIB3). Written 2026-12-31 to come back to later.

## What works today (1.1.1-upa)

- Over the **USB cable** the driver display shows what the iPhone draws for it. **Settings > General > Driver display** picks
  one of the phone's three views: map with turn card (`maps:/car/instrumentcluster`), turn card only
  (`.../instructioncard`), map only (`.../map`). Tried in the car: all three work.
- Through a **wireless CarPlay adapter** in USB, CarPlay on the centre screen works, but the driver display stays empty.
  1.1.1-upa logs what is at the other end (`[session] the phone is ...`) and what it offers. Report still to be taken:
  connect through the adapter with navigation on, wait a minute, Stop, **Settings > Test > Save to USB**.
- The car's own CarPlay (`DiPO.exe`) never offers the iPhone a driver display at all. This receiver does.

## How Skoda does it

The car's own CarPlay asks the iPhone for **route guidance data** over iAP2 (Apple's accessory protocol), not for a
picture. The phone sends the maneuver type, distances, road names and lane guidance; the car draws its own graphics.

### The iAP2 messages

From open projects that use them in cars (cerary/mini-entrynav2-carplay-hud `include/iap2_rgd.h`, verified there against
a live capture). Not from Apple's specification, which is licensed.

| Message | ID | Direction |
|---|---|---|
| StartRouteGuidanceUpdates | `0x5200` | accessory to phone, param 0 = component ID (u16) |
| RouteGuidanceUpdate | `0x5201` | phone to accessory |
| RouteGuidanceManeuverUpdate | `0x5202` | phone to accessory |
| StopRouteGuidanceUpdates | `0x5203` | accessory to phone |
| LaneGuidanceInformation | `0x5204` | phone to accessory |

The accessory must declare them in IdentificationInformation (`0x1D01`): `0x5200`, `0x5203` in param 6 (sent),
`0x5201`, `0x5202`, `0x5204` in param 7 (received), and a **RouteGuidanceDisplayComponent** as param `0x1E` (30):

| Sub-param | Meaning | Value used by others |
|---|---|---|
| 0 | ComponentID (u16, unique among components; 0 and 1 are taken in `bluetooth.h`) | e.g. 2 |
| 1 | Name (UTF-8, NUL) | "Driver display" |
| 2 | MaxCurrentRoadNameLength (u16) | 64 |
| 3 | MaxDestinationNameLength | 64 |
| 4 | MaxAfterManeuverRoadNameLength | 64 |
| 5 | MaxManeuverDescriptionLength | 128 |
| 6 | MaxGuidanceManeuverCapacity | 10 |
| 7 | MaxLaneGuidanceDescriptionLength | 64 |
| 8 | MaxLaneGuidanceStorageCapacity | 8 |

Send `0x5200` only after identification is accepted (`0x1D02`) **and** authentication passed (`0xAA05`).

RouteGuidanceUpdate (`0x5201`): 1 state (0 none, 1 route set, 2 arrived, 3 loading, 4 locating, 5 rerouting,
6 proceed to route), 2 maneuver state, 3 current road, 4 destination, 5 ETA, 7 distance remaining (u32 m),
10 distance to next maneuver (u32 m), 11 the same as text, 12 its units (0 km, 1 mi, 2 m, 3 yd, 4 ft),
13 current maneuver list (u16 indexes, first = current), 14 maneuver count, 16/17/18 lane guidance index/total/showing.

RouteGuidanceManeuverUpdate (`0x5202`): 1 index (u16), 2 description, 3 **type** (u8), 4 road after the maneuver,
5 distance between maneuvers, 8 driving side (0 right-hand traffic, 1 left-hand), 9 junction type (1 roundabout),
10 junction element angles (i16 list), 11 exit angle (i16), 12 linked lane guidance index, 13 exit info.

Maneuver types: 0 no turn, 1 left, 2 right, 3 straight, 4 U-turn, 5 follow road, 6 enter roundabout, 7 exit roundabout,
8 off ramp, 9 on ramp, 10 end of navigation, 11 start route, 12 arrive, 13 keep left, 14 keep right, 15–17 ferry,
18 start with U-turn, 19 U-turn at roundabout, 20/21 left/right at end of road, 22/23 highway off ramp left/right,
24/25 arrive left/right, 26 U-turn when possible, 27 arrive end of directions, 28–46 roundabout exit 1–19,
47/48 sharp left/right, 49/50 slight left/right, 51–53 change highway (left/right).

LaneGuidanceInformation (`0x5204`): 1 index, 2 lane group (repeated: 0 position u16, 1 status 0 not good/1 good/2 preferred,
2 angles i16 list, 3 highlighted angle), 3 instruction text.

Apple Maps sends this. Google Maps does too according to other projects; Waze sends no usable data.

## Why it is harder in the Volvo

Drawing is easy: the app owns the driver display (`src/dim.h`, `src/plane.h`, 640 x 480 NV12 frames, of which
464 x 380 at x 88–552, y 34–414 are visible between the gauges). The **data** is the problem:

- Over the cable, the iAP2 link is the car's: `DiPO.exe` does it, and it does not ask for route guidance.
- Through an adapter, the adapter does the iAP2 with the phone. Nothing to be had there.
- The app's own iAP2 link exists only over the car's Bluetooth (`src/bluetooth.h`, a separate program
  `SensusCarPlayBluetooth.exe`), today used for wireless CarPlay. It has worked in a car up to authentication.

## The options

**A. The phone's turn card** (done: "Turn card" view). The phone's own picture; recent iOS puts lanes on it too.

**B. A second iAP2 link over Bluetooth, only for directions. Recommended first, as a test.**
While CarPlay runs over the cable, start the Bluetooth program in a "guidance only" mode: identify without wireless
CarPlay (no `0x5703`/`0x4301`, no component 24), with the route guidance messages and component above; after `0x1D02`
and `0xAA05` send `0x5200`. Unknown: whether iOS opens and keeps a second iAP2 link to the same car while CarPlay runs
over the cable, and whether it sends route guidance to an accessory that is not its CarPlay session.

1. **Test build:** only log every `0x52xx` message and its fields to the report (`bluetooth.txt`), draw nothing.
   One drive with Apple Maps navigating answers the question. Note in `bluetooth.h`: if the phone refuses
   identification (`0x1D03`) because of the new fields, retry without them, never fall back further.
2. **If data comes:** draw it. Parse in the Bluetooth program, pass a small struct through the shared area
   (`src/shared.h`, seqlock: odd while writing), paint in the receiver right before a frame goes to the display
   (`dim.h`, before `plane::draw` and the GL upload) as an opaque card, rendered once per change and copied per frame.
   Arrows and lane symbols as pre-rendered bitmaps (build time, PySide6 is already there), text from a glyph table
   made at build time from an open font (Latin incl. Latvian, Cyrillic), 4-bit alpha with run-length coding.
   Animation: slide/fade between maneuvers, a distance bar that fills while approaching.
3. Add it as a fourth choice under **Driver display**, e.g. "Car-style arrows", over the phone's map or on black.

**C. Make Volvo's CarPlay ask for route guidance.** Change `DiPO.exe` in memory, as the app already does for one
setting (see `docs/how-it-works.md`, section 7): add the component and messages to its identification and take the
`0x52xx` messages it receives. Needs taking `DiPO.exe` apart (the app's **Copy programs to USB** button copies it to a
stick). Large; only if B fails. Never put Volvo's files in the repository.

## Prior work to read

- cerary/mini-entrynav2-carplay-hud (BMW/MINI HUD from CarPlay route guidance, hooks the car's own iAP2): `include/iap2_rgd.h`,
  `src/carplay_shim.c` (adding the component), `src/hud_render.c` (maneuver types to arrows, roundabouts, distances).
- nbte-online/nbte-playnav (BMW NBT Evo: arrows on cluster and HUD, SVG arrow set incl. lanes).
- luka-dev/mib2q-carplay-rgi (VW/Audi MIB2: route guidance on the cluster; notes on which apps send what).
- shihabal3amri/DiPlay PR #47, chefranov/mhi2-au37x-carplay issue #25 (cluster views, `maneuverLayout`, adapters).

## Open questions

- Adapter report: does the adapter offer `altScreen`, open stream 111, refuse `showUI`? (1.1.1-upa logs all of it.)
- Car model and year for the pull request (klusekP/SensusCarPlay-Source#45).
- A unique package number before others install the app: E9, DB, E7, EB (klusekP), DA, 81 are taken; Volvo's own unknown.

## Wireless without a CarPlay adapter: an own USB Wi-Fi stick (the BMW CIC way)

wdijahah/bmw-cic-mmi does wireless CarPlay on the BMW CIC with a plain **USB Wi-Fi + Bluetooth stick**, not a CarPlay
adapter: TP-Link Archer T2UB Nano, chip Realtek **RTL8821CU** (other chips not supported). The head unit itself is the
wireless CarPlay receiver; the stick only gives it a radio. That project wrote all of it itself:

- a driver for the chip (`cpl/src/wireless/rtl8821c.c`, ~70 kB) with Realtek's firmware, and raw USB access on QNX
  (`cpl/src/cic/usb_rtl8821cu_qnx.c`, ~56 kB)
- a WPA2 access point (`cpl/src/wireless/ap_wpa2.c`), so the iPhone joins the head unit's own network
- a Bluetooth stack (`cpl/src/bt/`: HCI over USB, L2CAP, RFCOMM, SDP)
- an AAC decoder (`cpl/src/cic/aac_dec.c`, AAC-ELD): over Wi-Fi the iPhone does not send plain PCM

For the Volvo that would remove both problems of the app's own wireless way: the car's hotspot sits in a separate module
with odd routing (klusekP, SensusCarPlay-Source issue #14), and there is no sound because only PCM is offered.
The car's own Bluetooth already works (`src/bluetooth.h`), so only the stick's Wi-Fi would be needed.

What it would take on IHU 3.2 (Windows CE 7, ARM): raw USB access to an unknown device from our program (a USB client
driver, which normally means registry entries: check whether that can be done in RAM only, as everything else of the app
is), the chip driver and a WPA2 access point ported to it, an AAC(-ELD) decoder offered in `session.h`'s audio formats,
and the receiver listening on the stick's network. Weeks of work, not days, with an unknown at the first step (USB).

**Licence:** bmw-cic-mmi has no licence file (only a NOTICE and Realtek's firmware licence), so its code cannot be copied
into this GPL project without the author's permission. It can be read to learn how; ask the author before reusing code.
Realtek's firmware has its own redistribution licence (`LICENCE.rtlwifi-firmware.txt` there).

The user's current adapter is a wireless CarPlay dongle ("916f"): it does its own CarPlay session with the iPhone and,
in the user's car, does not pass the driver display on. A plain Wi-Fi stick as above is a different kind of device.
