// Picocomputer Arcade: pick a game with a gamepad, and come back to pick another

#include <rp6502.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <unistd.h>

#include "catalog.h"
#include "covers.h"
#include "input.h"
#include "nfc.h"
#include "screen.h"
#include "sound.h"

// Without malloc(). The RIA has no more arguments than this.
void *__argv_mem(size_t size) {
    static char memory[512];
    return size <= sizeof(memory) ? memory : NULL;
}

static void sound(sound_t which) {
    if (!silent) sound_start(which);
}

static uint8_t section;
static uint8_t places[MAX_SECTIONS]; // Where one was in each

static item_t *item(void) {
    return &items[sections[section].list[covers_item()]];
}

static void show_item(void) {
    screen_item(item(), covers_item(), sections[section].count);
}

static void show_section(uint8_t to, uint8_t place) {
    section = to;
    if (section != FAVORITES) catalog_tidy(); // One that's let go stays there to be taken back, until one leaves
    screen_tabs(section);
    covers_show(section, place < sections[section].count ? place : 0);
    show_item();
}

static bool in_settings(void) {
    return section == games_end;
}

static uint8_t next_section(bool back) {
    uint8_t to = section;
    do {
        if (back) to = to ? to - 1 : section_count - 1;
        else to = to + 1 < section_count ? to + 1 : 0;
    } while (!sections[to].count);
    return to;
}

static void like(void) {
    item_t *it = item();
    bool before = it->favorite;
    catalog_like(it);
    if (it->favorite != before) sound(before ? SOUND_UNLIKE : SOUND_LIKE);
    screen_facts(it, covers_item(), sections[section].count);
    if (section != FAVORITES) catalog_tidy();
    screen_tabs(section); // The first one brings the section, and the last one takes it away
}

// ---- When nobody's there: the covers go by, of all sections. Any control brings back what was chosen ----

#define IDLE_MINUTE 3600 // Frames
#define IDLE_EACH 300

static bool idle;
static uint16_t idle_frames;
static uint8_t idle_section, idle_place, idle_left;

static void idle_section_begin(uint8_t to) {
    show_section(to, 0);
    idle_left = sections[section].count;
}

static void idle_next(void) {
    if (!idle) {
        idle = true;
        idle_section = section;
        idle_place = covers_item();
        idle_section_begin(section < OWN || in_settings() ? OWN : section);
        return;
    }
    if (--idle_left) {
        covers_move(1);
        show_item();
        return;
    }
    uint8_t to = next_section(false);
    idle_section_begin(to < OWN || to == games_end ? OWN : to);
}

// ---- Questions. They start on the one that does nothing, and Esc is that too: people press it to go back ----

enum { ASK_NOTHING, ASK_QUIT, ASK_FAVORITES, ASK_RECENT };

static uint8_t asking;
static bool yes;

static void ask(uint8_t what, bool to) {
    asking = what;
    yes = to;
    if (what == ASK_QUIT) screen_ask("Quit the Arcade?", "STAY", "QUIT", yes);
    else screen_ask(what == ASK_FAVORITES ? "Clear favorites?" : "Clear recent?", " KEEP", "CLEAR", yes);
}

// Doesn't return, unless it can't be started
static void start(const char *folder, const char *file, char **args) {
    nfc_close(); // Or the game would have it, and no card would work in there
    sound(SOUND_PLAY);
    for (uint8_t vsync = RIA.vsync; sound_frame(RIA.vsync - vsync);) {
        vsync = RIA.vsync;
        while (RIA.vsync == vsync) {}
    }
    // Its files are next to it: scores, music and such
    if (!*folder || !chdir(folder)) {
        // The firmware starts us again when it stops
        ria_attr_set(1, RIA_ATTR_LAUNCHER);
        ria_execv(file, args);
    }
    nfc_open();
    screen_say("It didn't start", "Is the USB drive still there?");
}

static void play(void) {
    static char *none[1];
    const item_t *it = item();
    catalog_remember(section, it);
    start(it->folder, it->file, none);
}

