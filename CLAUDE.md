# Kitchen clock – 4 timers on a Guition JC4827W543

A kitchen clock with four independent timers and a clock that gets the time over WiFi/NTP.
It was designed in a conversation with the user (Dec 2026). This file is the project's specification,
hardware notes and enclosure notes. Keep it up to date whenever new decisions are made.

## Language convention

- **Talk to the user in Danish.**
- **Write everything else in English**: code, comments, identifiers, commit messages, documentation (including
  this file), and names in the Fusion model. The project is meant to be shared with others.
- The user is an experienced software engineer / IT architect and maker, so technical language is fine.

## Workflow

- Platform: **PlatformIO in VS Code, Arduino framework, Arduino_GFX + LVGL**.
- Claude Code runs on the user's Windows machine and may build (`pio run`), upload (`pio run -t upload`) and read
  the serial monitor (`pio device monitor`) on its own. Ask the user when something has to be looked at or
  pressed on the board.
- Work in small, testable steps (see "Milestones"). Get each step running on the board before starting the next.
- WiFi SSID and password live in `include/secrets.h`, which must **not** be committed (it is in `.gitignore`;
  `secrets.example.h` is the template).

## Functional specification

### Main screen (480x272, landscape)
- **Clock bar** at the top (approx. 50 px): time, date, WiFi icon, battery indicator and a gear for settings.
- **Four timers** in a 2x2 grid, named **Timer 1–4** (fixed names, no labels).
  Each timer has its own colour. A tile shows the remaining time, start/pause and reset.
- Tapping a timer that is not running opens the settings screen.

### Timer settings screen
- **Quick picks: 2, 5, 10 and 14 min.** One tap sets the time **and starts the timer immediately**,
  then returns to the main screen.
- **Two fields: hours (0–24) and minutes (0–59).** The selected field is highlighted.
- **Dial operated by dragging** (not by tapping individual values). The dial's scale follows the selected field:
  hours 0–24 or minutes 0–59 per full turn. The value snaps to whole numbers and is shown in large digits in the
  middle of the dial. Based on LVGL `lv_arc` plus custom logic.
- **Minute overflow:** dragging the minutes past 59 increments the hours by one (and vice versa when going
  backwards past 0), like a mechanical clock.
- **Maximum is 24:00.** At 24 hours the minutes are locked to 0.
- The Start button is disabled at 00:00. There is also a back button.
- Plan B if the dial disappoints in practice: `lv_roller`. The rest of the screen stays the same.

### Alarm
- When a timer reaches 0: **the screen turns on** (also from sleep), the tile **flashes** and the sound plays.
- The flashing tile shows **both the set time and the overrun time** (e.g. `14:00` and `+0:45`).
  The overrun counts up until the alarm is stopped.
- **One tap on the tile stops the alarm.**

### Sound
- External **4 Ω speaker** on the "Speak" connector (P7) via the on-board I2S class-D amplifier.
- **One global volume** in a small settings menu (gear in the clock bar), stored in flash (NVS/Preferences).

### Clock
- NTP over WiFi with the time zone `CET-1CEST,M3.5.0,M10.5.0/3` (automatic DST).
- The timers run on the ESP32's own clock and keep running if WiFi drops out.

### Power and screen
- The screen (backlight) turns off after **15 minutes of inactivity**. Timers keep running.
- While the screen is off, **the first touch only wakes the screen** and must not trigger a button.
- Timers do **not** need to survive a power loss. Only the volume (and possibly other settings) is stored.
- **Battery indicator** in the clock bar: an estimate is enough; it only needs to tell the user to recharge.
  The icon turns red below approx. 20 %. It is hidden when no battery is present.

### Thumb wheel (EC11 encoder)
- A **bare EC11** (no push switch) mounted as a **thumb wheel** in the right side of the enclosure (front view).
  Starting a timer is still done via touch.
- Intended use: **turning the wheel sets the time** on the settings screen, as an alternative to dragging the dial
  (same behaviour: the selected field changes, minute overflow into hours, max 24:00).
- **Decided with the user (23 Dec 2026):**
  - **Settings screen:** one detent = one unit in the selected field (1 minute or 1 hour), no acceleration.
  - **Settings menu (gear):** one detent = one volume step, with a beep at the new volume (like −/+).
  - **Main screen:** the wheel does nothing.
  - **Screen asleep:** turning the wheel only wakes the screen (like the first touch); the turn itself is
    discarded. Turning while awake counts as activity and keeps the screen awake.

