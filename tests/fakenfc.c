// A reader for src/nfc.c, as the one in the firmware behaves. The test moves the card with fake_state and fills
// fake_tag; what's sent is in fake_sent, and a write with a card there is done at once.
#include <stdint.h>

volatile uint8_t fake_state = 4; // 3: no reader, 4: no card, 6: a card
volatile uint8_t fake_tag[200];
volatile uint16_t fake_tag_size;
volatile uint8_t fake_open_now, fake_writes, fake_bad, fake_written[200];
volatile uint8_t fake_good_beeps, fake_bad_beeps;

static uint8_t told, at, expect, armed, done, pending[200];
static uint16_t answer, got;

int fake_open(void) {
    fake_open_now = 1;
    told = done = armed = expect = 0;
    answer = 0;
    return 9;
}

static void finish(void) {
    if (!armed || fake_state != 6 || fake_bad) return;
    for (uint8_t i = 0; i < 200; ++i) fake_written[i] = pending[i];
    armed = 0;
    done = 1;
    ++fake_writes;
}

int fake_read(void *to, unsigned n) {
    uint8_t *b = to;
    (void)n;
    if (answer) {
        uint16_t i = fake_tag_size + 3 - answer--;
        *b = i == 0 ? 1 : i == 1 ? (uint8_t)fake_tag_size : i == 2 ? fake_tag_size >> 8 : fake_tag[i - 3];
        return 1;
    }
    finish();
    if (done) {
        done = 0;
        *b = 2;
        return 1;
    }
    if (told == fake_state) return 0;
    *b = told = fake_state;
    return 1;
}

int fake_write(const void *from, unsigned n) {
    const uint8_t *b = from;
    for (unsigned i = n; i; --i, ++b) {
        if (expect) {
            // The page, the length and the data
            if (at < 200) pending[at] = *b;
            if (++at == 2) got = *b;
            if (at > 3 && at == got + 3) {
                expect = 0;
                armed = 1;
            }
        } else if (*b == 1) {
            expect = 1;
            at = armed = 0;
        } else if (*b == 2) {
            armed = 0;
        } else if (*b == 3) {
            answer = fake_tag_size + 3;
        } else if (*b == 4) {
            ++fake_good_beeps;
        } else if (*b == 6) {
            ++fake_bad_beeps;
        }
    }
    return n;
}
