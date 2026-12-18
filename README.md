# Musy

A small handlebar display for a Honda Activa 4G that shows what's playing on your
Android phone and the next turn from Google Maps. Six keys control the music without
touching the phone.

The phone does the work (playing music, routing). Musy shows the result and sends key
presses back over Bluetooth Low Energy.

![Screens rendered on a PC](docs/screens.png)

## Hardware

| Part | Notes |
|---|---|
| ESP32-C3 Super Mini | USB-C, BLE 5 |
| 1.3" OLED, SH1106, I2C, 128 x 64 | 4-pin module (GND, VCC, SCL, SDA) |
| 6 tactile switches | PREV, PLAY, NEXT, VOL-, MODE, VOL+ |
| 12 V to 5 V buck converter | For running off the scooter |
| 3D printed case | Front shell, back plate, stem clamp |

### Wiring

| From | To ESP32-C3 |
|---|---|
| OLED VCC | 3V3 |
| OLED GND | GND |
| OLED SDA | GPIO 8 |
| OLED SCL | GPIO 9 |
| PREV key | GPIO 0 |
| PLAY key | GPIO 1 |
| NEXT key | GPIO 3 |
| VOL- key | GPIO 4 |
| MODE key | GPIO 10 |
| VOL+ key | GPIO 5 |

Each key goes between its GPIO and GND. The firmware turns on the internal pull-ups,
so no resistors are needed.

GPIO 8 and 9 are boot strapping pins. The OLED module's pull-ups hold them high,
which is what a normal boot needs, so this is fine. The on-board LED is also on
GPIO 8 and will flicker with screen updates.

### Power on the scooter

Use a 12 V to 5 V buck converter (with a 2 A inline fuse on the 12 V side) fed from a
wire that is live only with the key on, and connect its 5 V output to the board's 5V
pin or USB-C. Musy then starts with the ignition.

## Keys

| Key | Tap | Hold |
|---|---|---|
| PREV | Previous track | |
| PLAY | Play / pause | Voice ask (talk while held) |
| NEXT | Next track | |
| VOL- / VOL+ | Volume down / up | Repeats |
| MODE | Switch between music and directions | |

If a message popup is showing, the first key press only closes it.

## Screens

| Screen | When |
|---|---|
| Start-up | Power on, then "Looking for phone" until the app connects |
| Now playing | Default music view. Long titles scroll |
| Turn alert | Music view, when the next turn is under 200 m |
| Volume | 2 s after a volume change |
| Directions | MODE pressed while a route is running |
| No route | MODE pressed with no route |
| Message | 5 s after a notification |
| Ask | While voice input is running |
| Clock | After 60 s with nothing playing |

The screen dims between 19:00 and 06:00 once the phone has sent the time.

## Build and flash

Install [PlatformIO](https://platformio.org/install/cli) (or the VS Code extension), plug
in the board over USB-C, then:

```sh
cd firmware
pio run -t upload
pio device monitor
```

If the board doesn't show up for upload, hold BOOT, tap RESET, release BOOT, and try
again.

Settings (pins, timings, screen flip, pairing) are in `firmware/src/config.h`.

## Phone app

The Android companion app is not written yet. It needs to:

- read the current track from the active media session and send it with `M`
- send volume (`V`), time and battery (`T`)
- read Google Maps navigation notifications and send turns (`N`, `E`)
- forward chosen notifications (`G`)
- act on key presses (`K|play`, `K|next`, `K|vol+`, ...)

The full message list is in [docs/protocol.md](docs/protocol.md). Until the app exists,
you can drive Musy by hand from nRF Connect (steps at the end of that file).

## Previewing screens on a PC

`sim/` builds the same UI code for Linux or macOS and renders every screen to an image,
and runs a few checks on the key and message handling:

```sh
cd sim
make
open out/screens.png
```

It needs `g++`, `git` and Python with Pillow.

## Layout

```
firmware/        PlatformIO project for the ESP32-C3
  src/main.cpp     hardware setup and main loop
  src/app.*        which screen shows when, key handling
  src/model.*      parses messages from the phone
  src/ui.*         draws each screen
  src/arrows.*     turn arrows
  src/keys.*       debounce, hold and repeat
  src/ble_link.*   BLE service
  src/config.h     pins and timings
sim/             PC preview of the screens
docs/            BLE protocol
```
