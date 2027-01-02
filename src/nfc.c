// https://picocomputer.github.io/pico.html#nfc-device-api

#include "nfc.h"

#include <fcntl.h>
#include <string.h>
#include <unistd.h>

#ifdef NFC_FAKE // The emulator has no reader: tests/fakenfc.c
int fake_open(void);
int fake_read(void *to, unsigned n);
int fake_write(const void *from, unsigned n);
#define open(name, flags) fake_open()
#define read(fd, to, n) fake_read(to, n)
#define write(fd, from, n) fake_write(from, n)
#define close(fd)
#endif

enum { CMD_WRITE = 1, CMD_CANCEL, CMD_READ, CMD_SUCCESS1, CMD_SUCCESS2, CMD_ERROR };
enum { RESP_READ = 1, RESP_WRITE, NO_READER, NO_CARD, CARD_INSERTED, CARD_READY };

#define WRITE_TIME 300 // Frames. The reader only buzzes when it fails, and doesn't tell
#define AWAY_TIME 30    // Frames without a card until it's really gone, and not just misread
#define HEAD 16        // Bytes of a card before its data

char *nfc_text;

static int fd = -1;
static uint8_t state;
static uint8_t away;
static bool listening; // The card that was there at first, or was written, isn't a tap

// What's read of a card, or to be written
static uint8_t card[HEAD + 4 + 7 + NFC_TEXT + 8];
static uint16_t card_size, card_left;
static uint8_t reading; // Bytes of the answer's head that are still to come, and one more

static uint16_t to_write;
static bool armed;
static uint16_t writing_for;

static void send(const void *from, uint16_t n) {
    const uint8_t *at = from;
    while (n) {
        int sent = write(fd, at, n);
        if (sent <= 0) return;
        at += sent;
        n -= sent;
    }
}

static void command(uint8_t c) {
    if (fd >= 0) send(&c, 1);
}

void nfc_open(void) {
    fd = open("NFC:", O_RDWR);
    state = away = 0;
    listening = armed = false;
    reading = 0;
    card_left = to_write = 0;
}

void nfc_close(void) {
    if (fd >= 0) close(fd);
    fd = -1;
}

bool nfc_present(void) {
    return fd >= 0;
}

bool nfc_reader(void) {
    return state > NO_READER;
}

void nfc_beep(bool good) {
    command(good ? CMD_SUCCESS1 : CMD_ERROR);
    if (good) command(CMD_SUCCESS2);
}

// ---- A card's data: blocks of a type, a length and that many bytes. Type 3 holds the messages, and FE is the end.
// The first message is the text: D1, 01, its length, 'T', the length of the language and that, and the text ----

static bool parse(void) {
    uint16_t at = HEAD, n;
    for (;;) {
        if (at + 2 > card_size || card[at] == 0xFE) return false;
        uint8_t type = card[at++];
        if (!type) continue;
        n = card[at++];
        if (n == 0xFF) {
            if (at + 2 > card_size) return false;
            n = (uint16_t)card[at] << 8 | card[at + 1];
            at += 2;
        }
        if (type == 3) break;
        if (n >= sizeof(card)) return false;
        at += n;
    }
    if (n < 5 || n > card_size - at) return false;
    const uint8_t *m = card + at;
    // A short record, without an ID, of a well-known type: what phones write too
    if ((m[0] & 0x1F) != 0x11 || m[1] != 1 || m[3] != 'T' || m[2] > n - 4) return false;
    uint8_t language = m[4] & 0x3F, size = m[2];
    if (language + 1 >= size) return false;
    size -= language + 1;
    if (size > NFC_TEXT) return false;
    const uint8_t *from = m + 5 + language;
    char *to = nfc_text = (char *)card; // It only gets shorter
    // UTF-16, as some apps write it: each letter has a zero, and there may be a mark in front
    bool wide = m[4] & 0x80;
    for (; size; --size, ++from)
        if (!wide || (*from && *from < 0x80)) *to++ = *from;
    *to = '\0';
    return to != nfc_text;
}

bool nfc_write(const char *text) {
    uint16_t n = strlen(text);
    if (!n || n > NFC_TEXT || fd < 0) return false;
    // Its names are UTF-8 on the card, and the same as ours only up to here
    for (const char *s = text; *s; ++s)
        if ((uint8_t)*s >= 0x80) return false;
    uint8_t *to = card + 4;
    *to++ = 3;
    uint16_t size = n + 7;
    if (size >= 0xFF) {
        *to++ = 0xFF;
        *to++ = size >> 8;
    }
    *to++ = size;
    *to++ = 0xD1;
    *to++ = 1;
    *to++ = n + 3;
    *to++ = 'T';
    *to++ = 2;
    *to++ = 'e';
    *to++ = 'n';
    memcpy(to, text, n);
    to += n;
    *to++ = 0xFE;
    size = to - card - 4;
    card[0] = CMD_WRITE;
    card[1] = 4; // The first page that's free to use
    card[2] = size;
    card[3] = size >> 8;
    to_write = size + 4;
    armed = false;
    card_left = reading = 0;
    writing_for = 0;
    // Asks where it is, in the next nfc_poll()
    listening = false;
    return true;
}

void nfc_cancel(void) {
    if (!to_write) return;
    to_write = 0;
    armed = false;
    command(CMD_CANCEL);
}

void nfc_look(void) {
    listening = state != CARD_READY;
    if (!listening && !reading && !card_left) command(CMD_READ);
}

static nfc_event_t arm(void) {
    armed = true;
    writing_for = 0;
    send(card, to_write);
    return NFC_HOLD;
}

nfc_event_t nfc_poll(uint8_t frames) {
    uint8_t b;
    if (fd < 0) return NFC_NOTHING;
    if (state != NO_CARD) away = 0;
    else if (away < AWAY_TIME) away += frames;
    if (away >= AWAY_TIME) {
        if (to_write && !armed) return arm();
        if (!to_write) listening = true;
    }
    if (to_write && !armed && !writing_for && state > NO_CARD) {
        writing_for = 1;
        return NFC_REMOVE;
    }
    if (armed && state > NO_CARD && writing_for < WRITE_TIME) {
        writing_for += frames;
        if (writing_for >= WRITE_TIME) return NFC_FAILED;
    }
    while (read(fd, &b, 1) == 1) {
        if (reading) {
            // Its length, and then the data: there may be more than there's room for
            if (reading == 3) card_left = b;
            else card_left |= (uint16_t)b << 8;
            if (--reading == 1) {
                reading = 0;
                card_size = 0;
                if (!card_left) return NFC_UNKNOWN;
            }
        } else if (card_left) {
            if (card_size < sizeof(card)) card[card_size++] = b;
            if (!--card_left) return parse() ? NFC_TAPPED : NFC_UNKNOWN;
        } else if (b == RESP_READ) {
            reading = 3;
        } else if (b == RESP_WRITE) {
            if (!armed) continue;
            to_write = 0;
            armed = false;
            return NFC_WRITTEN;
        } else {
            state = b;
            if (b == NO_CARD) {
                if (armed && writing_for) {
                    writing_for = 0;
                    return NFC_HOLD;
                }
            } else if (b == CARD_READY && listening) {
                listening = false;
                command(CMD_READ);
            }
        }
    }
    return NFC_NOTHING;
}
