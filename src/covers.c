// The covers: the one in the middle, and the edges of its neighbours.
//
// There are three slots, each with its own plane, picture and palette. Places in the row are numbered, and place
// n is in slot n % 3: so a neighbour that becomes the middle one is there already. A slot gets a new picture only
// when its old one has left the screen.

#include "covers.h"

#include <fcntl.h>
#include <unistd.h>

#include "catalog.h"
#include "xram.h"

#define STEP 168 // From one cover to the next
#define PIECE 3840 // Bytes read at a time, between two frames
#define FRAME 255  // The color of the covers' edge

typedef enum { EMPTY, WAITING, READING, READY } state_t;

typedef struct {
    uint16_t place;
    uint8_t state;
    bool bright;       // As its palette is now
    uint16_t done;     // Bytes of the picture
} slot_t;
static slot_t slots[SLOTS];

static uint16_t middle;     // The place of the one in the middle
static int16_t offset;      // How far that is from the middle yet
static const uint8_t *list; // The section's
static uint8_t count;
static bool endless;        // The row goes round: with 3 or more
static uint8_t pulse;

static int fd = -1;
static slot_t *reading;

static uint8_t item_at(uint16_t place) {
    return endless ? place % count : place - MAX_ITEMS;
}

static bool exists(uint16_t place) {
    return endless || (place >= MAX_ITEMS && place < MAX_ITEMS + count);
}

static void clear_palette(uint8_t i) {
    xram0_set(XRAM(cover_palette[0]) + i * 512u, 0, 512);
}

static void set_palette(uint8_t i, bool bright) {
    RIA.addr0 = XRAM(cover_colors[0]) + i * 512u;
    RIA.step0 = 1;
    RIA.addr1 = XRAM(cover_palette[0]) + i * 512u;
    RIA.step1 = 1;
    for (uint8_t n = 0;; ++n) {
        uint16_t c = RIA.rw0;
        c |= (uint16_t)RIA.rw0 << 8;
        if (n == FRAME) c = RGB(20, 20, 24);
        // A third as bright: a quarter and an eighth
        if (!bright) c = ((c >> 2 & RGB(7, 7, 7)) + (c >> 3 & RGB(3, 3, 3) & ~0x20)) | 0x20;
        RIA.rw1 = c;
        RIA.rw1 = c >> 8;
        if (n == 255) break;
    }
}

static void put(uint8_t i, int16_t x) {
    xram0_write(XRAM(cover_config[0].x_pos_px) + i * sizeof(mode3_config_t), &x, sizeof(x));
}

static void stop_reading(void) {
    if (fd >= 0) close(fd);
    fd = -1;
    reading = NULL;
}

// Gives the slots what is to be seen from here, and moves them
static void arrange(void) {
    uint16_t nearest = middle;
    if (offset > STEP / 2) --nearest;
    if (offset < -STEP / 2) ++nearest;
    for (uint8_t n = 0; n < SLOTS; ++n) {
        uint16_t place = nearest - 1 + n;
        uint8_t i = place % SLOTS;
        slot_t *s = &slots[i];
        if (s->place != place) {
            if (reading == s) stop_reading();
            s->place = place;
            s->state = exists(place) ? WAITING : EMPTY;
            s->bright = false;
            clear_palette(i);
        }
        bool bright = place == middle;
        if (s->state == READY && bright != s->bright) {
            s->bright = bright;
            set_palette(i, bright);
        }
        put(i, (int16_t)(place - middle) * STEP + offset + (320 - COVER_W) / 2);
    }
}

void covers_init(void) {
    for (uint8_t i = 0; i < SLOTS; ++i) {
        mode3_config_t c = {
            .x_pos_px = 320,
            .y_pos_px = COVER_Y,
            .width_px = COVER_W,
            .height_px = COVER_H,
            .xram_data_ptr = XRAM(cover[0]) + i * COVER_SIZE,
            .xram_palette_ptr = XRAM(cover_palette[0]) + i * 512u,
        };
        unsigned at = XRAM(cover_config[0]) + i * sizeof(c);
        clear_palette(i);
        xram0_write(at, &c, sizeof(c));
        xreg_vga_mode3(MODE3_8BPP, at, i, COVER_Y, COVER_Y + COVER_H);
    }
}

void covers_show(uint8_t section, uint8_t item) {
    list = sections[section].list;
    count = sections[section].count;
    endless = count >= 3;
    // Far from 0, so that there's room to the left. An item's places are count apart
    middle = endless ? 30000 / count * count + item : MAX_ITEMS + item;
    offset = 0;
    stop_reading();
    for (uint8_t i = 0; i < SLOTS; ++i) slots[i].place = 0;
    arrange();
}

void covers_move(int8_t by) {
    if (!exists(middle + by)) return;
    middle += by;
    offset += by * STEP;
    if (offset > 2 * STEP) offset = 2 * STEP;
    if (offset < -2 * STEP) offset = -2 * STEP;
}

uint8_t covers_item(void) {
    return item_at(middle);
}

void covers_frame(uint8_t frames) {
    if (offset) {
        if (frames > 4) frames = 4;
        for (; frames; --frames) {
            int16_t step = offset / 5;
            if (!step) step = offset > 0 ? 1 : offset < 0 ? -1 : 0;
            offset -= step;
        }
        arrange();
    }
    // The frame around the one in the middle breathes
    ++pulse;
    uint8_t i = middle % SLOTS, up = pulse & 63;
    if (up > 31) up = 63 - up;
    slot_t *s = &slots[i];
    if (s->state == READY && s->bright) {
        uint16_t color = RGB(31, 12 + up / 2, 4 + up / 4);
        unsigned at = XRAM(cover_palette[0]) + i * 512u + FRAME * 2;
        xram0_write(at, &color, 2);
    }
}

// The one in the middle first
static slot_t *next_waiting(void) {
    slot_t *s = &slots[middle % SLOTS];
    if (s->state == WAITING) return s;
    for (uint8_t i = 0; i < SLOTS; ++i)
        if (slots[i].state == WAITING) return &slots[i];
    return NULL;
}

static void open_none(void) {
    if (fd >= 0) close(fd);
    fd = open("ROM:none.cov", O_RDONLY);
}

static bool read_colors(slot_t *s) {
    return fd >= 0 && read_xram(XRAM(cover_colors[0]) + (s - slots) * 512u, 512, fd) == 512;
}

bool covers_load(void) {
    static char path[MAX_PATH];
    if (!reading) {
        slot_t *s = next_waiting();
        if (!s) return false;
        const item_t *it = &items[list[item_at(s->place)]];
        if (it->folder) catalog_path(path, it, ".cov");
        fd = open(it->folder ? path : it->file, O_RDONLY);
        if (!read_colors(s)) {
            open_none();
            read_colors(s);
        }
        s->state = READING;
        s->done = 0;
        reading = s;
        return true;
    }
    uint8_t i = reading - slots;
    int n = read_xram(XRAM(cover[0]) + i * COVER_SIZE + reading->done, PIECE, fd);
    if (n > 0) reading->done += n;
    if (n <= 0 || reading->done >= COVER_SIZE) {
        slot_t *s = reading;
        stop_reading();
        s->state = READY;
        s->bright = s->place == middle;
        set_palette(i, s->bright);
    }
    return true;
}
