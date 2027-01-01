#include "screen.h"

#include <string.h>
#include <time.h>

#include "font.h"
#include "nfc.h"
#include "xram.h"

enum { CLEAR, WHITE, GREY, AMBER, CYAN, DIM, BLACK, RED };
static const uint16_t text_colors[16] = {
    0, RGB(31, 31, 31), RGB(20, 21, 26), RGB(31, 22, 6), RGB(10, 25, 31), RGB(12, 13, 19), RGB(2, 1, 6), RGB(31, 9, 12),
};

enum { ROW_NAME, ROW_TABS, ROW_ABOUT, ROW_ABOUT_2, ROW_FACTS };

static uint8_t line[COLS * 2];

static void begin(void) {
    memset(line, 0, sizeof(line));
}

// The ends of the row are left free, as a TV may not show them
static uint8_t put(uint8_t x, const char *s, uint8_t n, uint8_t color) {
    for (; n && *s && x < COLS; --n, ++x) {
        line[x * 2] = *s++;
        line[x * 2 + 1] = color;
    }
    return x;
}

static void put_right(const char *s, uint8_t color) {
    uint8_t n = strlen(s);
    put(COLS - 1 - n, s, n, color);
}

// Black on amber, with a space at each end
static void put_chosen(uint8_t x, const char *s, uint8_t n) {
    line[(x - 1) * 2 + 1] = line[(x + n) * 2 + 1] = AMBER << 4;
    put(x, s, n, AMBER << 4 | BLACK);
}

static void show(uint8_t row) {
    xram0_write(XRAM(text[0]) + row * (COLS * 2), line, sizeof(line));
}

// ---- The title ----

static void draw_title(const char *s) {
    // In RAM, and then to the screen at once
    uint8_t *picture = (uint8_t *)scratch;
    _Static_assert(TITLE_H * TITLE_STRIDE <= SCRATCH, "The title's picture doesn't fit");
    uint16_t width = 0;
    uint8_t n = 0;
    for (; s[n]; ++n) {
        uint8_t c = (uint8_t)s[n] - 32;
        if (c >= FONT_COUNT) c = '?' - 32;
        if (width + font_advance[c] > 312) break;
        width += font_advance[c];
    }
    memset(picture, 0, TITLE_H * TITLE_STRIDE);
    uint16_t x = (320 - width) / 2;
    for (; n; --n, ++s) {
        uint8_t c = (uint8_t)*s - 32;
        if (c >= FONT_COUNT) c = '?' - 32;
        uint8_t columns = font_columns[c], shift = (x & 3) * 2;
        const uint8_t *from = font_data + font_at[c];
        uint8_t *to = picture + (TITLE_H - FONT_LINES) / 2 * TITLE_STRIDE + x / 4;
        for (uint8_t y = FONT_LINES; y; --y, to += TITLE_STRIDE) {
            uint8_t rest = 0;
            for (uint8_t i = 0; i < columns; ++i) {
                uint8_t b = *from++;
                to[i] |= rest | b >> shift;
                rest = shift ? b << (8 - shift) : 0;
            }
            if (rest) to[columns] |= rest;
        }
        x += font_advance[c];
    }
    xram0_write(XRAM(title), picture, TITLE_H * TITLE_STRIDE);
}

// ---- Text ----

// Two rows in the middle, broken between words. Who it's by takes the second
static void draw_about(const char *s, const char *by) {
    for (uint8_t row = ROW_ABOUT; row <= ROW_ABOUT_2; ++row) {
        if (*by && row == ROW_ABOUT_2) {
            uint8_t n = strlen(by);
            if (n > COLS - 5) n = COLS - 5;
            begin();
            uint8_t x = put((COLS - 3 - n) / 2, "By ", 3, DIM);
            put(x, by, n, GREY);
            show(row);
            break;
        }
        uint8_t n = 0, fits = 0;
        while (*s == ' ') ++s;
        for (;; ++n) {
            if (!s[n] || s[n] == ' ') fits = n;
            if (!s[n] || n == COLS - 2) break;
        }
        if (!fits) fits = n;
        begin();
        put((COLS - fits) / 2, s, fits, WHITE);
        show(row);
        s += fits;
    }
}

static char *number_to(char *to, uint8_t n) {
    if (n >= 100) *to++ = '0' + n / 100;
    if (n >= 10) *to++ = '0' + n / 10 % 10;
    *to++ = '0' + n % 10;
    *to = '\0';
    return to;
}

