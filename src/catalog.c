#include "catalog.h"

#include <fcntl.h>
#include <rp6502.h>
#include <string.h>
#include <unistd.h>

#define ATTR_HIDDEN 0x02
#define ATTR_FOLDER 0x10

item_t items[MAX_ITEMS + SETTINGS];
section_t sections[MAX_SECTIONS + 1];
uint8_t section_count, games_end;
bool silent;
uint8_t idle_minutes = 1;

static uint8_t item_count;
static uint8_t in_order[MAX_ITEMS]; // 0, 1, 2...: the sections of arcade.txt are pieces of it
static uint8_t favorites[MAX_FAVORITES], recent[MAX_RECENT + 1];

// The strings, one after the other
#ifndef POOL
#define POOL 14000
#endif
#define INFO 512 // At its end, while they're loaded: one program's text file
static char pool[POOL];
static uint16_t pool_used;

static char base[MAX_PATH]; // The folder of this program, with a / at the end, or ""

char scratch[SCRATCH];
#define TEXT 2048
#define text scratch // For the files, one at a time

static uint8_t lower(char c) {
    return c >= 'A' && c <= 'Z' ? c + 32 : c;
}

static int8_t compare(const char *a, const char *b) {
    for (;; ++a, ++b) {
        uint8_t x = lower(*a), y = lower(*b);
        if (x != y) return x < y ? -1 : 1;
        if (!x) return 0;
    }
}

bool catalog_same(const char *a, const char *b) {
    return !compare(a, b);
}

static const char *keep(const char *s, uint16_t n) {
    if (!n || pool_used + n + 1 > POOL - INFO) return "";
    char *to = pool + pool_used;
    memcpy(to, s, n);
    to[n] = '\0';
    pool_used += n + 1;
    return to;
}

static uint16_t read_file(const char *path, char *to, uint16_t size) {
    to[0] = '\0'; // Not the last file's text
    int fd = open(path, O_RDONLY);
    if (fd < 0) return 0;
    int n = read(fd, to, size - 1);
    close(fd);
    if (n < 0) n = 0;
    to[n] = '\0';
    return n;
}

// Cuts the next line off, without the spaces around it. NULL at the end
static char *next_line(char **at) {
    char *line = *at;
    if (!*line) return NULL;
    char *end = line;
    while (*end && *end != '\n') ++end;
    *at = *end ? end + 1 : end;
    while (end > line && (uint8_t)end[-1] <= ' ') --end;
    *end = '\0';
    while (*line == ' ' || *line == '\t') ++line;
    return line;
}

static bool is_rom(const char *name) {
    uint16_t n = strlen(name);
    return n > 7 && compare(name + n - 7, ".rp6502") == 0;
}

static void append(char *path, const char *s, uint16_t n) {
    uint16_t at = strlen(path);
    if (at + n >= MAX_PATH) n = MAX_PATH - 1 - at;
    memcpy(path + at, s, n);
    path[at + n] = '\0';
}

void catalog_path(char *path, const item_t *it, const char *end) {
    strcpy(path, base);
    append(path, "info/", 5);
    append(path, it->file, strlen(it->file) - 7);
    append(path, end, strlen(end));
}

// ---- One program ----

// Reads its text file. False if it's not to be shown
static bool describe(item_t *it) {
    char *const own = pool + POOL - INFO, *const path = text + TEXT; // arcade.txt is in front of that
    _Static_assert(TEXT + MAX_PATH <= SCRATCH, "The path doesn't fit");
    static const char *const names[] = {"title", "about", "players", "genre", "year", "by"};
    const char **const values[] = {&it->title, &it->about, &it->players, &it->genre, &it->year, &it->by};
    catalog_path(path, it, ".txt");
    read_file(path, own, INFO);
    char *at = own, *line;
    while ((line = next_line(&at))) {
        if (*line == '#') continue;
        if (!compare(line, "hide")) return false;
        if (!compare(line, "keyboard")) it->keyboard = true;
        if (!compare(line, "no exit")) it->no_exit = true;
        char *value = strchr(line, ':');
        if (!value) continue;
        *value++ = '\0';
        while (*value == ' ') ++value;
        for (uint8_t i = 0; i < 6; ++i)
            if (!compare(line, names[i])) *values[i] = keep(value, strlen(value));
    }
    if (!*it->title) it->title = keep(it->file, strlen(it->file) - 7);
    return true;
}

