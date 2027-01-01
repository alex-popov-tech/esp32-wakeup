<h1 align="center">Presence Wake Node</h1>

<p align="center">
  An ESP32 that notices you walking into the room, turns the TV on, switches it to the Mac's input<br>
  and wakes the Mac. It lives in a 3D-printed "field terminal" with a face of its own.
</p>

<p align="center">
  <img src="docs/img/hero.gif" width="720" alt="The wake node: a khaki field-terminal case with a green screen showing blinking eyes">
</p>

## What it does

My MacBook sits closed on its charger and uses the TV as its display. Starting work used to mean: find the remote, turn the TV on, pick the HDMI input, press a key on the keyboard. Now a 24 GHz radar sees me enter and the node does all three.

| | |
|---|---|
| **Presence** | HLK-LD2410C mmWave radar. It also sees someone sitting still, so the room doesn't "empty" while you read. |
| **TV** | Infrared, LG discrete codes: power **on** (never the toggle, which could switch a running TV off) and HDMI2. |
| **Mac** | The node is a Bluetooth keyboard. A lone Shift tap wakes a closed-lid Mac and does nothing on an awake one. |
| **Hours** | Only between 09:00 and midnight (NTP time, configurable). |
| **Screen** | 2.4" display with idle eyes, mini games and a live view of the wake sequence. |
| **Knob** | Click to run the wake sequence by hand, turn for Mac volume. |
| **Updates** | Over Wi-Fi once it's closed up. No cloud, no hub, no MQTT. |

## The wake sequence

```
EMPTY ──( radar high for 1 s )──▶ PRESENT ──▶ wake, if inside the time window
PRESENT ──( radar low for 10 min )──▶ EMPTY
```

The room has to be empty for ten minutes before it can trigger again, so stepping out for a coffee doesn't restart anything.

| At | Step |
|---|---|
| 0.0 s | IR: TV power on |
| 4.0 s | IR: HDMI2 (the TV ignores input commands while it boots) |
| 4.5 s | IR: HDMI2 again |
| 4.6 s | BLE: five Shift taps, 0.1 s apart (one tap can get lost while the Mac wakes) |
| about 5 s | Done |

If Bluetooth happens to be disconnected when the key is due, the node retries for 5 seconds before giving up. Every step is logged over serial and shown on the screen as it happens:

<p align="center"><img src="docs/img/wake.gif" width="320" alt="Wake screen: a list of steps with timers and a progress bar"></p>

## The screen

While someone is in the room the node shows its eyes, and every 40 to 110 seconds it plays something at random. When the room empties the eyes close, a slow snoring trace takes over and the backlight dims.

<table>
  <tr>
    <td align="center"><img src="docs/img/eyes.gif" width="250" alt="Idle eyes"><br><sub>Idle eyes</sub></td>
    <td align="center"><img src="docs/img/moods.gif" width="250" alt="Moods"><br><sub>Moods</sub></td>
    <td align="center"><img src="docs/img/manga.gif" width="250" alt="Manga moods (15 of them)"><br><sub>Manga moods (15 of them)</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="docs/img/characters.gif" width="250" alt="Eyes turn into characters and the clock"><br><sub>Eyes turn into characters and the clock</sub></td>
    <td align="center"><img src="docs/img/pong.gif" width="250" alt="Paddle duel, first to 3"><br><sub>Paddle duel, first to 3</sub></td>
    <td align="center"><img src="docs/img/bricks.gif" width="250" alt="Brick breaker, 3 lives"><br><sub>Brick breaker, 3 lives</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="docs/img/rain.gif" width="250" alt="Code rain"><br><sub>Code rain</sub></td>
    <td align="center"><img src="docs/img/glitch.gif" width="250" alt="Signal glitch that ends in a reboot"><br><sub>Signal glitch that ends in a reboot</sub></td>
    <td align="center"><img src="docs/img/sleep.gif" width="250" alt="Asleep: nobody in the room"><br><sub>Asleep: nobody in the room</sub></td>
  </tr>
</table>

The games are real matches played by the node against itself, so they go differently every time. These clips are rendered from the same drawing code that runs on the ESP32 (it has no Arduino dependency and compiles on a PC).

### Knob

| Action | Result |
|---|---|
| Click | Run the wake sequence now, ignoring the time window |
| Turn | Mac volume up / down |
| Hold | Next animation |
| Hold + turn | Screen brightness (remembered) |

## Hardware

| Part | Notes |
|---|---|
| ESP32 NodeMCU-32S, 38-pin | Classic ESP32: it needs Bluetooth LE and Wi-Fi together. PlatformIO board `esp32dev` |
| HLK-LD2410C | 24 GHz presence radar, only its OUT pin is used |
| 2.4" ST7789 SPI display, 240×320, with an EC11 encoder on the same board | |
| TSAL6400 | 940 nm IR LED |
| 2N3904 + 910 Ω + 43 Ω | LED driver: about 75 mA from 5 V |
| USB charger | Powers everything |

### Wiring

| Signal | ESP32 pin | Connection |
|---|---|---|
| IR transmit | GPIO4 | → 910 Ω → 2N3904 base. Emitter → GND. Collector → LED cathode. LED anode → 43 Ω → 5 V |
| Radar OUT | GPIO27 | LD2410C VCC → 5 V, GND → GND |
| Display SCK (SCL) | GPIO18 | Display VCC → **3V3**, GND → GND |
| Display MOSI (SDA) | GPIO23 | |
| Display CS | GPIO22 | |
| Display DC | GPIO21 | |
| Display RST | GPIO19 | |
| Display backlight (BLK) | GPIO32 | PWM |
| Encoder A / B | GPIO26 / GPIO25 | Internal pull-ups |
| Encoder push | GPIO33 | Active low |

