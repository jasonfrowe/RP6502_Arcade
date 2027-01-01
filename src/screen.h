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
void screen_hint(const char *hint); // In the last row, after screen_say()
void screen_menu(const item_t *it, bool cards, uint8_t chosen); // Two rows, or only the first without an NFC reader
void screen_ask(const char *title, const char *no, const char *yes, bool chosen); // Each has as many letters

#endif
