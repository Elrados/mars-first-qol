# Mars First QoL

Unofficial quality-of-life mod for **Mars First Logistics**: a speedometer and working lights to
attach, detailed settings for every controllable part, switching designs while driving, a balance
and thrust display, a mirror mode for the vehicle editor, and a switch for the speed limit.

*Deutsche Fassung: [README.de.md](README.de.md)*

**[Download the latest version](https://github.com/Elrados/mars-first-qol/releases/latest)**

> Not affiliated with or endorsed by Shape Shop, the developer of Mars First Logistics.

![Speedometer on a vehicle](docs/images/speedometer.jpg)

| Key | Function |
|-----|----------|
| **F1** | Switch to another saved design while driving |
| **F2** | Show balance and thrust (driving and editor) |
| **F3** | Mirror mode (editor) |
| **T** | Speedometer on / off (can be changed per part) |
| **L** | Lights on / off (can be changed per part) |

The mod uses the language of the game: English, German, French, Spanish, Italian, Brazilian
Portuguese, Dutch, Russian, Japanese, Simplified Chinese and Korean. All translations were written
by an AI (Claude) and have not been proofread by native speakers. Corrections are welcome.

## Installation

Tested only on Linux with Proton, with the Steam version of the game, build v202610030813. Windows
uses the same file, but **the mod has not been tested on Windows yet**. Feedback is welcome.

Back up your saves first. On Windows they are in
`%USERPROFILE%\AppData\LocalLow\Shape Shop\Mars First Logistics`.

### Windows

1. Close the game.
2. Download the zip from [Releases](https://github.com/Elrados/mars-first-qol/releases/latest) and unpack it.
3. In Steam, right-click the game → *Manage* → *Browse local files*.
4. Copy `version.dll` into that folder, next to `Mars First Logistics.exe`.

### Linux (Proton)

1. Copy `version.dll` into the game folder as above, or run `./install.sh` from the unpacked zip.
2. In Steam, right-click the game → *Properties* → *General* → *Launch options* and enter:

   ```
   WINEDLLOVERRIDES="version=n,b" %command%
   ```

   Without this, Proton ignores the file.

### Check, update, remove

- When the mod is running, F1 opens the design overview while driving, and `MarsFirstQoL.log` appears in the game folder.
- **Update:** replace `version.dll` while the game is closed.
- **Remove:** delete `version.dll` and `MarsFirstQoL.ini` (or run `./install.sh uninstall`). No original game file is changed.

No mod loader is needed. The mod has not been tested together with other mods.

## Speedometer and lights

Four new parts in the inventory under *Utilities*, unlocked from the start:

| Part | Price | Mass | |
|------|-------|------|--|
| Speedometer | 60 | 0.3 | needle and digits, readable in the dark |
| Small Headlight | 90 | 0.3 | compact, medium beam |
| Large Headlight | 240 | 0.8 | narrow beam, long range |
| Floodlight | 320 | 1.0 | wide beam, short range |

- **Speedometer:** speed, ground speed or climb rate; km/h, mph or m/s; end of scale 20–500; colour, tilt, on at start.
- While a speedometer is on, the speed is also shown in the bottom left corner, in the style of the fuel gauge. *Show on screen* in the settings of the part switches this off. With several speedometers, the first one that is on counts.
- **Lights:** toggle, hold or automatically on at night; brightness, range, beam width, colour, tilt.
- The keys can be changed for each part under *Configure controls*, like for any other part.

![Lights at night](docs/images/lights.jpg)

## Settings for all controllable parts

Vehicle editor (V) → *Configure controls* → click a part → **Settings**. A short explanation of the
selected setting is shown at the bottom of the screen.

| Part | Settings |
|------|----------|
| Servos, cylinders | Hold / toggle / step / follow input, speed, soft start, analog speed, limits, rest position and return speed, force |
| Wheels | Motor power, speed limit, throttle response, extra brake, cruise control, steering angle and speed, side grip, suspension, damping, invert drive or steering, magnet behaviour |
| Rockets | Hold / toggle, thrust, soft start, analog thrust |
| RCS | Thrust, pitch, roll, yaw |
| Electromagnet, gravity dampener | Toggle / hold, on at start |
| Drill, laser, horn | Hold / toggle |
| Ball dispenser | Interval, one per key press |
| Grappling hook | Winch speed |
| Relay, And, Not, sensor, switch | Normal / toggle / single pulse / blink, delays |

- **Copy to all alike** copies the values to all parts of the same group, for example all wheels.
- **Reset** restores the original behaviour.
- Undo, copying, vehicle slots and saves keep the values.

![Settings of a wheel](docs/images/settings.jpg)

## Speed limit

Main menu → *Settings* → *Game* → **Vehicle speed limit**. The game slows vehicles down to 162 km/h
on the ground (some wheels allow more) and 540 km/h in the air. Without the tick both limits are
gone; only a safety limit of 3600 km/h remains. It is on by default, applies to all saved games and
is kept in `MarsFirstQoL.ini` in the game folder. The height limit of the game stays.

## Switch designs while driving (F1)

Choose with the mouse, the arrow keys or a gamepad, or press 1–9 for the slot with that number. The
new vehicle appears in place of the old one. If parts are missing, the price is shown and nothing is
bought before you confirm. In the editor, F1 still opens the manual.

![Design overview](docs/images/switcher.jpg)

## Balance and thrust (F2)

| Symbol | Meaning |
|--------|---------|
| Quartered black and white circle | Center of mass, including cargo and fuel while driving |
| Small white ring | Center of mass without cargo |
| Orange arrows | Rockets: position, direction and strength (grey: off while others burn) |
| Orange ring on a dashed line | Center and axis of the total thrust |
| Line from the center of mass to the axis | Distance: green up to 0.03, yellow up to 0.1, red above. The longer it is, the more the thrust turns the vehicle |

The box at the top right shows the mass, the mass the thrust can lift, and where the center of mass
lies relative to the thrust axis. A distance of 1.00 is the width of one connector.

![Balance display](docs/images/balance.jpg)

## Mirror mode (F3)

Left/right, front/back and up/down can be switched on separately and combined. The slider moves a
plane away from the middle of the CPU.

- Attaching, pasting, removing, painting, keys, channels and all settings are repeated on the other side. Undo reverts both sides together.
- Servos get swapped keys and angles where they would otherwise not move symmetrically.
- Only changes made after switching it on are mirrored. Existing parts stay as they are.
- If parts are missing or there is no room, the original is still built and the display says so. Blocked parts are tried again later.

![Mirror mode](docs/images/mirror.jpg)

## Known limits

- **Without the mod**, saves and vehicles still load. The new parts are then horns and settings are
  ignored. If you save again without the mod, they are lost for good.
- **Multiplayer is untested.** Settings are not sent to other players, and players without the mod will probably see horns instead of the new parts.
- Light passes through walls and casts no shadows.
- After a game update the mod looks up everything it needs again. If something is missing, it switches itself off and writes the reason to `MarsFirstQoL.log`.

## Reporting a problem

Open an [issue](https://github.com/Elrados/mars-first-qol/issues) with the game version (bottom right
in the main menu), your system and the contents of `MarsFirstQoL.log`.

## Building

Needs MinGW-w64 and `make`, for example `sudo apt install g++-mingw-w64-x86-64 make`.

- `./build.sh` creates `build/version.dll`
- `./build.sh debug` adds a test server on 127.0.0.1 (for development only)
- `./package.sh` creates the release zip in `dist/`

Translations are in `src/lang/`; a missing line falls back to English. `python3 src/lang/check.py`
finds incomplete files. The models of the new parts are in `models/`.

The mod was developed with the help of Claude (Anthropic).

## Licence

[MIT](LICENSE). It covers the mod's own code and models. The screenshots show content of the game,
which belongs to its developer. The mod contains no game files.