## Hardware: Guition JC4827W543C

- ESP32-S3-WROOM-1-**N4R8**: **4 MB flash** (tight, so be careful with large fonts/images) and **8 MB octal PSRAM**.
- 4.3" IPS 480x272, driver **NV3041A over QSPI**. Touch: **GT911** (capacitive).
- Battery charger/boost: **IP5306** (power-bank chip) with battery connector "BAT" (P6).
- TF card reader, USB-C, WiFi, BLE.

### Pin assignment (from Guition's factory documentation)

| Function | GPIO |
|---|---|
| LCD QSPI CS / CLK | 45 / 47 |
| LCD D0 / D1 / D2 / D3 | 21 / 48 / 40 / 39 |
| LCD backlight | 1 |
| LCD TE | 0 (also BOOT) |
| Touch SDA / SCL | 8 / 4 |
| Touch INT / RST | 3 / 38 |
| I2S LRCLK / BCLK / DIN (speaker) | 2 / 42 / 41 |
| TF card CS / MISO / CLK / MOSI | 10 / 11 / 12 / 13 |
| UART1 TX / RX (connectors P4/P5) | 17 / 18 – **used for the EC11 encoder** |
| USB D+ / D- | 19 / 20 |
| **Connector P2** | 46, 9, 14, 5 – **GPIO5 used for battery voltage** |
| **Connector P3 (free)** | 6, 7, 15, 16 |
| Not available | 35–37 (octal PSRAM) |

ADC1 (usable together with WiFi): **5, 6, 7, 9**. 14–16 are ADC2 and can **not** be used while WiFi is active.

| Peripheral | Connection |
|---|---|
| Battery voltage divider | GPIO5 (P2 pin 4) |
| EC11 encoder | A → IO17 (P4 pin 3), B → IO18 (P4 pin 4), C → GND (P4 pin 1). Internal pull-ups. |
| Free for extensions | P3 (6, 7, 15, 16), IO9/IO14 on P2. P5 is parallel to P4, so IO17/18 are taken. |

### Display setup (Arduino_GFX), from Guition's example

```cpp
#define GFX_BL 1
Arduino_DataBus *bus = new Arduino_ESP32QSPI(
    45 /* cs */, 47 /* sck */, 21 /* d0 */, 48 /* d1 */, 40 /* d2 */, 39 /* d3 */);
Arduino_GFX *g = new Arduino_NV3041A(bus, GFX_NOT_DEFINED /* RST */, 0 /* rotation */, true /* IPS */);
Arduino_GFX *gfx = new Arduino_Canvas(480 /* width */, 272 /* height */, g);
```

### Starting point for platformio.ini (from Guition's LVGL example)

```ini
[env:JC4827W543]
platform = espressif32
board = esp32-s3-devkitc-1
framework = arduino
board_build.partitions = huge_app.csv
board_build.mcu = esp32s3
board_build.f_cpu = 240000000L
board_build.arduino.memory_type = qio_opi
board_upload.flash_size = 4MB
lib_deps =
    Arduino_GFX=https://github.com/moononournation/Arduino_GFX
    TouchLib=https://github.com/mmMicky/TouchLib
    lvgl/lvgl@^8.4.0
build_flags =
    -D BOARD_HAS_PSRAM
    -mfix-esp32-psram-cache-issue
    -I lib
```

Guition's example projects (including `lv_conf.h` and `touch.h`):
https://github.com/profi-max/JC4827W543_4.3inch_ESP32S3_board, under `Examples/Demo_VSCode_Platformio/`.
Consider pinning Arduino_GFX to a specific version/commit so API changes don't break the build.

## Known pitfalls

1. **NV3041A** needs colour inversion and byte swap, and **only 0° and 180° rotation work**.
2. **Only 4 MB flash.** Use `huge_app.csv`, few and small fonts, and no large images in the firmware
   (put them on the TF card if needed).
3. **The IP5306 switches off its 5 V output by itself** when the load is **below approx. 45 mA for 32 s**
   (power-bank behaviour). With the screen off and WiFi in power-save mode, the clock could switch off in the
   middle of a timer. Keep the current up on battery, e.g. with `WiFi.setSleep(false)`. **Verify on battery.**
