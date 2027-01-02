#ifndef CATALOG_H
#define CATALOG_H

#include <stdbool.h>
#include <stdint.h>

#define MAX_SECTIONS 10 // With the first two, which are always there, but may be empty. The settings come after them
#define FAVORITES 0
#define RECENT 1
#define OWN 2 // The first of arcade.txt's
#define MAX_FAVORITES 60
#define MAX_RECENT 10
#define MAX_ITEMS 200
#define MAX_PATH 200

typedef struct {
    const char *folder; // Where the ROM is. NULL: it's a setting, and the file is its cover in our own ROM
    const char *file;   // Its name, with .rp6502
    const char *title, *about, *players, *genre, *year, *by; // "" if not known
    bool keyboard; // It can't be played without one
    bool no_exit;  // It's played with a gamepad, but can't be left with one
    bool favorite;
} item_t;

typedef struct {
    const char *name;
    const uint8_t *list; // Of items[]
    uint8_t count;
} section_t;

extern item_t items[]; // And the settings, from MAX_ITEMS on
extern section_t sections[MAX_SECTIONS + 1];
extern uint8_t section_count;
extern uint8_t games_end; // The section after the last of arcade.txt's: the settings
extern bool silent; // From arcade.txt, until it's changed in the settings
extern uint8_t idle_minutes; // Until the covers go by. 0: they don't

enum { SETTING_CARD, SETTING_READ, SETTING_SOUND, SETTING_COVERS, SETTING_FAVORITES, SETTING_RECENT, SETTINGS };
#define setting_of(it) ((uint8_t)((it) - items) - MAX_ITEMS)

// For a file's text here, and for the title's picture on its way to the screen: never both at once
#define SCRATCH 2400
extern char scratch[SCRATCH];

bool catalog_same(const char *a, const char *b); // But for upper and lower case
bool catalog_at(const char *folder); // Where arcade.txt and info/ are. False if there's no arcade.txt, or not yet
void catalog_load(void);
void catalog_path(char *path, const item_t *it, const char *end); // info/NAME and the end, as ".cov"

bool catalog_like(item_t *it); // Makes it a favorite, or not. False if there's no room
void catalog_tidy(void);       // Takes those out of the section that no longer are

void catalog_settings(bool cards); // Adds the section. With those for NFC cards, or without
void catalog_describe_settings(void); // As they are now
void catalog_save_settings(void);
void catalog_clear(uint8_t section); // FAVORITES or RECENT

// For an NFC card: /folder/file, without the drive, so that it's found on any. In quotes, as names may have spaces
bool catalog_card(char *to, uint16_t size, const item_t *it);
// The program of such a path, and its section
const item_t *catalog_find(const char *path, uint8_t *section);
// The path with the drive that has it. False if none does
bool catalog_locate(char *to, const char *path);

// What was played last
bool catalog_recall(uint8_t *section, uint8_t *item); // The item: within the section
void catalog_remember(uint8_t section, const item_t *it);

#endif