The display pins are set in `platformio.ini` under `[tft]`, everything else in `include/config.h`.

## Build and flash

You need [PlatformIO](https://platformio.org/install/cli).

```sh
cp include/secrets.example.h include/secrets.h   # then fill in Wi-Fi and an OTA password
pio run -t upload                                # first flash, over USB
pio device monitor                               # serial log: s = status, l = log history
```

After that the box can stay closed:

```sh
pio run -e node_ota -t upload                    # over Wi-Fi, finds the board as wake-node.local
```

Then, once:

1. **Mac:** pair the Bluetooth keyboard called "Wake Node", and make sure macOS lets Bluetooth devices wake the computer.
2. **Radar:** set its range in the HLKRadarTool phone app so it covers the room and not the corridor. Mine is at 3 m with a 5 s unmanned duration.
3. **TV:** the codes in [`docs/ir-codes.md`](docs/ir-codes.md) are for LG, with the Mac on HDMI2. For another input change `TV_MAC_INPUT` in `src/ir.h`; another brand needs its own codes there.

### Settings

Everything lives in [`include/config.h`](include/config.h).

| Setting | Default | Meaning |
|---|---|---|
| `WINDOW_START_MIN` / `WINDOW_END_MIN` | 09:00 / 00:00 | Hours in which presence triggers a wake. May cross midnight |
| `TZ_INFO` | Europe/Kyiv | POSIX time zone string |
| `PRESENCE_DEBOUNCE_MS` | 1 s | Radar must report someone this long |
| `ABSENCE_TIMEOUT_MS` | 10 min | Radar must report nobody this long |
| `TV_BOOT_DELAY_MS` | 4 s | Pause between power on and the input command |
| `MAC_KEY_REPEATS` | 5 | Shift taps sent to the Mac |
| `SCREEN_ANIM_GAP_MIN_S` / `MAX_S` | 40 / 110 s | Pause between random animations |
| `SCREEN_SLEEP_DIM` | 0.35 | Backlight while the room is empty |
| `SCREEN_ROTATION` | 1 | 3 turns the picture upside down |

## Case

<table>
  <tr>
    <td><img src="docs/img/case-front.png" width="270" alt="Front view"></td>
    <td><img src="docs/img/case-left.png" width="270" alt="Left view"></td>
    <td><img src="docs/img/case-back.png" width="270" alt="Back view"></td>
  </tr>
</table>

Two prints, three colours each. Assembled it stands 104.5 mm wide, 60 mm deep and 54 mm tall: it leans back so the screen faces you on a desk, and stays low enough to sit under a TV.

| File | Part in the file | Colour |
|---|---|---|
| [`case/field_terminal_panel.3mf`](case/field_terminal_panel.3mf) | Front panel | khaki |
| | Panel color, black | black |
| | Panel color, green | green |
| [`case/field_terminal_shell.3mf`](case/field_terminal_shell.3mf) | Rear shell | khaki `#7d786c` |
| | Shell corner armor, Shell louvers | black `#2b2c2f` |
| | Shell back marks, Shell side lines | green `#35a04a` |

Both files are already oriented for printing: the panel face down, the shell standing on the side that meets the panel. The pictures above are renders of these two files, with a stand-in for the knob.

## How the screen code works

- [`include/fb.h`](include/fb.h) is a 320×240 frame buffer with 4 bits per pixel (16 greens, 38 KB) and its own small rasteriser: rounded rectangles, ellipses, arcs, polygons and a 5×7 font.
- [`include/acts.h`](include/acts.h) holds the animations and a director that picks what plays next.
- [`src/screen.cpp`](src/screen.cpp) splits the frame into 16×16 tiles, hashes them and sends only the ones that changed, so a still picture costs no SPI traffic and the eyes run at almost 60 fps.
- Drawing runs in its own task on core 0. The main loop on core 1 keeps the IR timing and the wake sequence to itself.

With Wi-Fi and Bluetooth both up there is about 70 KB of heap left, and the firmware takes 60% of a 1.9 MB OTA slot.

## Layout

```
platformio.ini            build, libraries, display pins
include/config.h          pins, timings, time window
include/secrets.example.h copy to secrets.h (git-ignored)
include/fb.h, acts.h      frame buffer and animations
src/main.cpp              presence state machine, wake sequence, knob
src/screen.{h,cpp}        screen task
src/ir.{h,cpp}            IR codes and sender
src/blekbd.{h,cpp}        Bluetooth keyboard
src/presence.{h,cpp}      radar input
src/timewin.{h,cpp}       Wi-Fi, NTP, time window
src/ota.{h,cpp}           updates over Wi-Fi
src/log.{h,cpp}           serial log with history
case/                     printable case
docs/ir-codes.md          LG codes
LICENSE, NOTICE           licences, see below
```

Built on [TFT_eSPI](https://github.com/Bodmer/TFT_eSPI), [ESP32Encoder](https://github.com/madhephaestus/ESP32Encoder), [IRremoteESP8266](https://github.com/crankyoldgit/IRremoteESP8266), [ESP32-BLE-Keyboard](https://github.com/T-vK/ESP32-BLE-Keyboard) and [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino).

## Licence

Free for any noncommercial use: build it, change it, share it. For commercial use, ask first.

| What | Licence |
|---|---|
| Firmware | [PolyForm Noncommercial 1.0.0](LICENSE) |
| Case models, pictures, documentation | [CC BY-NC 4.0](case/LICENSE) |

Nothing here may be used to train AI models or to build datasets for that. Details are in [`NOTICE`](NOTICE).
