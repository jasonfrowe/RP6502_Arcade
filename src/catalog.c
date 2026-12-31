#include "catalog.h"

#include <fcntl.h>
#include <rp6502.h>
#include <string.h>
#include <unistd.h>

#define ATTR_HIDDEN 0x02
#define ATTR_FOLDER 0x10

item_t items[MAX_ITEMS];
section_t sections[MAX_SECTIONS];
uint8_t section_count;
bool silent;

static uint8_t item_count;
static uint8_t in_order[MAX_ITEMS]; // 0, 1, 2...: the sections of arcade.txt are pieces of it
static uint8_t favorites[MAX_FAVORITES], recent[MAX_RECENT + 1];

// The strings, one after the other
#define POOL 14000
static char pool[POOL];
static uint16_t pool_used;

static char base[MAX_PATH]; // The folder of this program, with a / at the end, or ""

static char text[2048]; // For the files, one at a time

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

static const char *keep(const char *s, uint16_t n) {
    if (!n || pool_used + n + 1 > POOL) return "";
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
    static char text[512], path[MAX_PATH]; // Its own text: arcade.txt is in the other one
    static const char *const names[] = {"title", "about", "players", "genre", "year", "by"};
    const char **const values[] = {&it->title, &it->about, &it->players, &it->genre, &it->year, &it->by};
    catalog_path(path, it, ".txt");
    read_file(path, text, sizeof(text));
    char *at = text, *line;
    while ((line = next_line(&at))) {
        if (*line == '#') continue;
        if (!compare(line, "hide")) return false;
        if (!compare(line, "keyboard")) it->keyboard = true;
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
    if (item_count == MAX_ITEMS || pool_used + 200 > POOL) return;
    item_t it = {folder, keep(file, strlen(file)), "", "", "", "", "", "", false, false};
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
    read_file(folder_of(name), text, sizeof(text));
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
            if (n + length >= sizeof(text)) return false;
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
    if (!read_file(path, text, sizeof(text))) strcpy(text, "[Games]\n.\n");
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

// ---- What was played last: the section's name, the folder and the file ----

static char last[MAX_PATH * 2];

bool catalog_recall(uint8_t *section, uint8_t *item) {
    if (!read_file(folder_of("last.dat"), last, sizeof(last))) return false;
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
