# The Black Cat

A pixel-art Tamagotchi for two, on the Waveshare ESP32-S3-Touch-AMOLED-2.06 (410 × 502).
Each person has a character that lives on their own daily tasks and steps. When the two devices
are close, both characters show up together; when they are apart, they can send each other small gestures.

The characters come from a book my partner is writing. Its title has not been announced yet.

## Screenshots

The characters: Gad, Noah, Violet, Lyre and Sylvia (24 × 24 pixel art, scaled up on the device).

![The five characters](docs/images/characters.png)

| Home | Stats panel | Tasks | Together |
|---|---|---|---|
| ![Home](docs/images/home.png) | ![Stats panel](docs/images/home-stats-panel.png) | ![Tasks](docs/images/tasks.png) | ![Two characters together](docs/images/together-gad-violet.png) |

When the two devices are close, both characters show up on the Home. The sky follows the real sun and weather:

| Noon | Rain | Snow | Night |
|---|---|---|---|
| ![Noon](docs/images/sky-noon.png) | ![Rain](docs/images/sky-rain.png) | ![Snow](docs/images/sky-snow.png) | ![Night](docs/images/sky-night.png) |

Gestures from the partner, and the sealed letter on the anniversary:

| Messages | Gesture received | December 17 | Together |
|---|---|---|---|
| ![Messages](docs/images/messages.png) | ![Gesture received](docs/images/gesture-received.png) | ![Sealed letter](docs/images/dec17-sealed.png) | ![Noah and Lyre together](docs/images/together-noah-lyre.png) |

Each person also has a small web page to edit their tasks and see the partner's day.

## Shopping list

Everything needed for one pair (two devices, one per person):

| Item | Qty | Notes |
|---|---|---|
| Waveshare ESP32-S3 2.06inch AMOLED Touch Watch Development Board (ESP32-S3-Touch-AMOLED-2.06) | 2 | 2.06" AMOLED 410 × 502 (QSPI), touch, dual-core LX7, dual microphones, RTC, IMU (steps), Wi-Fi + BLE |
| 3.7 V LiPo battery, 400 mAh (4 × 27 × 28 mm) | 2 | Check whether your board listing includes it; if not, buy it separately. Only this size fits the case that comes with the board. Check the polarity (red on +) before plugging it in |
| USB-C data cable | 1 | For the first flash; later updates go over Wi-Fi |

Free online services:

- An MQTT broker with TLS and WebSocket (this project uses EMQX Serverless, free tier)
- Static hosting for the web page (this project uses Cloudflare Pages)
- Optional: Cloudflare Workers for the Discord bot

On the PC: Arduino CLI with the esp32 core 3.3.x, Visual Studio (C++) for the simulator, Python 3.

## Building it with Claude Code?

Start from an empty folder and paste these prompts one at a time. Wait for each step to work before the next one.

**1. Plan**

```text
I want to build a Tamagotchi for two people on two Waveshare ESP32-S3-Touch-AMOLED-2.06 boards.
Each person has a pixel-art character that depends only on their own daily tasks and steps
(one stat: happiness, no death, no punishment). The two devices can send each other gestures
from a fixed list, and when they are close (ESP-NOW) both characters appear on the home screen.
Write a short PRD first: goals, non-goals, screens (max 5 choices each), data model and the
smallest version that could ship. Do not write code yet.
```

**2. Simulator first**

```text
Set up a Windows simulator with LVGL 9.3.0 (same version as the Waveshare examples), 410 x 502.
Keep the game rules in plain C++ with no LVGL, covered by tests, and the UI in a separate folder
so the same code runs on the simulator and on the device. Start with the home screen and my
character sprites: I will give you my PNGs, write a script that converts them to C arrays.
```

**3. Device**

```text
Port the app to the ESP32-S3 with Arduino CLI (core 3.3.x, 16 MB flash, OPI PSRAM).
Save progress in two copies so a power loss never loses data. Put the processor to sleep
while the screen is off and add a battery log so we can measure before optimizing.
```

**4. Network**

```text
Connect the devices with MQTT over TLS using retained messages, so no backend is needed and
nobody has to be online at the same time. Add a static web page where each person edits their
task list and sees the partner's day read-only. Credentials live on the device, never in the code.
```

**5. Updates and review**

```text
Add signed over-the-air updates that install while charging and roll back if the new version
cannot reach the broker. Then review the whole project for security and data loss before
anything is shared.
```

## Project layout

- `app/` app code, the same for simulator and device
  - `core/` game rules (`gad_model`) and two-copy saves (`gad_storage`): no LVGL, testable on the PC
  - `ui/` LVGL screens: Home, Tasks, Stats, Messages, Settings, and the character
  - `gad_app.*` connects rules, saves and UI
  - `gad_platform.h` what each platform must provide (time, reading and writing saves)
