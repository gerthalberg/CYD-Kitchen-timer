# Kitchen clock with four timers

A kitchen clock built on the **Guition JC4827W543C** (ESP32-S3 with a 4.3" 480×272 touch screen). It has four
independent countdown timers, a clock that sets itself over WiFi/NTP, an alarm through a small speaker, a
battery indicator and a thumb wheel for setting times. The firmware uses PlatformIO, the Arduino framework,
Arduino_GFX and LVGL 8. The enclosure is 3D printed in PETG.

The on-screen texts (date, labels) are in Danish. Everything else in the project is in English.

The whole project – firmware, enclosure design and documentation – was built with Claude from my idea and
specification.

<img src="docs/kitchen_clock.jpg" alt="The finished kitchen clock" width="600">

## Features

- **Main screen:** a clock bar (time, date, WiFi, battery and a settings gear) and four colour-coded timers in a
  2×2 grid. Each tile shows the remaining time and has start/pause and reset buttons.
- **Setting a timer:** tap a timer that is not running.
  - Quick picks **2, 5, 10 and 14 min** set the time and start the timer immediately.
  - A **drag dial** sets hours (0–24) or minutes (0–59). Each full turn covers the whole range of the selected
    field. Minutes overflow into hours like on a mechanical clock, and the maximum is 24:00.
  - The **thumb wheel** does the same as the dial: one detent is one minute or one hour.
- **Alarm:** the screen wakes up, the tile flashes and shows both the set time and the overrun (`+0:45`).
  The alarm beeps until you tap the tile.
- **Reset:** the first tap stops the timer and resets it to its set time. A second tap clears it to 00:00.
- **Settings (gear):** one global volume (0–10, stored in flash) with a test-alarm button. The thumb wheel also
  changes the volume here.
- **Clock:** NTP with the Danish time zone (`CET-1CEST,M3.5.0,M10.5.0/3`, automatic DST). The timers run on the
  ESP32's own clock, so they keep running if WiFi drops out.
- **Sleep:** the backlight turns off after 15 minutes without activity. The first touch (or a turn of the wheel)
  only wakes the screen and never triggers a button.
- **Battery indicator:** a rough estimate from a voltage divider. It turns red below about 20 % and is hidden
  when there is no battery.

Timers are deliberately not kept through a power loss. Only the volume is stored.

## Hardware

| Part | Notes |
|---|---|
| Guition JC4827W543C | ESP32-S3-WROOM-1-N4R8 (4 MB flash, 8 MB PSRAM), NV3041A QSPI display, GT911 touch, IP5306 charger/boost, I2S class-D amplifier |
| Speaker | 4 Ω, on the "Speak" connector (P7) |
| Li-ion/LiPo battery | 3.7 V single cell with a protection circuit, on connector P6 (JST 1.25 mm). The prototype uses 950 mAh, 48 × 32 × 8 mm |
| EC11 rotary encoder | Without push switch, 20 detents. Used as a thumb wheel |
| 2 × 100 kΩ (1 %) + 100 nF | Battery voltage divider |
| 10 × M3 heat-set inserts | 4 mm long, 5 mm OD |
| M3 screws | 4 × M3×6 for the board, 4 × M3×6 countersunk for the back cover, 2 × M3×6 for the encoder holder |

### Wiring

**EC11 thumb wheel on connector P4:**

| EC11 pin | P4 pin | GPIO |
|---|---|---|
| C (middle pin) | 1 | GND |
| A | 3 | IO17 |
| B | 4 | IO18 |

P4 pin 2 (3.3 V) is not used, because the firmware enables the ESP32's internal pull-ups. With this wiring the
firmware reads A on IO18 and B on IO17 to get the right direction. If your wheel runs backwards, build with
`-D ENCODER_REVERSE`. If it jitters, solder 10 nF from A to C and from B to C.

**Battery voltage divider on GPIO5:** the battery voltage is not routed to an ADC pin on this board (the ESP32
only sees the 5 V from the IP5306), so it is measured externally:

```
BAT+ (P6) ── R1 100 kΩ ──●── R2 100 kΩ ── GND (BAT−)
                         │
                         ├── 100 nF ── GND
                         │
                         └── GPIO5 (connector P2, pin 4)
```

The ADC on the prototype board read about 10 % high. This is corrected by `ADC_GAIN` in
[src/battery.cpp](src/battery.cpp), which was calibrated at one point (4.20 V). If you build your own, measure the
battery with a multimeter and adjust the factor. Leave out `-D BATT_ADC_PIN=5` in `platformio.ini` if you don't
fit the divider. The battery icon is then hidden.

## Building the firmware

1. Install [VS Code](https://code.visualstudio.com/) with the [PlatformIO](https://platformio.org/) extension.
2. Copy `include/secrets.example.h` to `include/secrets.h` and fill in your WiFi SSID and password.
   `secrets.h` is in `.gitignore`. Don't commit it.
3. Connect the board over USB-C and build and upload:

   ```sh
   pio run -t upload
   pio device monitor
   ```

All library and platform versions are pinned in `platformio.ini` (espressif32 6.12.0 / Arduino-ESP32 2.0.17,
Arduino_GFX 1.4.9, LVGL 8.4.0, TouchLib at a fixed commit).

USB-C goes straight to the ESP32-S3's built-in USB, so log output right after a reset can be lost while the
port re-enumerates.

**Options (build flags):**

| Flag | Effect |
|---|---|
| `-D BATT_ADC_PIN=5` | Enables the battery indicator (on by default) |
| `-D ENCODER_REVERSE` | Reverses the thumb wheel's direction |
| `-D SCREEN_TIMEOUT_S=20` | Shorter sleep timeout for testing (default 900 s) |

For a one-off build: `PLATFORMIO_BUILD_FLAGS="-DSCREEN_TIMEOUT_S=20" pio run -t upload`.

### Fonts

The fonts in `src/fonts/` are generated from Montserrat and FontAwesome (both from the LVGL package) with
[lv_font_conv](https://github.com/lvgl/lv_font_conv). The flash is only 4 MB, so they contain only the characters
that are used. To regenerate them (requires Node.js):

```sh
pio pkg install
bash tools/gen_fonts.sh
```

## Code overview

| File | Contents |
|---|---|
| `main.cpp` | Setup and main loop |
| `display.cpp` | Arduino_GFX, GT911 touch, LVGL drivers and screen sleep |
| `timers.cpp` | Timer model (`millis()`-based, independent of the UI) |
| `ui_main.cpp` | Main screen: clock bar and timer tiles |
| `ui_settings.cpp` | Timer settings: quick picks, fields and the drag dial |
| `ui_menu.cpp` | Settings menu (volume) |
| `ui_common.cpp` | Shared colours and buttons |
| `audio.cpp` | I2S tone generator (alarm and beep) |
| `settings.cpp` | Settings in NVS (Preferences) |
| `net_time.cpp` | WiFi and NTP |
| `battery.cpp` | Battery voltage and percentage |
| `encoder.cpp` | Interrupt-driven quadrature decoder for the EC11 |

## Enclosure

The enclosure was designed parametrically in Autodesk Fusion. It consists of:

- **Front part:** the screen sits 1.6 mm behind a chamfered frame. The board is screwed in from behind into
  heat-set inserts, so there are no visible screws at the front.
- **Back cover:** has a grille for the speaker, which plays backwards, and ribs that hold the battery. It is
  fastened with four countersunk M3 screws.
- **Thumb wheel:** 22 mm with a knurled rim, sticking out through a slot in the right side. It sits on the EC11,
  which is mounted on a small **encoder holder**.
- **SW1 button:** a printed push button in the top wall that operates the IP5306 power key. One press turns the
  clock on and a double press turns it off.
- **Foot:** a loose cradle that holds the clock leaning back 17°.

The printable parts are in [enclosure/](enclosure/) as STL and 3MF files. Each part is already oriented the way
it is printed:

| File | Part | Print orientation |
|---|---|---|
| `front_part` | Front part | front face down |
| `back_cover` | Back cover | outer face down |
| `encoder_holder` | Encoder holder | flat |
| `thumb_wheel` | Thumb wheel | flat |
| `sw1_button` | SW1 button | standing on the collar |
| `foot` | Foot | standing on its base |

`kitchen_clock_assembly.step` is the complete assembly, including the board and the encoder as reference
bodies. Use it to view or adapt the design in other CAD programs.

**Print settings:** PETG, 3–4 walls, 5 top and bottom layers. No supports are needed for any part when it is
printed in the orientation of the exported file.

**Assembly notes:**

- Press the inserts in carefully. The board standoffs are trimmed flush with the PCB body, so there is only about
  1 mm of material on one side.
- Shorten the EC11 shaft to 18 mm in total, measured from the bottom of the body, so it is flush with the wheel.
- Fit the SW1 button from the inside before mounting the board.
- Stick the battery to the back cover with double-sided foam tape, with Kapton tape on the side facing the PCB.
  Keep it clear of the charger chip and inductor next to the battery connector.

## Battery and charging

The IP5306 charges at up to about 1.8 A, and this can't be reduced. For a small cell (about 1000 mAh), charge from
a computer's USB port or a 5 V / 0.5–1 A charger, not a fast charger. Check the temperature during the first
charge.

The IP5306 turns its output off by itself when the load stays below about 45 mA for 32 s. The firmware keeps WiFi
out of power-save mode so the clock doesn't switch itself off while the screen is asleep.

## Known pitfalls

- The NV3041A panel only supports 0° and 180° rotation.
- TouchLib's `GT911::init()` returns 0 on success, so the firmware checks for the GT911 at I2C address 0x5D
  instead of using the return value.
- IO17/IO18 are UART1 on connectors P4/P5. Don't start `Serial1` on them, because the encoder uses them.

## License

This project is open for personal and other **noncommercial** use. You may not make money from it.

- **Firmware and code** (`src/`, `include/`, `tools/`, `platformio.ini`): the
  [PolyForm Noncommercial License 1.0.0](LICENSE).
- **Enclosure, photos and documentation** (`enclosure/`, `docs/`, this README): the
  [Creative Commons Attribution-NonCommercial-ShareAlike 4.0 International](LICENSE-hardware.txt) license
  (CC BY-NC-SA 4.0).

Contact the author if you want to use it commercially.

These licenses are not "open source" in the OSI sense, because they forbid commercial use.

**Third-party parts:** the generated fonts in `src/fonts/` are subsets of Montserrat and Font Awesome Free
(the font files are under the SIL Open Font License 1.1). LVGL (MIT), Arduino_GFX (BSD), TouchLib and the
Arduino-ESP32 core are downloaded by PlatformIO and keep their own licenses.