// Adds it where it belongs in the section, by title
static void add(section_t *s, const char *folder, const char *file) {
    if (item_count == MAX_ITEMS || pool_used + 200 > POOL - INFO) return;
    item_t it = {folder, keep(file, strlen(file)), "", "", "", "", "", "", false, false, false};
    uint16_t before = pool_used;
    if (!describe(&it)) {
        pool_used = before;
        return;
    }
    uint8_t i = item_count;
    while (i > s->list - in_order && compare(items[i - 1].title, it.title) > 0) {
        items[i] = items[i - 1];
        --i;
    }
    items[i] = it;
    ++item_count;
    ++s->count;
}

static void add_folder(section_t *s, const char *folder) {
    static f_stat_t entry;
    int dir = f_opendir(folder);
    if (dir < 0) return;
    while (f_readdir(&entry, dir) >= 0 && entry.fname[0]) {
        // Not what macOS leaves about: "._" and other names with a dot
        if (entry.fname[0] == '.' || entry.fattrib & (ATTR_HIDDEN | ATTR_FOLDER)) continue;
        if (is_rom(entry.fname)) add(s, folder, entry.fname);
    }
    f_closedir(dir);
}

// ---- All of them ----

static const char *folder_of(const char *path) {
    // A path from the drive's root: the drive is the one this program is on
    static char full[MAX_PATH];
    char *colon = strchr(base, ':');
    full[0] = '\0';
    if (*path == '/' && colon) append(full, base, colon - base + 1);
    else if (*path != '/' && !strchr(path, ':')) append(full, base, strlen(base));
    append(full, path, strlen(path));
    return full;
}

// ---- Favorites and Recent: files of folder/file, one a line ----

// The part of a folder's name that stays the same when the drive gets another number
static const char *without_drive(const char *folder) {
    const char *colon = strchr(folder, ':');
    return colon ? colon + 1 : folder;
}

static bool is_at(const item_t *it, const char *line) {
    const char *folder = without_drive(it->folder);
    uint16_t n = strlen(folder);
    return !strncmp(line, folder, n) && line[n] == '/' && !strcmp(line + n + 1, it->file);
}

static uint8_t load_list(const char *name, uint8_t *list, uint8_t max) {
    uint8_t count = 0;
    read_file(folder_of(name), text, TEXT);
    char *at = text, *line;
    while (count < max && (line = next_line(&at))) {
        if (!*line) continue;
        for (uint8_t i = 0; i < item_count; ++i) {
            if (!is_at(&items[i], line)) continue;
            list[count++] = i;
            break;
        }
    }
    return count;
}

// False if it's too long for load_list()
static bool save_list(const char *name, const uint8_t *list, uint8_t count, bool only_favorites) {
    uint16_t n = 0;
    for (; count; --count, ++list) {
        const item_t *it = &items[*list];
        if (only_favorites && !it->favorite) continue;
        const char *const parts[] = {without_drive(it->folder), "/", it->file, "\n"};
        for (uint8_t i = 0; i < 4; ++i) {
            uint16_t length = strlen(parts[i]);
            if (n + length >= TEXT) return false;
            memcpy(text + n, parts[i], length);
            n += length;
        }
    }
    int fd = open(folder_of(name), O_WRONLY | O_CREAT | O_TRUNC);
    if (fd < 0) return true; // A full or locked drive: until it's off, it's as if
    write(fd, text, n);
    close(fd);
    return true;
}

bool catalog_like(item_t *it) {
    section_t *s = &sections[FAVORITES];
    uint8_t item = it - items, i = 0;
    it->favorite = !it->favorite;
    if (it->favorite) {
        while (i < s->count && favorites[i] != item) ++i;
        if (i == s->count) {
            if (i == MAX_FAVORITES) {
                it->favorite = false;
                return false;
            }
            favorites[s->count++] = item;
        }
    }
    if (save_list("favorites.txt", favorites, s->count, true)) return true;
    it->favorite = false;
    return false;
}

void catalog_tidy(void) {
    section_t *s = &sections[FAVORITES];
    uint8_t n = 0;
    for (uint8_t i = 0; i < s->count; ++i)
        if (items[favorites[i]].favorite) favorites[n++] = favorites[i];
    s->count = n;
}

