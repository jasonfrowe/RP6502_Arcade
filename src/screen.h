#ifndef SCREEN_H
#define SCREEN_H

#include <stdbool.h>
#include <stdint.h>

#include "catalog.h"

void screen_init(void);
void screen_tabs(uint8_t section);
void screen_item(const item_t *it, uint8_t number, uint8_t of);
void screen_clock(void); // Looks whether it's another minute
void screen_facts(const item_t *it, uint8_t number, uint8_t of); // Only the last row, with the heart
void screen_say(const char *title, const char *about); // Instead of an item
void screen_ask(bool quit); // Whether to leave: STAY and QUIT, and which is chosen

#endif