void screen_facts(const item_t *it, uint8_t number, uint8_t of) {
    char s[12];
    char *end = number_to(s, number + 1);
    *end++ = '/';
    number_to(end, of);
    uint8_t right = COLS - 3 - strlen(s); // The heart
    uint8_t room = right - (it->favorite || !it->folder ? 2 : 4);

    const char *facts[4] = {it->genre, it->year, it->players, ""};
    if (it->keyboard) {
        facts[1] = facts[2] = "";
        facts[3] = "Keyboard game";
    } else if (it->no_exit) {
        facts[3] = nfc_reader() ? "Exit: Arcade card" : "Exit: Alt+F4";
    }
    const char *const players = strcmp(facts[2], "1") ? " players" : " player";
    // If there's no room for all, some go: the year first. The last one stays
    const uint8_t going[] = {1, it->no_exit ? 2 : 0, it->no_exit ? 0 : 2};
    for (uint8_t n = 0;; ++n) {
        uint8_t width = 0;
        for (uint8_t i = 0; i < 4; ++i)
            if (*facts[i]) width += (width ? 3 : 0) + strlen(facts[i]) + (i == 2 ? strlen(players) : 0);
        if (width <= room || n == sizeof(going)) break;
        facts[going[n]] = "";
    }
    begin();
    uint8_t x = 1;
    for (uint8_t i = 0; i < 4; ++i) {
        if (!*facts[i]) continue;
        if (x > 1) x = put(x, " \xFA ", 3, DIM);
        x = put(x, facts[i], 20, i < 2 ? GREY : CYAN);
        if (i == 2) x = put(x, players, 8, CYAN);
    }
    put_right(s, DIM);
    // The heart, and until it's lit the button for it. A setting has none
    if (it->favorite) put(right, "\x03", 1, RED);
    else if (it->folder) put(right - 2, "Y \x03", 3, DIM);
    show(ROW_FACTS);
}

void screen_item(const item_t *it, uint8_t number, uint8_t of) {
    draw_title(it->title);
    draw_about(it->about, it->by);
    screen_facts(it, number, of);
}

void screen_say(const char *title, const char *about) {
    draw_title(title);
    draw_about(about, "");
    begin();
    show(ROW_FACTS);
}

static void show_centered(uint8_t row, const char *s, bool chosen) {
    uint8_t n = strlen(s), x = (COLS - n) / 2;
    begin();
    if (chosen) put_chosen(x, s, n);
    else put(x, s, n, GREY);
    show(row);
}

void screen_hint(const char *hint) {
    begin();
    put((COLS - strlen(hint)) / 2, hint, COLS, DIM);
    show(ROW_FACTS);
}

void screen_menu(const item_t *it, bool cards, uint8_t chosen) {
    draw_title(it->title);
    show_centered(ROW_ABOUT, it->favorite ? "Remove from favorites" : "Add to favorites", chosen == 0);
    if (cards) {
        show_centered(ROW_ABOUT_2, "Write an NFC card", chosen == 1);
    } else {
        begin();
        show(ROW_ABOUT_2);
    }
    begin();
    show(ROW_FACTS);
}

void screen_ask(const char *title, const char *no, const char *yes, bool chosen) {
    uint8_t n = strlen(no);
    draw_title(title);
    draw_about("", "");
    begin();
    if (chosen) {
        put(COLS / 2 - 3 - n, no, n, GREY);
        put_chosen(COLS / 2 + 3, yes, n);
    } else {
        put_chosen(COLS / 2 - 3 - n, no, n);
        put(COLS / 2 + 3, yes, n, GREY);
    }
    show(ROW_ABOUT_2);
    begin();
    show(ROW_FACTS);
}

// Two spaces between the sections. One by the heart and the gear, if they don't fit
static uint8_t tab_gap(uint8_t a, uint8_t b, bool tight) {
    return tight && (!sections[a].name[1] || !sections[b].name[1]) ? 1 : 2;
}

static uint8_t next_tab(uint8_t i) {
    do ++i;
    while (i < section_count && !sections[i].count);
    return i;
}

static uint8_t tabs_width(bool tight) {
    uint8_t width = 2, next;
    for (uint8_t i = next_tab(0xFF); i < section_count; i = next) {
        next = next_tab(i);
        width += strlen(sections[i].name);
        if (next < section_count) width += tab_gap(i, next, tight);
    }
    return width;
}