4. **The battery voltage is not routed to an ADC pin on the board.** The ESP32 always sees 5 V from the IP5306
   boost converter. Hence the external voltage divider on GPIO5.
5. The audio amplifier is an I2S class-D (the documentation mentions both NS4168 and a MAX98357 clone).
   Both suit a 4 Ω speaker.
6. **USB-C goes straight to the ESP32-S3's built-in USB** (VID:PID 303A:1001, COM3), so `ARDUINO_USB_CDC_ON_BOOT=1`
   is required. Serial output right after boot is easily lost while the port re-enumerates after reset.
7. **TouchLib `GT911::init()` returns 0 on success** (without an RST pin). Don't rely on the return value; check for
   address 0x5D on I2C instead. `TOUCH_MODULES_GT911` must be in `build_flags`. Touch coordinates map directly to
   the screen at rotation 0 (no swapping/mirroring).
8. **IO17/IO18 are UART1 on P4/P5.** UART1 is not used (the serial monitor runs over USB-C), so they are free for
   the encoder – just make sure nothing starts `Serial1` on these pins.

## Battery indicator

- **Plan A:** I2C scan on the touch bus (SDA 8 / SCL 4) for an IP5306_I2C at **0x75**.
  **Result (20 Dec 2026):** only 0x5D (GT911) answered, so the IP5306 is not on the touch bus. **Plan B is used.**
- **Plan B (built):** voltage divider 2 × 100 kΩ from battery plus (connector P6) to **GPIO5** (ADC1), plus 100 nF
  in parallel with R2 (from GPIO5 to GND). Read with `analogReadMilliVolts()` × 2 and average over several readings.
  Li-ion: approx. 4.2 V = 100 %, approx. 3.4 V ≈ 0 %. It reads high while charging, which is acceptable.
- **Hardware status (22 Dec 2026):** the divider is soldered and **verified with a multimeter** (approximately half
  the battery voltage at GPIO5). The first attempt had C1 in the wrong place; it now sits correctly in parallel
  with R2.

### Voltage divider diagram (GPIO5)

```
  Connector P6 (BAT)
  ┌──────────┐   3.4–4.2 V
  │     BAT+ ├──────────────┐
  │          │              │
  │          │            ┌─┴─┐
  │          │            │R1 │ 100 kΩ (1 %)
  │          │            └─┬─┘
  │          │              │   1.7–2.1 V
  │          │              ●──────────┬──────────▶ Connector P2, pin 4 = GPIO5 (ADC1)
  │          │              │          │            (pin 1 = IO46 at the dot)
  │          │            ┌─┴─┐      ══╪══
  │          │            │R2 │      ══╪══  C1 100 nF (ceramic, in parallel with R2)
  │          │            └─┬─┘        │
  │     BAT− ├──┐           │          │
  └──────────┘  │           │          │
                └───────────●──────────●──── GND
                            ⏚
```