// ---- The menu of the game that's chosen ----

enum { PICK_FAVORITE, PICK_CARD, PICKS };

static bool choosing;
static uint8_t pick;

static void menu(uint8_t to) {
    choosing = true;
    pick = to;
    screen_menu(item(), nfc_present(), pick);
}

// ---- NFC cards: written here, and a tap starts a game as the button does. So one comes back here from it, which one
// wouldn't if the firmware started it. In a game it's the firmware that does: the Arcade's card is the way out of any ----

static const char *own_path = ""; // This program's

#define NO_READER_HELP "Is it plugged in? SET NFC 2 on the monitor finds a new one"

static bool carding; // The screen says what to do with a card
static bool for_arcade;
static bool looking; // At what's on them

static void card_say(const char *title, const char *about) {
    carding = true;
    screen_say(title, about);
    screen_hint("B  back");
}

static void card_hold(void) {
    static char about[72];
    strcpy(about, "For ");
    strncat(about, for_arcade ? "the Arcade" : item()->title, 30);
    strcat(about, ". It replaces what's on the card");
    card_say("Hold up a card", about);
}

static void write_card(bool arcade) {
    char *text = scratch;
    bool fits = true;
    for_arcade = arcade;
    if (arcade) {
        const char *colon = strchr(own_path, ':');
        // One that's installed is :NAME
        strcpy(text, "\"");
        strcat(text, colon && colon != own_path ? colon + 1 : own_path);
        strcat(text, "\"");
    } else {
        fits = catalog_card(text, NFC_TEXT, item());
    }
    if (!nfc_reader()) card_say("No card reader", NO_READER_HELP);
    else if (!fits || !nfc_write(text)) card_say("Can't be written", "Its file or folder has a name that's too long, or with accents");
}

static void look(void) {
    if (!nfc_reader()) {
        card_say("No card reader", NO_READER_HELP);
        return;
    }
    looking = true;
    card_say("Hold up a card", "It doesn't start the game");
    nfc_look();
}

// ---- The settings ----

static void change(void) {
    uint8_t which = setting_of(item());
    if (which == SETTING_CARD) {
        sound(SOUND_MOVE);
        write_card(true);
    } else if (which == SETTING_READ) {
        sound(SOUND_MOVE);
        look();
    } else if (which == SETTING_SOUND || which == SETTING_COVERS) {
        if (which == SETTING_SOUND) silent = !silent;
        else idle_minutes = !idle_minutes ? 1 : idle_minutes == 1 ? 5 : 0;
        catalog_save_settings();
        sound(SOUND_LIKE);
        catalog_describe_settings();
        show_item();
    } else if (*item()->genre) { // There are any
        sound(SOUND_MOVE);
        ask(which == SETTING_FAVORITES ? ASK_FAVORITES : ASK_RECENT, false);
    }
}

static void clear(void) {
    uint8_t which = asking == ASK_FAVORITES ? FAVORITES : RECENT;
    asking = ASK_NOTHING;
    catalog_clear(which);
    places[which] = 0;
    sound(SOUND_UNLIKE);
    catalog_describe_settings();
    screen_tabs(section);
    show_item();
}

// Cuts the next word off, which may be in quotes, as the firmware does
static char *next_word(char **at) {
    char *from = *at, *to, *word;
    bool quoted = false;
    while (*from == ' ') ++from;
    if (!*from) return NULL;
    for (word = to = from; *from && (quoted || *from != ' '); ++from) {
        if (*from == '"') quoted = !quoted;
        else *to++ = *from;
    }
    *at = *from ? from + 1 : from;
    *to = '\0';
    return word;
}

#define MAX_ARGS 8

static char path[MAX_PATH + 1]; // Of the program on a card