static void load_lists(void) {
    section_t *s = &sections[FAVORITES];
    s->count = load_list("favorites.txt", favorites, MAX_FAVORITES);
    for (uint8_t i = 0; i < s->count; ++i) items[favorites[i]].favorite = true;
    sections[RECENT].count = load_list("recent.txt", recent, MAX_RECENT);
}

bool catalog_card(char *to, uint16_t size, const item_t *it) {
    const char *folder = without_drive(it->folder);
    if (strlen(folder) + strlen(it->file) + 4 > size) return false;
    strcpy(to, "\"");
    strcat(to, folder);
    strcat(to, "/");
    strcat(to, it->file);
    strcat(to, "\"");
    return true;
}

const item_t *catalog_find(const char *path, uint8_t *section) {
    for (uint8_t s = OWN; s < games_end; ++s) {
        for (uint8_t i = 0; i < sections[s].count; ++i) {
            const item_t *it = &items[sections[s].list[i]];
            const char *at = without_drive(path), *name = strrchr(at, '/');
            uint16_t n = name - at;
            if (!name || compare(name + 1, it->file)) continue;
            at = without_drive(it->folder);
            if (strlen(at) != n) continue;
            const char *from = without_drive(path);
            while (n && lower(*at) == lower(*from)) ++at, ++from, --n;
            if (n) continue;
            *section = s;
            return it;
        }
    }
    return NULL;
}

bool catalog_locate(char *to, const char *path) {
    f_stat_t there;
    char *colon = strchr(base, ':');
    to[0] = '\0';
    if (strchr(path, ':')) {
        append(to, path, strlen(path));
        return *path == ':' || f_stat(to, &there) >= 0;
    }
    // This program's drive first, and then the others as the firmware does
    for (uint8_t drive = 0; drive <= 10; ++drive) {
        to[0] = '\0';
        if (!drive) {
            if (!colon) continue;
            append(to, base, colon - base + 1);
        } else {
            append(to, "MSC0:", 5);
            to[3] += drive - 1;
        }
        if (*path != '/') append(to, "/", 1);
        append(to, path, strlen(path));
        if (f_stat(to, &there) >= 0) return !(there.fattrib & ATTR_FOLDER);
    }
    return false;
}

bool catalog_at(const char *folder) {
    f_stat_t there;
    base[0] = '\0';
    append(base, folder, strlen(folder));
    return f_stat(folder_of("arcade.txt"), &there) >= 0;
}

void catalog_load(void) {
    for (uint8_t i = 0; i < MAX_ITEMS; ++i) in_order[i] = i;
    sections[FAVORITES] = (section_t){"\x03", favorites, 0};
    sections[RECENT] = (section_t){"Recent", recent, 0};
    section_count = OWN;

    char *at = text, *line;
    const char *path = folder_of("arcade.txt");
    if (!read_file(path, text, TEXT)) strcpy(text, "[Games]\n.\n");
    section_t *s = NULL;
    while ((line = next_line(&at))) {
        uint16_t n = strlen(line);
        if (!n || *line == '#') continue;
        if (*line == '[' && line[n - 1] == ']') {
            // A section with nothing in it isn't shown: its place is taken
            if (s && s->count) ++section_count;
            if (section_count == MAX_SECTIONS) {
                s = NULL;
                break;
            }
            s = &sections[section_count];
            s->name = keep(line + 1, n - 2);
            s->list = in_order + item_count;
            s->count = 0;
        } else if (s) {
            path = folder_of(line);
            if (is_rom(path)) {
                f_stat_t there;
                const char *name = strrchr(path, '/');
                if (!name || f_stat(path, &there) < 0) continue;
                add(s, keep(path, name == strchr(path, '/') ? name - path + 1 : name - path), name + 1);
            } else {
                add_folder(s, keep(path, strlen(path)));
            }
        } else if (!compare(line, "sound: off")) {
            silent = true;
        }
    }
    if (s && s->count) ++section_count;
    load_lists();
}

// ---- The settings: a section of their own, at the end ----

static void set(uint8_t which, const char *cover, const char *title, const char *about, const char *button) {
    items[MAX_ITEMS + which] = (item_t){NULL, cover, title, about, "", button, "", "", false, false, false};
}