- `sim/` Windows simulator files: `sim_main.cpp`, VS project link, setup script
- `tests/` game rule tests
- `simulator/` (not versioned) clone of `lv_port_pc_visual_studio`, LVGL pinned to v9.3.0 as in the Waveshare examples

## Simulator

```powershell
powershell -ExecutionPolicy Bypass -File sim\setup_simulator.ps1
```

Then open `simulator\LVGL.slnx` in Visual Studio, project `LvglWindowsSimulator`, x64, and start with F5.
The mouse works as touch: click = tap, drag = swipe.

Keys (with the simulator window focused):

| Key | Effect |
|---|---|
| S | +100 steps |
| W | +1,000 steps |
| H | one hour forward |
| N | jump to 4:00 the next day |
| R | delete the save and start over |

Simulator saves are in `%LOCALAPPDATA%\GadSimulator`.

Screenshot of the Home without opening a window (draws in memory and saves a BMP; uses a separate save):

```powershell
simulator\Output\Binaries\Debug\x64\LvglWindowsSimulator.exe --screenshot home.bmp [words]
```

## Pixel art

- Characters (24x24, in `art/characters`) and icons (12x12, in `art/icone`) are hand-drawn PNGs.
  Each character has 10 frames: `gad_idle_*`, `noah_*`, `violet_*`, `violet_dress_*`, `lyre_*`, `sylvia_*`
- `tools/sprite_to_c.py` converts the PNGs into `app/ui/sprites/sprite_*.cpp` (palette + one index per pixel)
- `app/ui/gad_character.cpp` scales the sprite up with sharp pixels and animates it (breathing, blinking, jump on tap)

To update a sprite after changing the PNGs:

```powershell
cd art\characters
python ..\..\tools\sprite_to_c.py mago gad_idle_0.png gad_idle_1.png gad_idle_2.png gad_idle_3.png gad_idle_4.png gad_idle_5.png gad_idle_6.png gad_idle_7.png gad_idle_8.png gad_idle_9.png
```

Then rebuild the simulator.

Font: Pixelify Sans (OFL license, in `art/fonts`), converted with `tools\make_fonts.cmd` into `app/ui/fonts`.

## Web page and MQTT

- `web/` static web page (no server of our own): talks to the MQTT broker over WebSocket
- `docs/protocollo-mqtt.md` topics and message format between the page and the devices
- `tools/dev_broker.py` local broker for testing, `tools/fake_device.py` fake device

Local test:

```powershell
python -m venv tools\.venv
tools\.venv\Scripts\python -m pip install amqtt paho-mqtt
tools\.venv\Scripts\python tools\dev_broker.py
```

In another terminal:

```powershell
python -m http.server 8765 --bind 127.0.0.1 --directory web
```

Then open `http://localhost:8765/?broker=ws://127.0.0.1:9001` (locally any password works).
User `admin` for the configuration; the other usernames are set in the admin area.

```powershell
tools\.venv\Scripts\python tools\fake_device.py d1
```

```powershell
tools\.venv\Scripts\python tools\fake_device.py d2 --gesture 1
```

## Firmware (ESP32-S3-Touch-AMOLED-2.06)

Builds without the board connected:

```powershell
powershell -ExecutionPolicy Bypass -File tools\build_firmware.ps1
```

The script copies `app/` into `firmware/gad/src/app`, generates `lv_conf.h` from `firmware/lv_conf.defaults`
and builds with arduino-cli (esp32 core 3.3.13; libraries: lvgl 9.3.0, GFX Library for Arduino 1.6.9,
SensorLib 0.3.1, XPowersLib 0.2.6, ArduinoJson 7.4.2).

Network (Wi-Fi, exact time, MQTT): copy `firmware/gad/secrets.example.h` to `firmware/gad/secrets.h`
and write there the device id (`d1`, `d2`, `d3`) and the shared part of the MQTT password
(the firmware adds the first digit from the id). Never commit `secrets.h`.
Wi-Fi networks are chosen on the device: Settings > Wi-Fi, with the on-screen keyboard (up to 4).
Without `secrets.h` the firmware still builds and stays offline.
To save battery the device connects in sessions (every 3 minutes, or right away for a gesture).

## Discord bot

`bot/` is a Cloudflare Worker (free plan): users link Discord from the web page
(Profile > Link Discord, then `/link` in the server) and can schedule tasks, check the status,
add words and send gestures. Up to 250 commands a day; nightly KV backup at 3:55.

```powershell
cd bot; npm install
npx wrangler login
npx wrangler kv namespace create KV    # put the id in wrangler.toml
npx wrangler secret put MQTT_PASS      # password of the MQTT user "bot"
npx wrangler deploy
node register.mjs                      # after setting the variables (see the file)
```

In the Discord developer portal, Interactions Endpoint URL = the Worker address. Details in `docs/protocollo-mqtt.md`.

## Tests

```powershell
tests\run_tests.cmd
```

```powershell
node web\protocol.test.js
```