static void tapped(void) {
    static char *args[MAX_ARGS + 1];
    char *at = nfc_text, *name = next_word(&at);
    uint8_t n = 0;
    while (n < MAX_ARGS && (args[n] = next_word(&at))) ++n;
    args[n] = NULL;
    bool found = name && catalog_locate(path, name);
    nfc_beep(found);
    if (!found || catalog_same(path, own_path)) return; // Or we're here already
    uint8_t from;
    const item_t *it = catalog_find(path, &from);
    if (it) catalog_remember(from, it);
    char *slash = strrchr(path, '/');
    if (!slash) {
        start("", path, args);
        return;
    }
    // The folder of one at the root is the root: the name moves on, for the end of that
    char *file = slash + 1;
    if (slash == strchr(path, '/')) {
        memmove(file + 1, file, strlen(file) + 1);
        ++slash;
        ++file;
    }
    *slash = '\0';
    start(path, file, args);
}

// Says what a card has
static void tell(void) {
    char *at = nfc_text, *name = next_word(&at);
    bool found = name && catalog_locate(path, name);
    nfc_beep(found);
    if (!name) {
        card_say("Nothing for here", "There's no game on this card");
        return;
    }
    uint8_t from;
    const item_t *it = found ? catalog_find(path, &from) : NULL;
    char *slash = strrchr(name, '/');
    if (!found) card_say("Not on the drive", name);
    else if (catalog_same(path, own_path)) card_say("The Arcade", name);
    else if (it) card_say(it->title, name);
    else card_say(slash ? slash + 1 : name, *name == ':' ? "A program that's installed" : "It's on the drive, but not in the Arcade");
}

// True if the screen isn't the game's any more
static bool card_event(uint8_t frames) {
    switch (nfc_poll(frames)) {
    case NFC_TAPPED:
        if (looking) tell();
        else tapped();
        return looking || !nfc_present();
    case NFC_UNKNOWN:
        nfc_beep(false);
        if (looking) card_say("Nothing for here", "There's no game on this card");
        return looking;
    case NFC_REMOVE: card_say("Take the card away", "It stays as it is"); return true;
    case NFC_HOLD: card_hold(); return true;
    case NFC_FAILED: card_say("It didn't work", "Take the card away, and try it again or another one"); return true;
    case NFC_WRITTEN:
        nfc_beep(true);
        card_say("Card written", "Tap it at any time, in any game too");
        return true;
    default: return false;
    }
}

// Finds arcade.txt. The one that starts at power-on is installed in the RIA, is called ":ARCADE" and has no folder: it
// looks in /Arcade/, once the USB drive is there. (The tests give another folder.)
#define DRIVE_WAIT 600 // Frames

static void find_folder(int argc, char **argv) {
    char *rom = argc > 0 ? argv[0] : "";
    if (argc < 2 && *rom != ':') {
        char *slash = strrchr(rom, '/');
        char first = slash ? slash[1] : 0;
        if (slash) slash[1] = '\0';
        catalog_at(slash ? rom : "");
        if (slash) slash[1] = first;
        return;
    }
    const char *folder = argc < 2 ? "/Arcade/" : argv[1];
    if (catalog_at(folder)) return;
    screen_say("One moment", "Looking for Arcade/arcade.txt on the USB drive");
    for (uint16_t n = DRIVE_WAIT; n; --n) {
        uint8_t vsync = RIA.vsync;
        while (RIA.vsync == vsync) {}
        if (!(n & 15) && catalog_at(folder)) return;
    }
}

static bool any; // Any games

static void show_games(void) {
    if (any) show_item();
    else screen_say("No games", "arcade.txt says where they are. It's next to this program: see README.md");
}

