// Picocomputer Arcade: pick a game with a gamepad, and come back to pick another

#include <rp6502.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <unistd.h>

#include "catalog.h"
#include "covers.h"
#include "input.h"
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

#define IDLE_AFTER 3600 // Frames: a minute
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
        idle_section_begin(section < OWN ? OWN : section);
        return;
    }
    if (--idle_left) {
        covers_move(1);
        show_item();
        return;
    }
    uint8_t to = next_section(false);
    idle_section_begin(to < OWN ? OWN : to);
}

// ---- Esc asks whether to leave. People press it to go back, so it starts on STAY and a second Esc is only that ----

static bool asking, quit;

static void ask(bool to_quit) {
    asking = true;
    quit = to_quit;
    screen_ask(quit);
}

// Doesn't return, unless it can't be started
static void play(void) {
    const item_t *it = item();
    sound(SOUND_PLAY);
    catalog_remember(section, it);
    for (uint8_t vsync = RIA.vsync; sound_frame(RIA.vsync - vsync);) {
        vsync = RIA.vsync;
        while (RIA.vsync == vsync) {}
    }
    // Its files are next to it: scores, music and such
    if (!chdir(it->folder)) {
        // The firmware starts us again when it stops
        ria_attr_set(1, RIA_ATTR_LAUNCHER);
        ria_execl(it->file, (char *)NULL);
    }
    screen_say("It didn't start", "Is the USB drive still there?");
}

// Finds arcade.txt. The one that starts at power-on is installed in the RIA, is called ":ARCADE" and has no folder: it
// looks in /Arcade/, once the USB drive is there. (The tests give another folder.)
#define DRIVE_WAIT 600 // Frames

static void find_folder(int argc, char **argv) {
    char *rom = argc > 0 ? argv[0] : "";
    if (argc < 2 && *rom != ':') {
        char *slash = strrchr(rom, '/');
        if (slash) slash[1] = '\0';
        catalog_at(slash ? rom : "");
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
    find_folder(argc, argv);
    catalog_load();
    any = section_count > OWN;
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
        if (asking && action) {
            idle_frames = 0;
            if (action == ACTION_PLAY && quit) return 0;
            if (action == ACTION_LIKE) continue;
            if (action == ACTION_PLAY || action == ACTION_BACK || action == ACTION_LEAVE) {
                asking = false;
                show_games();
            } else {
                bool to_quit = action == ACTION_RIGHT || action == ACTION_NEXT;
                if (to_quit == quit) continue;
                ask(to_quit);
            }
            sound(SOUND_MOVE);
            continue;
        }
        if (action == ACTION_LEAVE && !idle) {
            sound(SOUND_MOVE);
            ask(false);
            continue;
        }
        if (!any) continue;
        if (!action) {
            idle_frames += frames;
            if (idle_frames >= (idle ? IDLE_EACH : IDLE_AFTER)) {
                idle_frames = 0;
                asking = false;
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
        } else if (action == ACTION_PLAY) {
            play();
        } else if (action == ACTION_LIKE) {
            like();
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
            show_section(to, places[to]);
        }
    }
}
