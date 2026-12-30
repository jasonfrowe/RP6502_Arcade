// Short, quiet notes of the RIA's PSG: https://picocomputer.github.io/ria.html

#include "sound.h"

#include "xram.h"

#define CHANNELS 4 // Of the 8. They take turns, as a note may still ring when the next one starts
#define GATE 0x01
#define TRIANGLE 0x30

typedef struct {
    uint16_t freq; // Three times the hertz
    uint8_t duty, attack, decay, release_wave, pan_gate, reserved;
} channel_t;

typedef struct {
    uint16_t hertz; // 0: the end
    uint8_t decay;  // How fast it dies away, 0-15
    uint8_t frames; // Until the next
} note_t;

static const note_t move[] = {{660, 3, 1}, {0}};
static const note_t other_section[] = {{440, 3, 4}, {587, 4, 1}, {0}};
static const note_t like[] = {{784, 4, 5}, {1175, 7, 1}, {0}};
static const note_t unlike[] = {{587, 4, 5}, {392, 5, 1}, {0}};
static const note_t play[] = {{523, 5, 4}, {659, 5, 4}, {784, 5, 4}, {1047, 8, 8}, {0}};
static const note_t *const sounds[] = {move, other_section, like, unlike, play};

static const note_t *next;
static uint8_t wait;
static uint8_t channel;

void sound_init(void) {
    xram0_set(XRAM(psg), 0, sizeof(channel_t) * 8);
    xreg(0, 1, 0x00, XRAM(psg));
}

static void start_note(void) {
    // It falls to silence by itself. A new note needs the gate to go from 0 to 1: this one's was cleared a note ago
    channel_t c = {next->hertz * 3, 128, 0x60, 0xF0 | next->decay, TRIANGLE, GATE, 0};
    xram0_write(XRAM(psg) + channel * sizeof(c), &c, sizeof(c));
    channel = (channel + 1) % CHANNELS;
    RIA.addr0 = XRAM(psg) + channel * sizeof(c) + offsetof(channel_t, pan_gate);
    RIA.rw0 = 0;
    wait = next->frames;
    ++next;
}

void sound_start(sound_t sound) {
    next = sounds[sound];
    start_note();
}

bool sound_frame(uint8_t frames) {
    if (!next) return false;
    if (wait > frames) {
        wait -= frames;
    } else if (next->hertz) {
        start_note();
    } else {
        next = NULL;
    }
    return next;
}