- **R1, R2:** 100 kΩ, preferably 1 % metal film. **C1:** 100 nF ceramic. Quiescent current approx. 20 µA (negligible).
- **P6:** seen from the back with the connector at the top (Guition's board layout), BAT− is on the left and
  BAT+ on the right.
- **GND:** BAT− is the board's GND (the IP5306 has nothing in the negative lead).
- Measure between the divider midpoint and **BAT−/GND**. If the midpoint shows the full battery voltage, R2's
  lower end is not connected to GND.
- **Enabled in firmware (23 Dec 2026):** `-D BATT_ADC_PIN=5` in `platformio.ini`.
- **ADC calibration:** the ESP32-S3 ADC reads about 10 % high on this board, even though eFuse calibration is
  present and used (pin 2315 mV uncorrected vs 2.10 V on the multimeter). `ADC_GAIN = 4200/4633` in
  `battery.cpp` corrects it, based on **one point** (4.20 V, battery full, USB connected). The user only needs an
  indication of when to charge, not an exact percentage, so one point is good enough. No further calibration.

## Milestones

1. **Hello world:** platformio.ini, screen on, text on screen, touch coordinates on the serial monitor.
2. **I2C scan** for 0x75 (battery plan A or B).
3. **LVGL running** with the main screen layout (clock bar + 2x2 timers, static data).
4. **WiFi + NTP**: real time and date in the clock bar.
5. **Timer logic**: four independent timers with start/pause/reset and quick picks.
6. **Settings screen** with fields and dial (drag, snap, minute overflow, max 24:00).
7. **Sound** via I2S: alarm tone and volume stored in flash.
8. **Alarm display**: flashing, overrun time, screen wakes up.
9. **Sleep**: backlight off after 15 min, first touch only wakes.
10. **Battery indicator**: enable `BATT_ADC_PIN=5`, calibrate against a multimeter, icon shows/hides and turns red.
11. **EC11 thumb wheel**: agree the behaviour with the user, then read the encoder on IO17/IO18 and use it.
12. **Final test in the enclosure and release** – the last steps before the clock is "done":
    - **Battery operation:** run on battery with the enclosure closed. Check that the clock does **not** switch off
      with the screen asleep (IP5306 low-load cut-off, pitfall 3) – leave it for at least 1 hour with a long timer
      running, and confirm the alarm still goes off.
    - **Battery on/off:** check that the SW1 push button turns the clock on (and off, IP5306: double press) from
      outside the enclosure.
    - **Charging:** charge via USB with the enclosure closed (computer USB port or 0.5–1 A charger, see "Battery").
      The battery icon should behave sensibly while charging and after unplugging.
    - **Full functional run-through** in the enclosure: all four timers, quick picks, dial and thumb wheel,
      alarm audible through the speaker grille at a sensible volume, sleep/wake, WiFi/NTP after a cold start.
    - **Clean-up:** remove debug output that is no longer needed, make sure `secrets.h` is not committed,
      update this file with the final state.
    - **Release:** commit and tag the firmware as `v1.0`. If the project is to be shared: an English `README.md`
      with photos, wiring, print settings and build instructions, plus exported STL/3MF files for the enclosure.

### Status (25 Dec 2026)

- Milestones 1–9 are done and tested on the board.
- **Milestone 10:** done. Enabled and calibrated at one point (4.20 V → reads 4197 mV, 99 %); an indication is
  all that is needed. The red icon below 20 % gets checked naturally when the battery runs down during the
  battery-operation test in milestone 12.
- **Milestone 11:** done (25 Dec 2026). `encoder.cpp`: interrupt-driven quadrature state table on IO17/IO18; a
  detent counts when the encoder is back at rest (A=B=1) after at least 3 of the 4 transitions. The direction
  ran backwards as wired, so the firmware uses **A = IO18, B = IO17** (the wiring is unchanged;
  `-D ENCODER_REVERSE` swaps back to A = IO17). The first "no reaction" was bad solder joints,
  not firmware. `Serial.setTxTimeoutMs(0)` in `setup()` keeps logging from blocking when no USB host is listening.
- **Milestone 12:** the hands-on tests with the enclosure closed passed on 25 Dec 2026. Code translated to English,
  `README.md` written. **License (decided with the user):** open but noncommercial – PolyForm Noncommercial 1.0.0
  for the code (`LICENSE`), CC BY-NC-SA 4.0 for the enclosure, photos and docs (`LICENSE-hardware.txt`).
  **Done 25 Dec 2026 (in Fusion):** the foot is now solid (the through-going triangular opening is filled), and
  every printed part is exported as STL + 3MF, oriented as printed, plus the whole assembly as one STEP file, to
  `enclosure/` (see "Exported files"). Photo of the finished clock at `docs/kitchen_clock.jpg` (rotated upright,
  cropped, metadata stripped).
  **Released as `v1.0` on 25 Dec 2026.**
- **Enclosure:** fully printed and assembled on 23 Dec 2026 – board, encoder and battery fitted; **everything fits**.
- **The project is finished.** All 12 milestones are done. Later changes are maintenance or new features.

### Repository and release

- **Public GitHub repo:** https://github.com/gerthalberg/CYD-Kitchen-timer (branch `main`, remote `origin`).
  Description and topics are set; the website field points to the `v1.0` release.
- **Release `v1.0`:** https://github.com/gerthalberg/CYD-Kitchen-timer/releases/tag/v1.0 – release notes plus
  all `enclosure/` files attached (STL, 3MF, STEP) and `kitchen_clock_enclosure_v1.0.zip`. If the enclosure files
  change, replace the attached files too (`gh release upload v1.0 <files> --clobber`). The release notes link to
  the README on `main` (https://github.com/gerthalberg/CYD-Kitchen-timer/blob/main/README.md), so the link always
  shows the newest README.
- **History:** the local history was squashed into one English commit before the first push, so the public
  history starts at "Kitchen clock v1.0".
- **Tagging rule (decided with the user):** after a **documentation-only** change (README, CLAUDE.md, photos,
  release notes, re-exported enclosure files with unchanged geometry), move `v1.0` to the newest commit and
  force-push the tag (`git tag -f -a v1.0 -m "Kitchen clock v1.0" HEAD` + `git push --force origin refs/tags/v1.0`).
  The release follows the tag. A change to the **firmware or the enclosure geometry** gets a new tag
  (`v1.1` …) and its own release instead.
- **Commit identity:** this repo's `user.email` is set to the GitHub noreply address so the user's private email
  never appears in public commits. Keep it that way.
- **Before every push:** check that `include/secrets.h` is not tracked or staged.
- The README and the repo description state that the whole project was built with Claude from the user's idea
  and specification.
- Tools: GitHub CLI is installed at `C:\Program Files\GitHub CLI\gh.exe` (logged in as the repo owner) and Git
  for Windows is 2.56.

### Decisions made along the way

- **Reset:** the first tap stops the timer and resets it to the set time (ready to start). A second tap clears
  it to 00:00.
- **Alarm stopped** → the timer shows the set time, ready to start again.
- **The alarm beeps until it is stopped** (no automatic timeout).
- When an alarm goes off, the UI switches to the main screen (an ongoing setting is discarded). The screen stays
  awake while an alarm is active.
- The settings screen opens with the timer's set time (or 0:00), with the minutes field selected.
- The dial: 60 min or 24 hours per turn, custom drag logic on top of an `lv_arc` that only displays.
- On sleep the UI switches to the main screen. The sleep timeout can be overridden for testing with
  `PLATFORMIO_BUILD_FLAGS="-DSCREEN_TIMEOUT_S=20"`.
- Fonts are generated with `tools/gen_fonts.sh` (Montserrat + FontAwesome symbols + æøå; digit fonts only 0-9 : + -).

### Code overview

`main.cpp` (loop), `display.cpp` (GFX, touch, LVGL driver, sleep), `timers.cpp` (model, millis-based),
`ui_main.cpp` (main screen), `ui_settings.cpp` (quick picks, fields, dial), `ui_menu.cpp` (volume),
`ui_common.cpp` (colours, buttons), `audio.cpp` (I2S tone generator), `settings.cpp` (NVS),
`net_time.cpp` (WiFi + NTP), `battery.cpp` (ADC, plan B).

Existing code may still contain Danish comments or identifiers – translate them to English when touching a file.

## EC11 thumb wheel – wiring

- **Bare EC11** without push switch, on connector **P4**: middle pin (C) → GND, **A → IO17, B → IO18**.
  3.3 V is not used (internal pull-ups). Debounce in software; if needed, add 10 nF from A and B to C.
- Mounted as a **thumb wheel**: axis perpendicular to the front, wheel parallel to the screen, and **a small part
  of the wheel's rim protrudes through a slot in the side wall** (right side, front view, upper half).
- Wheel **22 mm** diameter, knurled rim. With 20 detents per turn, approx. 3.5 mm per detent at the rim.

### EC11 wiring diagram (bottom view) – P4 connector

```
          EC11, BOTTOM VIEW                          Connector P4 (P5 is in parallel)
        ┌───────────────────┐                       ┌──────────────────────┐
        │                   ├── A ───────────────┐  │ 1  GND    ◄── C      │
 (SW) ┄┄┤                   │                     │  │ 2  3.3 V  (unused)   │
        │       EC11        ├── C ──────────────┐ └─►│ 3  IO17   ◄── A      │
 (SW) ┄┄┤   (shaft points   │                   │    │ 4  IO18   ◄── B      │
        │    away from you) ├── B ────────────┐ │    └──────────────────────┘
        └───────────────────┘                 │ │
                                              │ └──► P4 pin 1 (GND)
                                              └────► P4 pin 4 (IO18)
```

- **C is always the middle pin** of the 3-pin row; A and B are on either side of it.
- Pins are **bent 90°**, perpendicular to the side of the encoder body (to save height in the enclosure).
- **(SW)** = the two push-switch pins on the opposite side, and the two large mounting lugs: **not connected**.
- **3.3 V on P4 pin 2 is not used** – the ESP32-S3 internal pull-ups are enabled on IO17/IO18.
- Seen from the bottom, left/right is mirrored compared to datasheet (top) views, so the rotation direction is
  effectively a 50/50 guess. **If the count runs backwards, swap IO17/IO18 in software** – no re-soldering needed.
- **Test before soldering to the P4 cable:** with a multimeter in continuity mode, A–C and B–C should toggle
  between beep and silence while slowly turning the shaft. This also confirms which pin is C.
- **If the wheel jitters or skips detents:** solder a 10 nF capacitor from A to C and from B to C directly on the
  encoder pins. Usually software debouncing is enough.

## Battery

- **Type:** BAK-083046S-PACK (from a Garmin car GPS), 3.7 V LiPo, **950 mAh**, 2 wires, with built-in protection
  circuit ("PACK"). Measured approx. **48 × 32 × 8 mm**. The cell is fairly new (replaced by the user);
  the pouch is completely flat and tight. No datasheet found.
- **Connection:** connector P6 (JST 1.25 mm, 2-pin), **BAT− left / BAT+ right** seen from the back.
- **Mounting:** stuck to the **inside of the back cover** with **double-sided foam tape** (not hard glue or hot
  glue), held by four L-shaped ribs. The pouch must not be squeezed and needs approx. 1 mm clearance.
  **Kapton/insulation tape** on the side facing the PCB. Keep it away from the charger **U2 and inductor L2**
  next to the BAT connector (they get warm while charging). The battery lead must not get pinched when the
  enclosure is closed.
- **Charging (important):** the IP5306 can draw up to **1.8 A** from USB and the current can't be reduced
  (not the I2C version). That is approx. 2C for this cell, while typical cells of this type take 0.5C
  (approx. 475 mA) standard and max. 1C (estimate). **So charge from a computer's USB port or a 5 V / 0.5–1 A
  charger, not a fast charger.** Watch the temperature during the first charge: lukewarm is OK, warm is not.

## Enclosure

![Back of the board with the glued-on speaker](docs/board_back.jpg)

*Back of the JC4827W543 with the speaker glued on (file: `docs/board_back.jpg`).*

### Board facts relevant to the enclosure
- Board: 120 × 70.2 mm **over the mounting ears**; the PCB body between the ears is approx. **105.6 mm** wide.
  Active display area: 95.04 × 53.86 mm.
- 4 mounting holes on the ears, Ø3.2 mm (M3). Centre distance 112.6 × 62.1 mm (confirmed by test print).
- **Speaker** glued to the back, right of the ESP32 module (back view) and partly over the LCD flex cable;
  approx. **10 mm** high, plays **backwards** → grille in the back cover.
- Speaker lead (red/black, twisted) runs from P7 across the LCD connector (LCD1); don't pinch it or press on the
  connector latch.
- WiFi uses an **external antenna** (cable from the module's u.FL connector to a flat antenna under grey tape at
  the top left, back view). Keep metal away from it.
- **USB-C:** right side **seen from the back** = **left side seen from the front**.
- **BOOT and RST:** left side seen from the back = right side seen from the front, lower half. In the enclosure
  they sit behind the thumb-wheel side panel and are reachable **with the back cover removed**
  (the ESP32-S3 can normally upload over USB without BOOT).
- **SW1 = the battery on/off button** (IP5306 key) on the **top edge**, operated through the top wall by a printed
  push button. Its centre is **37.23 mm from the outer edge of the mounting ear** (BOOT/RST side); it is 4.7 mm wide.
- **TF card reader** on the bottom edge, slot in the bottom wall.

### Design
- Designed parametrically in **Fusion** (document `koekkenur` in "Default Project", hybrid design).
  Claude works on the model through the Fusion MCP connection (Python scripts against the Fusion API).
- **Front part + removable back cover, no snap fits.**
  - The screen sits behind a frame, **slightly recessed (1.6 mm)** with a **chamfered edge**.
  - **The board is screwed in from behind:** 4 × M3 through the board's mounting holes into **heat-set inserts** in
    standoffs in the front part. Smooth front without visible screws; the board stays in place when the back cover
    is removed. The glass is not clamped (0.4 mm air gap).
  - **The back cover** (battery stuck to the inside) is fastened with **4 × M3 into heat-set inserts**. The battery
    (P6) and encoder (P4) leads are long enough to remove the cover.
- The clock **stands on a table**, leaning back **17°**, in a loose cradle.
- **Print:** **PETG**, 3–4 walls, 5 top and bottom layers. **No supports needed for any part.**

### Fusion model as built (20–23 Dec 2026)

**Status 23 Dec 2026:** all parts printed and assembled; board, encoder and battery fit spot-on. Test prints
confirmed the hole spacing, screen opening (after moving it 3.5 mm up), USB-C opening, TF slot, depth, speaker
position relative to the grille and the SW1 hole position.

**Coordinate system:** the outer face of the front is Z = 0, the enclosure extends towards −Z. X/Y are **seen
from the front** (USB-C on the left, thumb wheel on the right). Origin = centre between the board's four
mounting holes.

**Components**
| Component | Contents / printing |
|---|---|
| Board (reference) | PCB (body 105.6 mm + ears), glass/display, blocks for speaker, USB-C, P1, BOOT, RST, SW1, TF, P2–P5, P6, P7 and battery. Reference only. |
| EC11 (reference) | Dummy of the encoder: body, M7 bushing, shaft, bent pins. Reference only. |
| Front part | Frame + side walls + standoffs. Printed face down. |
| Back cover | Flat lid with countersunk M3 holes, speaker grille (47 holes Ø2.5) and 4 L-ribs for the battery. Printed outer face down. |
| Encoder holder | Flat plate 12 × 40 × 2 mm, Ø7.2 for the M7 bushing, 2 × Ø3.4 and a cut-out for the lid standoff. Printed flat. |
| Thumb wheel | Ø22 × 3.5 mm, 36 grooves, D-hole. Printed flat. |
| SW1 button | Push button for the battery switch: collar + square shaft. Printed standing on the collar. |
| Foot | Loose cradle: seat, front lip, back support and strut, **solid** (no through-going opening). 80 mm wide. Printed standing on its base (as it stands on the table). |

**Important details and changes made during the design**
- **Board standoffs are trimmed** flush with the PCB body (inside the mounting ears), otherwise they collide with
  the edge of the PCB/display. Parameters `body_w` = 105.6 mm and `body_clearance` = 0.2 mm. Consequence: only approx.
  1 mm of material between the insert and the trimmed side – press the inserts in carefully.
- **The thumb wheel sits at the front** (just behind the front plate) and the EC11 body behind the holder.
  Wheel axis at X = `board_w/2 + clearance + panel_w + wall + wheel_protrusion − wheel_d/2` (≈ 68 mm), Y = `wheel_y` (10 mm).
- **The EC11 shaft is shortened:** the user's EC11 measures 27 mm from the bottom of the body to the top of the
  shaft. It is cut to **18 mm in total (9 mm off)** so the shaft top is flush with the wheel's front face.
  `enc_total` is a derived parameter that always shows the required length.
- **The EC11 pins are bent 90°.** The body sits `enc_pin_gap` = 1 mm in front of the back cover.
- **Encoder holder standoffs:** Ø8 mm (`holder_standoff_d`), 32 mm apart (`holder_standoff_dist`), 10 mm high
  (`enc_depth`, derived).
- **D-hole in the wheel** enlarged by 0.2 mm: `wheel_hole_d` = 6.3 mm, `wheel_hole_flat` = 4.7 mm.
- **Screen opening** moved 3.5 mm towards the top edge (battery-connector side) after a test print: `aa_off_y` = 3.5 mm.
- **SW1 hole:** first moved 2.5 mm away from the USB port after a test print, then moved back (the board was not
  fully seated during the first test), then set from a precise measurement: `sw1_edge` = 37.23 mm,
  `sw1_x` = `board_w/2 − sw1_edge` = 22.77 mm.
- **The foot is not screwed on:** at 17° the clock rests on its rear bottom edge, so a foot screwed to the lid
  could not hold it stably. The foot is therefore a **loose cradle** the clock stands in. Its back plate only goes
  up to Y = `foot_back_top` (−24 mm) so it doesn't cover the speaker grille.
- **Back cover standoffs:** 2 full-height ones in the right-hand panel (Y = ±30.6 mm) and 2 on the left that hang
  from the lid with a 45° cone underneath (printable without supports), at Y = ±`lid_boss_y` (22 mm).

**SW1 push button**
- The top wall has a **square hole** `btn_hole` = 3.6 mm, centred on the SW1 actuator (`sw1_z` = 1.9 mm behind
  the PCB back face), and on the inside a **1 mm deep recess** (`btn_recess_d`) around the hole. The recess edge on
  the board side is flush with the PCB back face; the other three sides extend `collar_margin` + `btn_clearance` beyond
  the hole.
- The button has a **collar** (6.6 mm wide, `collar_t` = 0.9 mm thick) that sits in the recess and keeps it captive,
  and a **square shaft** `btn_shaft` = 3.2 mm that runs through the hole and **protrudes 1 mm** (`btn_protrusion`).
- Fit it from the inside before the board is mounted.

**Screws and inserts (all M3; inserts 4 mm long, 5 mm OD, hole Ø4.5 × 5.5 mm deep in Ø10 standoffs)**
- Board → front part: 4 × M3 × 6 (through the 1.6 mm PCB + insert).
- Back cover → front part: 4 × M3 × 6 **countersunk** (2 mm lid with 90° countersink).
- Encoder holder → front part: 2 × M3 × 6.
- 10 inserts in total, plus the M7 nut that comes with the EC11.

**Key parameters (mm)**
| Parameter | Value | Note |
|---|---|---|
| front_t / glass_gap / disp_h / pcb_t | 1.6 / 0.4 / 5.0 / 1.6 | confirmed by test print |
| rear_clearance | 12.5 | PCB back face to lid (the speaker needs approx. 12.5) |
| wall / lid_t / outer_chamfer | 2.0 / 2.0 / 1.0 | wall, lid, outer chamfer |
| panel_w | 14 | extra width for the thumb wheel |
| opening_margin / opening_chamfer | 1.0 / 1.2 | screen opening = active area + margin |
| aa_off_x / aa_off_y | 0 / 3.5 | screen opening offset |
| insert_d / insert_depth / standoff_d | 4.5 / 5.5 / 10 | |
| wheel_d / wheel_t / wheel_protrusion / wheel_y | 22 / 3.5 / 2.5 / 10 | thumb wheel |
| enc_total (derived) / enc_bushing / enc_body_h | 18 / 7 / 6.5 | enc_bushing is an estimate |
| usb_y / sw1_x / tf_x | 6.1 / 22.77 / 18.5 | sw1_x derived from measured `sw1_edge` = 37.23 |
| spk_x / spk_y | 11.6 / −8.1 | speaker position |
| bat_x / bat_y / bat_w / bat_h / bat_t | −28.9 / 0 / 32 / 48 / 8 | battery |
| tilt / foot_w / foot_t / foot_back | 17° / 80 / 3 / 35 | foot |
| Total depth | approx. 23.1 | front part 21.1 + lid 2.0 |

**Known limitations of the model**
- **The foot profile is computed by a Python script** from the current values and does not follow automatically
  if `tilt`, the depth or the wall thickness changes. Ask Claude to regenerate it.
- **The speaker grille, battery ribs and the wheel's D-hole/grooves** are drawn numerically from the parameter
  values and do not move automatically if the related parameters change.
- The blocks in `Board (reference)` are estimates from photos/drawings (the speaker and TF blocks overlap slightly
  in the model – no significance).

**Exported files (`enclosure/`, 25 Dec 2026)** – each part oriented as printed, centred in X/Y, resting on Z = 0, mm:
| File | Part | Print orientation | Size X × Y × Z (mm) |
|---|---|---|---|
| `front_part.stl/.3mf` | Front part | front face down | 139.0 × 75.2 × 21.1 |
| `back_cover.stl/.3mf` | Back cover | outer face down, ribs up | 139.0 × 75.2 × 5.0 |
| `encoder_holder.stl/.3mf` | Encoder holder | flat | 12.0 × 40.0 × 2.0 |
| `thumb_wheel.stl/.3mf` | Thumb wheel | flat | 22.0 × 22.0 × 3.5 |
| `sw1_button.stl/.3mf` | SW1 button | standing on the collar | 6.6 × 5.0 × 3.0 |
| `foot.stl/.3mf` | Foot | standing on its base | 80.0 × 61.9 × 16.8 |
| `kitchen_clock_assembly.step` | whole assembly (incl. reference components) | model coordinates | – |

The foot was made solid rather than given separate end walls: printed on its base, the strut would form an
internal roof at only approx. 23° over an 80 mm long cavity, which would sag. Solid, the slicer's infill supports it.
Re-export after any change in Fusion (ask Claude – the export script orients the parts automatically).