void catalog_describe_settings(void) {
    bool favorites = false;
    for (uint8_t i = 0; i < item_count; ++i) favorites |= items[i].favorite;
    bool played = sections[RECENT].count;
    set(SETTING_CARD, "ROM:card.cov", "Arcade card", "Write an NFC card that brings you back here from any game", "A: write");
    set(SETTING_READ, "ROM:read.cov", "What's on a card?", "Shows which game an NFC card has, without starting it", "A: look");
    set(SETTING_SOUND, "ROM:sound.cov", silent ? "Sounds: off" : "Sounds: on", "The sounds of this menu. The games have their own", "A: change");
    set(SETTING_COVERS, "ROM:covers.cov", !idle_minutes ? "Covers go by: off" : idle_minutes == 1 ? "Covers go by: 1 min" : "Covers go by: 5 min",
        "The show when nobody touches anything for a while", "A: change");
    set(SETTING_FAVORITES, "ROM:hearts.cov", "Clear favorites", favorites ? "Takes the heart off all games" : "There are none", favorites ? "A: clear" : "");
    set(SETTING_RECENT, "ROM:recent.cov", "Clear recent", played ? "Forgets what was played last" : "There are none", played ? "A: clear" : "");
}

void catalog_settings(bool cards) {
    static uint8_t list[SETTINGS];
    for (uint8_t i = 0; i < SETTINGS; ++i) list[i] = MAX_ITEMS + i;
    games_end = section_count;
    sections[section_count++] = (section_t){"\x0F", list + (cards ? 0 : SETTING_SOUND), SETTINGS - (cards ? 0 : SETTING_SOUND)};
    read_file(folder_of("settings.txt"), text, TEXT);
    char *at = text, *line;
    while ((line = next_line(&at))) {
        if (!compare(line, "sound: on")) silent = false;
        if (!compare(line, "sound: off")) silent = true;
        if (!compare(line, "covers: off")) idle_minutes = 0;
        if (!compare(line, "covers: 1")) idle_minutes = 1;
        if (!compare(line, "covers: 5")) idle_minutes = 5;
    }
    catalog_describe_settings();
}

void catalog_save_settings(void) {
    strcpy(text, silent ? "sound: off\n" : "sound: on\n");
    strcat(text, !idle_minutes ? "covers: off\n" : idle_minutes == 1 ? "covers: 1\n" : "covers: 5\n");
    int fd = open(folder_of("settings.txt"), O_WRONLY | O_CREAT | O_TRUNC);
    if (fd < 0) return; // A full or locked drive: until it's off, it's as if
    write(fd, text, strlen(text));
    close(fd);
}

void catalog_clear(uint8_t section) {
    sections[section].count = 0;
    if (section == FAVORITES)
        for (uint8_t i = 0; i < item_count; ++i) items[i].favorite = false;
    save_list(section == FAVORITES ? "favorites.txt" : "recent.txt", NULL, 0, false);
}

// ---- What was played last: the section's name, the folder and the file ----

#define last scratch

bool catalog_recall(uint8_t *section, uint8_t *item) {
    if (!read_file(folder_of("last.dat"), last, TEXT)) return false;
    char *at = last, *name = next_line(&at), *file = next_line(&at);
    if (!name || !file) return false;
    for (uint8_t s = 0; s < section_count; ++s) {
        if (!sections[s].count || strcmp(sections[s].name, name)) continue;
        *section = s;
        for (uint8_t i = 0; i < sections[s].count; ++i)
            if (!strcmp(items[sections[s].list[i]].file, file)) *item = i;
        return true;
    }
    return false;
}

void catalog_remember(uint8_t section, const item_t *it) {
    // To the front of Recent
    uint8_t item = it - items, at = 0, count = sections[RECENT].count;
    while (at < count && recent[at] != item) ++at;
    if (at == count) ++count;
    for (; at; --at) recent[at] = recent[at - 1];
    recent[0] = item;
    if (count > MAX_RECENT) count = MAX_RECENT;
    sections[RECENT].count = count;
    save_list("recent.txt", recent, count, false);

    last[0] = '\0';
    append(last, sections[section].name, strlen(sections[section].name));
    append(last, "\n", 1);
    append(last, it->file, strlen(it->file));
    append(last, "\n", 1);
    int fd = open(folder_of("last.dat"), O_WRONLY | O_CREAT | O_TRUNC);
    if (fd < 0) return; // A full or locked drive: it plays all the same
    write(fd, last, strlen(last));
    close(fd);
}