void screen_tabs(uint8_t section) {
    bool tight = tabs_width(false) > COLS;
    uint8_t width = tabs_width(tight);
    begin();
    if (width > COLS) {
        const char *name = sections[section].name;
        width = strlen(name);
        uint8_t x = (COLS - width) / 2;
        put(x - 3, "\x1B", 1, DIM);
        put(x, name, width, AMBER);
        put(x + width + 2, "\x1A", 1, DIM);
    } else {
        uint8_t x = (COLS - width) / 2 + 1, next;
        for (uint8_t i = next_tab(0xFF); i < section_count; i = next) {
            next = next_tab(i);
            const char *name = sections[i].name;
            uint8_t n = strlen(name);
            if (i == section) put_chosen(x, name, n);
            else put(x, name, n, GREY);
            if (next < section_count) x += n + tab_gap(i, next, tight);
        }
    }
    show(ROW_TABS);
}

void screen_clock(void) {
    static uint8_t shown = 0xFF;
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    if (t->tm_min == shown) return;
    shown = t->tm_min;
    begin();
    put(1, "PICOCOMPUTER", 12, AMBER);
    put(14, "ARCADE", 6, CYAN);
    if (t->tm_year >= 125) { // It has been set
        char s[6] = {'0' + t->tm_hour / 10, '0' + t->tm_hour % 10, ':', '0' + t->tm_min / 10, '0' + t->tm_min % 10, 0};
        put_right(s, GREY);
    }
    show(ROW_NAME);
}

// ---- All of it ----

static void place_text(uint8_t i, uint8_t row, uint8_t rows, uint8_t options, int16_t y, int16_t end) {
    mode1_config_t c = {
        .y_pos_px = y,
        .width_chars = COLS,
        .height_chars = rows,
        .xram_data_ptr = XRAM(text[0]) + row * (COLS * 2),
        .xram_palette_ptr = XRAM(text_palette),
        .xram_font_ptr = BUILT_IN,
    };
    unsigned at = XRAM(text_config[0]) + i * sizeof(c);
    xram0_write(at, &c, sizeof(c));
    xreg_vga_mode1(options, at, 1, y, end);
}

static void place_back(void) {
    // Violet at the top and the bottom, and black by the covers
    uint16_t colors[32];
    for (uint8_t i = 0; i < 32; ++i) colors[i] = RGB(i * 5 / 16, i / 8, i * 9 / 16);
    xram0_write(XRAM(back_palette), colors, sizeof(colors));
    RIA.addr0 = XRAM(back);
    RIA.step0 = 1;
    for (uint8_t y = 0; y < 240; ++y) {
        uint8_t c = y < COVER_Y ? (COVER_Y - 1 - y) / 2 : y < COVER_Y + COVER_H ? 0 : (y - COVER_Y - COVER_H) * 31 / 88;
        RIA.rw0 = c;
        RIA.rw0 = c;
    }
    mode3_config_t c = {
        .x_wrap = true,
        .width_px = 2,
        .height_px = 240,
        .xram_data_ptr = XRAM(back),
        .xram_palette_ptr = XRAM(back_palette),
    };
    xram0_write(XRAM(back_config), &c, sizeof(c));
    xreg_vga_mode3(MODE3_8BPP, XRAM(back_config), 0, 0, COVER_Y);
    xreg_vga_mode3(MODE3_8BPP, XRAM(back_config), 0, COVER_Y + COVER_H, 240);
}

void screen_init(void) {
    static const uint16_t title_colors[4] = {0, RGB(13, 12, 18), RGB(22, 21, 26), RGB(31, 31, 31)};
    xreg_vga_canvas(CANVAS_320X240);
    xram0_set(XRAM(title), 0, TITLE_H * TITLE_STRIDE);
    xram0_set(XRAM(text), 0, 5 * COLS * 2);
    xram0_write(XRAM(text_palette), text_colors, sizeof(text_colors));
    xram0_write(XRAM(title_palette), title_colors, sizeof(title_colors));
    place_back();
    mode3_config_t c = {
        .y_pos_px = TITLE_Y,
        .width_px = 320,
        .height_px = TITLE_H,
        .xram_data_ptr = XRAM(title),
        .xram_palette_ptr = XRAM(title_palette),
    };
    xram0_write(XRAM(title_config), &c, sizeof(c));
    xreg_vga_mode3(MODE3_2BPP, XRAM(title_config), 1, TITLE_Y, TITLE_Y + TITLE_H);
    place_text(0, ROW_NAME, 1, MODE1_4BPP, NAME_Y, NAME_Y + 8);
    place_text(1, ROW_TABS, 1, MODE1_4BPP | MODE1_8X16, TABS_Y, TABS_Y + 16);
    place_text(2, ROW_ABOUT, 3, MODE1_4BPP | MODE1_8X16, ABOUT_Y, ABOUT_Y + 48);
}
