#!/usr/bin/env bash
# Generates the project's LVGL fonts in src/fonts/.
# Requires Node.js. Run from the project root after `pio pkg install` (the font sources are in the LVGL package):
#   bash tools/gen_fonts.sh
# Optionally use LV_FONT_CONV=/path/to/lv_font_conv for a local installation.
set -euo pipefail

CONV=${LV_FONT_CONV:-"npx --yes lv_font_conv@1.5.2"}
SRC=.pio/libdeps/JC4827W543/lvgl/scripts/built_in_font
OUT=src/fonts
mkdir -p "$OUT"

# ASCII, degree sign, Danish letters ÅÆØ åæø
LATIN=0x20-0x7E,0xB0,0xC5,0xC6,0xD8,0xE5,0xE6,0xF8
# LV_SYMBOL_*: OK, CLOSE, SETTINGS, REFRESH, MUTE, VOLUME_MID, VOLUME_MAX, PLAY, PAUSE, STOP, LEFT,
# CHARGE, BELL, WIFI, BATTERY_FULL..EMPTY
SYMS=0xF00C,0xF00D,0xF013,0xF021,0xF026,0xF027,0xF028,0xF04B,0xF04C,0xF04D,0xF053,0xF0E7,0xF0F3,0xF1EB,0xF240-0xF244
# Digit fonts: space, + - 0-9 :
DIGITS=0x20,0x2B,0x2D,0x30-0x3A

text_font() { # name size
  $CONV --no-compress --bpp 4 --size "$2" \
    --font "$SRC/Montserrat-Medium.ttf" -r "$LATIN" \
    --font "$SRC/FontAwesome5-Solid+Brands+Regular.woff" -r "$SYMS" \
    --format lvgl --lv-include lvgl.h --force-fast-kern-format -o "$OUT/$1.c"
}
digit_font() { # name size
  $CONV --no-compress --bpp 4 --size "$2" \
    --font "$SRC/Montserrat-Medium.ttf" -r "$DIGITS" \
    --format lvgl --lv-include lvgl.h --force-fast-kern-format -o "$OUT/$1.c"
}

text_font font_ui_20 20
text_font font_ui_28 28
digit_font font_num_36 36
digit_font font_num_48 48
ls -l "$OUT"
