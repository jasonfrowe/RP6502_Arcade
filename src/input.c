#include "input.h"

#include <stdbool.h>
#include <string.h>

#include "hidkeys.h"
#include "xram.h"

#define PADS 4
#define PAD_SIZE 10
#define PAD_CONNECTED 0x80

#define KEY(k) ((k) >> 3), (1 << ((k) & 7))
#define PAD(field, mask) (32 + (field)), (mask) // After the keyboard's 32 bytes

#define DELAY 24 // Frames until a held control repeats

typedef struct {
    uint8_t byte, mask, action;
    uint8_t repeat; // Frames, or 0: it doesn't
} control_t;

static const control_t controls[] = {
    {KEY(HID_KEY_ARROW_LEFT), ACTION_LEFT, 9},
    {KEY(HID_KEY_ARROW_RIGHT), ACTION_RIGHT, 9},
    {KEY(HID_KEY_ARROW_UP), ACTION_PREVIOUS, 0},
    {KEY(HID_KEY_ARROW_DOWN), ACTION_NEXT, 0},
    {KEY(HID_KEY_PAGE_UP), ACTION_PREVIOUS, 0},
    {KEY(HID_KEY_PAGE_DOWN), ACTION_NEXT, 0},
    {KEY(HID_KEY_TAB), ACTION_NEXT, 0},
    {KEY(HID_KEY_ENTER), ACTION_PLAY, 0},
    {KEY(HID_KEY_SPACE), ACTION_PLAY, 0},
    {KEY(HID_KEY_F), ACTION_LIKE, 0},
    {KEY(HID_KEY_M), ACTION_MENU, 0},
    {KEY(HID_KEY_ESCAPE), ACTION_LEAVE, 0}, // Only on the keyboard: from the couch there's no way back
    {PAD(0, 0x04), ACTION_LEFT, 9},        // D-pad
    {PAD(0, 0x08), ACTION_RIGHT, 9},
    {PAD(0, 0x01), ACTION_PREVIOUS, 0},
    {PAD(0, 0x02), ACTION_NEXT, 0},
    {PAD(1, 0x04), ACTION_LEFT, 9}, // Left stick
    {PAD(1, 0x08), ACTION_RIGHT, 9},
    {PAD(1, 0x01), ACTION_PREVIOUS, 0},
    {PAD(1, 0x02), ACTION_NEXT, 0},
    {PAD(2, 0x40), ACTION_PREVIOUS, 0}, // L1, R1
    {PAD(2, 0x80), ACTION_NEXT, 0},
    {PAD(2, 0x01), ACTION_PLAY, 0}, // A
    {PAD(3, 0x08), ACTION_MENU, 0}, // Start
    {PAD(2, 0x10), ACTION_LIKE, 0}, // Y
    {PAD(2, 0x02), ACTION_BACK, 0}, // B
};
#define CONTROLS (sizeof(controls) / sizeof(controls[0]))

static uint8_t now[36], before[36]; // The keyboard, and all gamepads' buttons together
static const control_t *held;       // The last one pressed
static uint8_t held_for;

static void read(void) {
    uint8_t pad[4];
    xram0_read(now, XRAM(keyboard), 32);
    memset(now + 32, 0, 4);
    for (uint8_t p = 0; p < PADS; ++p) {
        xram0_read(pad, XRAM(gamepads) + p * PAD_SIZE, 4);
        if (!(pad[0] & PAD_CONNECTED)) continue;
        for (uint8_t i = 0; i < 4; ++i) now[32 + i] |= pad[i];
    }
}

void input_init(void) {
    xram0_set(XRAM(keyboard), 0, 32);
    xram0_set(XRAM(gamepads), 0, PADS * PAD_SIZE);
    xreg(0, 0, 0x00, XRAM(keyboard));
    xreg(0, 0, 0x02, XRAM(gamepads));
    memset(before, 0xFF, sizeof(before)); // What was pressed to quit the last game isn't for us
}

uint8_t input_read(uint8_t frames) {
    uint8_t action = ACTION_NONE;
    read();
    const control_t *c = controls;
    for (uint8_t i = CONTROLS; i; --i, ++c) {
        if (now[c->byte] & ~before[c->byte] & c->mask) {
            held = c;
            held_for = 0;
            action = c->action;
            break;
        }
    }
    if (!action && held) {
        if (!(now[held->byte] & held->mask) || !held->repeat) {
            held = 0;
        } else {
            held_for += frames;
            if (held_for >= DELAY) {
                held_for = DELAY - held->repeat;
                action = held->action;
            }
        }
    }
    memcpy(before, now, sizeof(before));
    return action;
}
