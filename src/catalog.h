#ifndef CATALOG_H
#define CATALOG_H

#include <stdbool.h>
#include <stdint.h>

#define MAX_SECTIONS 10 // With the first two, which are always there, but may be empty
#define FAVORITES 0
#define RECENT 1
#define OWN 2 // The first of arcade.txt's
#define MAX_FAVORITES 60
#define MAX_RECENT 10
#define MAX_ITEMS 200
#define MAX_PATH 200

typedef struct {
    const char *folder; // Where the ROM is
    const char *file;   // Its name, with .rp6502
    const char *title, *about, *players, *genre, *year, *by; // "" if not known
    bool keyboard; // It can't do without one
    bool favorite;
} item_t;

typedef struct {
    const char *name;
    const uint8_t *list; // Of items[]
    uint8_t count;
} section_t;

extern item_t items[MAX_ITEMS];
extern section_t sections[MAX_SECTIONS];
extern uint8_t section_count;
extern bool silent; // arcade.txt says "sound: off"

bool catalog_at(const char *folder); // Where arcade.txt and info/ are. False if there's no arcade.txt, or not yet
void catalog_load(void);
void catalog_path(char *path, const item_t *it, const char *end); // info/NAME and the end, as ".cov"

bool catalog_like(item_t *it); // Makes it a favorite, or not. False if there's no room
void catalog_tidy(void);       // Takes those out of the section that no longer are

// What was played last
bool catalog_recall(uint8_t *section, uint8_t *item); // The item: within the section
void catalog_remember(uint8_t section, const item_t *it);

#endif