int main(int argc, char **argv) {
    screen_init();
    screen_clock();
    covers_init();
    input_init();
    sound_init();
    nfc_open();
    if (argc > 0) own_path = argv[0];
    find_folder(argc, argv);
    catalog_load();
    any = section_count > OWN;
    catalog_settings(nfc_present());
    if (any) {
        uint8_t from = OWN, place = 0;
        catalog_recall(&from, &place);
        show_section(from, place);
    } else {
        show_games();
    }

    uint8_t vsync = RIA.vsync;
    for (;;) {
        if (any) covers_load();
        uint8_t frames = RIA.vsync - vsync;
        if (!frames) continue;
        vsync += frames;
        if (any) covers_frame(frames);
        sound_frame(frames);
        screen_clock();
        uint8_t action = input_read(frames);
        bool reader = nfc_reader();
        if (card_event(frames)) idle_frames = 0;
        // The way out of some games depends on it. It's only known after the first game is shown
        if (any && reader != nfc_reader() && !carding && !choosing && !asking) screen_facts(item(), covers_item(), sections[section].count);
        if (carding) {
            if (!action) continue;
            idle_frames = 0;
            nfc_cancel();
            carding = looking = false;
            sound(SOUND_MOVE);
            show_games();
            continue;
        }
        if (choosing && action) {
            idle_frames = 0;
            if (action == ACTION_PREVIOUS || action == ACTION_NEXT) {
                uint8_t picks = nfc_present() ? PICKS : 1;
                uint8_t to = action == ACTION_NEXT ? pick + 1 : pick - 1;
                if (to >= picks) continue;
                menu(to);
            } else if (action == ACTION_PLAY && pick != PICK_FAVORITE) {
                choosing = false;
                write_card(false);
            } else if (action == ACTION_PLAY || action == ACTION_BACK || action == ACTION_MENU || action == ACTION_LEAVE) {
                choosing = false;
                if (action == ACTION_PLAY) like();
                show_games();
                if (action == ACTION_PLAY) continue; // It has its own sound
            } else {
                continue;
            }
            sound(SOUND_MOVE);
            continue;
        }
        if (asking && action) {
            idle_frames = 0;
            if (action == ACTION_PLAY && yes) {
                if (asking == ASK_QUIT) return 0;
                clear();
                continue;
            }
            if (action == ACTION_LIKE || action == ACTION_MENU) continue;
            if (action == ACTION_PLAY || action == ACTION_BACK || action == ACTION_LEAVE) {
                asking = ASK_NOTHING;
                show_games();
            } else {
                bool to = action == ACTION_RIGHT || action == ACTION_NEXT;
                if (to == yes) continue;
                ask(asking, to);
            }
            sound(SOUND_MOVE);
            continue;
        }
        if (action == ACTION_LEAVE && !idle) {
            sound(SOUND_MOVE);
            ask(ASK_QUIT, false);
            continue;
        }
        if (!any) continue;
        if (!action) {
            idle_frames += frames;
            if (idle_minutes && idle_frames >= (idle ? IDLE_EACH : idle_minutes * IDLE_MINUTE)) {
                idle_frames = 0;
                asking = ASK_NOTHING;
                choosing = false;
                idle_next();
            }
            continue;
        }
        idle_frames = 0;
        if (idle) {
            idle = false;
            show_section(idle_section, idle_place);
        } else if (action == ACTION_BACK) {
            continue; // Nowhere to go
        } else if (in_settings() && (action == ACTION_PLAY || action == ACTION_LIKE || action == ACTION_MENU)) {
            if (action == ACTION_PLAY) change();
        } else if (action == ACTION_PLAY) {
            play();
        } else if (action == ACTION_LIKE) {
            like();
        } else if (action == ACTION_MENU) {
            sound(SOUND_MOVE);
            menu(PICK_FAVORITE);
        } else if (action == ACTION_LEFT || action == ACTION_RIGHT) {
            uint8_t before = covers_item();
            covers_move(action == ACTION_LEFT ? -1 : 1);
            if (covers_item() == before) continue;
            sound(SOUND_MOVE);
            show_item();
        } else {
            uint8_t to = next_section(action == ACTION_PREVIOUS);
            if (to == section) continue;
            places[section] = covers_item();
            sound(SOUND_SECTION);
            if (to == games_end) catalog_describe_settings();
            show_section(to, places[to]);
        }
    }
}
