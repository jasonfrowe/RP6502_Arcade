#ifndef NFC_H
#define NFC_H

#include <stdbool.h>
#include <stdint.h>

// The Picocomputer's NFC reader. While it's open here the firmware starts no card by itself, so it must be closed
// before a game starts: then a tap of the Arcade's card works in the game.

#define NFC_TEXT 240 // The longest text, without its end

typedef enum {
    NFC_NOTHING,
    NFC_TAPPED,  // A card with a text: it's in nfc_text
    NFC_UNKNOWN, // A card with something else on it, or nothing
    NFC_REMOVE,  // To write: first the card that's there must go
    NFC_HOLD,    // To write: now a card may come
    NFC_WRITTEN,
    NFC_FAILED,  // It tries again with the next card
} nfc_event_t;

extern char *nfc_text; // Until the next nfc_ call

void nfc_open(void);
void nfc_close(void);
bool nfc_present(void); // A machine with the device. It may be without a reader
bool nfc_reader(void);
nfc_event_t nfc_poll(uint8_t frames); // Once a frame

bool nfc_write(const char *text); // On the next card. False if it can't be written
void nfc_cancel(void);
void nfc_look(void); // The card that's there is a tap too, and not only the next one

void nfc_beep(bool good);

#endif
