#ifndef XRAM_H
#define XRAM_H

// The map of XRAM. Structures and macros of the hardware are from https://picocomputer.github.io/vga.html

#include <rp6502.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define xreg_vga_canvas(...) xreg(0x1, 0x0, 0x00, __VA_ARGS__)
#define xreg_vga_mode1(...) xreg(0x1, 0x0, 0x01, 1, __VA_ARGS__)
#define xreg_vga_mode3(...) xreg(0x1, 0x0, 0x01, 3, __VA_ARGS__)
#define CANVAS_320X240 1
#define MODE1_4BPP 0x02
#define MODE1_8X16 0x08
#define MODE3_2BPP 0x01
#define MODE3_8BPP 0x03
#define BUILT_IN 0xFFFF

typedef struct {
    bool x_wrap;
    bool y_wrap;
    int16_t x_pos_px;
    int16_t y_pos_px;
    int16_t width_chars;
    int16_t height_chars;
    uint16_t xram_data_ptr;
    uint16_t xram_palette_ptr;
    uint16_t xram_font_ptr;
} mode1_config_t;

typedef struct {
    bool x_wrap;
    bool y_wrap;
    int16_t x_pos_px;
    int16_t y_pos_px;
    int16_t width_px;
    int16_t height_px;
    uint16_t xram_data_ptr;
    uint16_t xram_palette_ptr;
} mode3_config_t;

// RGB555, opaque. Each is 0-31.
#define RGB(r, g, b) ((uint16_t)((unsigned)(b) << 11 | (unsigned)(g) << 6 | 0x20 | (r)))

// The screen, from the top. A line has one mode for each of the 3 planes: the three covers take all of
// them, so there is no text beside a cover.
#define COLS      40
#define NAME_Y    2  // 8x8: the name, and the clock
#define TABS_Y    12 // 8x16: the sections
#define COVER_Y   32
#define COVER_W   160
#define COVER_H   120
#define TITLE_Y   154
#define TITLE_H   30
#define ABOUT_Y   186 // 8x16: two rows about it, and one with the players and so on
#define TITLE_STRIDE 80 // 320 pixels in 2 bits

#define SLOTS 3
#define COVER_SIZE ((unsigned)COVER_W * COVER_H)

typedef struct {
    uint8_t cover[SLOTS][COVER_W * (unsigned)COVER_H];
    uint16_t cover_palette[SLOTS][256];
    uint8_t title[TITLE_H * TITLE_STRIDE];
    uint8_t text[5][COLS * 2];
    uint8_t back[240][2]; // The background: a pixel a line, two wide so that the pointers stay even
    uint16_t back_palette[32];
    uint16_t title_palette[4];
    uint16_t text_palette[16];
    mode3_config_t cover_config[SLOTS];
    mode3_config_t back_config, title_config;
    mode1_config_t text_config[3];
    uint8_t keyboard[32];
    uint8_t gamepads[40];
    uint8_t psg[64];
    uint16_t cover_colors[SLOTS][256]; // As in the files: a neighbour's palette is darker
} xram_t;
_Static_assert(sizeof(xram_t) < 0xFE00, "Too much for XRAM");

#define XRAM(member) ((unsigned)offsetof(xram_t, member))

#endif
