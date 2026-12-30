// Which game is being played through nx2-flow or NUPlay, and for how long.
//
// Neither launcher keeps a play time, and the console counts it all as the title that hbmenu was opened over. Both leave marks on
// the SD card, though. They are read here, with nothing but the C library, so that test/tracker_test.c can run this on a PC.
//
//   <home>/<title id>/running       the game loader's (nx2-flow's, and NUPlay's build of it): there while a game runs, with the time
//                                   it began. Left behind when the game is closed from HOME, hence the comparison with `since`
//   /nx2-flow/.layered              a game started through LayeredFS, in place of the installed title "donor" (NUPlay's Switch 1 too)
//   /switch/NUPlay/recent.txt       NUPlay's last games, newest first: console, time, file, name
//   /switch/NUPlay/back-to.txt      there from the start of an emulator with its own NRO until NUPlay is open again
//   <emulator's folder>/log.txt     kept open while an emulator inside NUPlay runs, so it can't be opened meanwhile
//
// ponytail: a launcher that deletes or replaces one of these in the very millisecond it is read here fails to. Reading on the launch and
// close events of the process instead of every few seconds would make that rarer still.
//
// Written to /switch/NX-Activity-Log/, a line for each stretch of play (pausing ends one, resuming starts another):
//   sessions.tsv    session start, stretch start, stretch end (POSIX), key, name, cover's path without its ending
//   current.tsv     the stretch being played, so that a power cut loses a minute at most
#pragma once
#include <dirent.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define TRACK_POLL 10   // seconds between looks
#define TRACK_GAP 30    // more than this between two looks: the console slept
#define TRACK_SAVE 60   // how often the stretch being played is written
#define TRACK_SLACK 15  // a process is noticed up to one look late

typedef struct {
    char key[300];    // "title:<16 hex>" or "<NUPlay's console>:<file>"
    char name[200];
    char cover[400];
    int64_t began;    // 0: not known
} TrackGame;

typedef struct {
    const char *root;  // "sdmc:"
    uint64_t pid;
    int64_t since;     // when this process was first seen
    bool active;       // a stretch is open
    TrackGame game;
    int64_t session, start, last, saved;
} Tracker;

static FILE *track_open(const char *root, const char *path, const char *mode) {
    char full[1024];
    snprintf(full, sizeof full, "%s%s", root, path);
    return fopen(full, mode);
}

static bool track_exists(const char *root, const char *path) {
    FILE *f = track_open(root, path, "rb");
    if (f) fclose(f);
    return f != NULL;
}

// One line, without its end; tabs are left for the caller. False at the end of the file.
static bool track_line(FILE *f, char *line, int size) {
    if (!fgets(line, size, f)) return false;
    line[strcspn(line, "\r\n")] = 0;
    return true;
}

// Text copied so that it fits one field of sessions.tsv
static void track_copy(char *to, size_t size, const char *from) {
    snprintf(to, size, "%s", from);
    for (char *c = to; *c; c++)
        if ((unsigned char)*c < 0x20) *c = ' ';
}

// The value of "key=value" (or "key<tab>value") in a small text file
static bool track_value(const char *root, const char *path, const char *key, char sep, char *out, size_t size) {
    FILE *f = track_open(root, path, "r");
    if (!f) return false;
    char line[600];
    const size_t n = strlen(key);
    bool found = false;
    while (!found && track_line(f, line, sizeof line))
        if (!strncmp(line, key, n) && line[n] == sep) snprintf(out, size, "%s", line + n + 1), found = true;
    fclose(f);
    return found && *out;
}

typedef struct {
    char tag[16], file[400], name[200];
    int64_t when;
} TrackRecent;

// The first line of NUPlay's recent.txt: the game it started last
static bool track_recent(const char *root, TrackRecent *r) {
    FILE *f = track_open(root, "/switch/NUPlay/recent.txt", "r");
    if (!f) return false;
    char line[900];
    const bool got = track_line(f, line, sizeof line);
    fclose(f);
    if (!got) return false;
    char *part[4] = {line};
    for (int k = 1; k < 4; k++) {
        char *tab = strchr(part[k - 1], '\t');
        if (!tab) return false;
        *tab = 0, part[k] = tab + 1;
    }
    snprintf(r->tag, sizeof r->tag, "%s", part[0]);
    r->when = strtoll(part[1], NULL, 10);
    snprintf(r->file, sizeof r->file, "%s", part[2]);
    snprintf(r->name, sizeof r->name, "%s", part[3]);
    return r->tag[0] && r->file[0];
}

// "<folder>/covers/<the file's name without folder and ending>"
static void track_nuplay_cover(char *out, size_t size, const char *folder, const char *file) {
    const char *slash = strrchr(file, '/'), *base = slash ? slash + 1 : file, *dot = strrchr(base, '.');
    const int n = dot && dot != base ? (int)(dot - base) : (int)strlen(base);
    snprintf(out, size, "%s/covers/%.*s", folder, n, base);
}

// The name nx2-flow found for a title id, in its cache
static bool track_flow_name(const char *root, const char *id, char *out, size_t size) {
    char path[200];
    snprintf(path, sizeof path, "/nx2-flow/cache/%s.nspfacts", id);
    if (track_value(root, path, "title", '=', out, size)) return true;
    FILE *f = track_open(root, "/nx2-flow/cache/library.txt", "r");
    if (f) {  // path, size, time, title id, title, ...
        char line[2048];
        bool found = false;
        while (!found && track_line(f, line, sizeof line)) {
            char *at = line;
            for (int k = 0; k < 3 && at; k++) at = strchr(at, '\t'), at = at ? at + 1 : NULL;
            if (!at || strncmp(at, id, 16) || at[16] != '\t') continue;
            at += 17, at[strcspn(at, "\t")] = 0;
            snprintf(out, size, "%s", at);
            found = *out != 0;
        }
        fclose(f);
        if (found) return true;
    }
    // (a game card's dump: <hash>.xcigames, lines of <title id>=<name>)
    char full[600];
    snprintf(full, sizeof full, "%s/nx2-flow/cache", root);
    DIR *d = opendir(full);
    bool found = false;
    for (struct dirent *e; d && !found && (e = readdir(d));) {
        const char *dot = strrchr(e->d_name, '.');
        if (!dot || strcmp(dot, ".xcigames")) continue;
        snprintf(path, sizeof path, "/nx2-flow/cache/%.150s", e->d_name);
        found = track_value(root, path, id, '=', out, size);
    }
    if (d) closedir(d);
    return found;
}

// A game of the game loader whose files are under `home`
static bool track_loader(const char *root, const char *home, int64_t since, TrackGame *g) {
    char path[600];
    snprintf(path, sizeof path, "%s%s", root, home);
    DIR *d = opendir(path);
    if (!d) return false;
    char id[17] = "";
    int64_t best = since - TRACK_SLACK;
    for (struct dirent *e; (e = readdir(d));) {
        if (strlen(e->d_name) != 16 || strspn(e->d_name, "0123456789abcdefABCDEF") != 16) continue;
        snprintf(path, sizeof path, "%s/%.16s/running", home, e->d_name);
        FILE *f = track_open(root, path, "r");
        if (!f) continue;
        long long began = 0;
        if (fscanf(f, "%lld", &began) == 1 && began >= best) best = began, memcpy(id, e->d_name, 17);
        fclose(f);
    }
    closedir(d);
    if (!id[0]) return false;
    for (char *c = id; *c; c++)
        if (*c >= 'A' && *c <= 'F') *c += 'a' - 'A';
    snprintf(g->key, sizeof g->key, "title:%s", id);
    g->began = best;
    return true;
}

static const char *track_id(const TrackGame *g) { return g->key + 6; }  // (of a "title:" key)

// The game being played in a process first seen at `since`, whose program id is `program`
static bool track_detect(const char *root, int64_t since, uint64_t program, TrackGame *g) {
    memset(g, 0, sizeof *g);
    char text[600], path[400];
    TrackRecent r;
    const bool recent = track_recent(root, &r) && r.when >= since - TRACK_SLACK;

    if (track_loader(root, "/nx2-flow", since, g)) {
        if (track_flow_name(root, track_id(g), text, sizeof text)) track_copy(g->name, sizeof g->name, text);
        snprintf(g->cover, sizeof g->cover, "/nx2-flow/cache/%s", track_id(g));
        return true;
    }
    if (track_loader(root, "/switch/GAMES/.nx2", since, g)) {
        if (recent && !strcmp(r.tag, "NX2")) {
            track_copy(g->name, sizeof g->name, r.name);
            track_nuplay_cover(g->cover, sizeof g->cover, "/switch/GAMES", r.file);
        }
        return true;
    }
    // ponytail: hbmenu opened over the donor counts as the game until nx2-flow or NUPlay opens and puts its files back. Asking HEN
    // whether it started hbloader would tell them apart.
    if (track_value(root, "/nx2-flow/.layered", "donor", '\t', text, sizeof text) &&
        ((strtoull(text, NULL, 16) ^ program) & ~0xFFFull) == 0 && program &&
        track_value(root, "/nx2-flow/.layered", "home", '\t', text, sizeof text)) {
        const char *home = strncmp(text, "sdmc:", 5) ? text : text + 5;
        snprintf(path, sizeof path, "%.300s/info.txt", home);
        char id[40] = "", name[200] = "";
        const bool known = track_value(root, path, "title_id", '=', id, sizeof id) && strtoull(id, NULL, 16);
        if (known) snprintf(g->key, sizeof g->key, "title:%016llx", strtoull(id, NULL, 16));
        else track_copy(g->key, sizeof g->key, home);
        const char *slash = strrchr(home, '/');
        track_copy(g->name, sizeof g->name, track_value(root, path, "title", '=', name, sizeof name) ? name : slash ? slash + 1 : home);
        track_copy(g->cover, sizeof g->cover, home);
        strncat(g->cover, "/icon", sizeof g->cover - strlen(g->cover) - 1);
        return true;
    }
    if (!recent || !strcmp(r.tag, "NX1") || !strcmp(r.tag, "NX2")) return false;

    // An emulator's game. Those that run inside NUPlay itself keep their log open; the rest leave back-to.txt until it is back.
    static const char *const inside[] = {"GB", "GBC", "GBA", "NES", "SNES", "MD", "SATURN"};
    bool in = false;
    for (size_t k = 0; k < sizeof inside / sizeof *inside; k++) in |= !strcmp(r.tag, inside[k]);
    bool running;
    if (in) {
        snprintf(path, sizeof path, "/switch/GAMES/emulators/%s/log.txt", r.tag);
        errno = 0;
        FILE *f = track_open(root, path, "r");
        running = !f && errno != ENOENT;
        if (f) fclose(f);
    } else {
        // ponytail: RetroArch (Dreamcast) goes back to hbmenu, not to NUPlay: the time there counts until NUPlay or another title opens
        running = track_exists(root, "/switch/NUPlay/back-to.txt");
    }
    if (!running) return false;
    snprintf(text, sizeof text, "%.15s:%.280s", r.tag, r.file);
    track_copy(g->key, sizeof g->key, text);
    track_copy(g->name, sizeof g->name, r.name);
    snprintf(path, sizeof path, "/switch/GAMES/emulators/%s", r.tag);
    track_nuplay_cover(g->cover, sizeof g->cover, path, r.file);
    g->began = r.when;
    return true;
}

#define TRACK_DIR "/switch/NX-Activity-Log"

static void track_save(Tracker *t) {
    FILE *f = track_open(t->root, TRACK_DIR "/current.tsv", "w");
    if (!f) return;
    fprintf(f, "%lld\t%lld\t%lld\t%s\t%s\t%s\n", (long long)t->session, (long long)t->start, (long long)t->last, t->game.key,
            t->game.name, t->game.cover);
    fclose(f);
    t->saved = t->last;
}

// current.tsv added to sessions.tsv. Cut between the two steps, the line is in both: the reader takes it once.
static void track_commit(Tracker *t) {
    char line[1200], path[600];
    FILE *f = track_open(t->root, TRACK_DIR "/current.tsv", "r");
    if (!f) return;
    const bool got = track_line(f, line, sizeof line);
    fclose(f);
    if (got && *line) {
        f = track_open(t->root, TRACK_DIR "/sessions.tsv", "a");
        if (!f) return;
        const bool bad = fprintf(f, "%s\n", line) < 0;
        if (fclose(f) || bad) return;
    }
    snprintf(path, sizeof path, "%s" TRACK_DIR "/current.tsv", t->root);
    remove(path);
}

static void track_start(Tracker *t, const char *root) {
    char path[600];
    memset(t, 0, sizeof *t);
    t->root = root;
    snprintf(path, sizeof path, "%s/switch", root), mkdir(path, 0777);
    snprintf(path, sizeof path, "%s" TRACK_DIR, root), mkdir(path, 0777);
    track_commit(t);  // (what a power cut left)
}

static void track_stop(Tracker *t) {
    if (!t->active) return;
    t->active = false;
    if (t->last <= t->start) {
        char path[600];
        snprintf(path, sizeof path, "%s" TRACK_DIR "/current.tsv", t->root);
        remove(path);
        return;
    }
    track_save(t);
    track_commit(t);
}

// One look. pid 0: no application runs. focused: the application is on screen, not HOME.
static void track_step(Tracker *t, int64_t now, uint64_t pid, uint64_t program, bool focused) {
    if (pid != t->pid) t->pid = pid, t->since = now;
    static TrackGame g;
    const bool playing = pid && track_detect(t->root, t->since, program, &g);
    const bool same = playing && !strcmp(g.key, t->game.key);
    const bool gap = now < t->last || now - t->last > TRACK_GAP;

    if (t->active && !gap && same && focused) {
        t->last = now;
        if (now - t->saved >= TRACK_SAVE) track_save(t);
        return;
    }
    if (t->active) {
        if (!gap) t->last = now;  // (it stopped since the last look)
        track_stop(t);
    }
    if (!playing) {
        t->game.key[0] = 0;
        return;
    }
    if (!same) t->game = g, t->session = 0;
    if (!focused) return;
    t->start = now;
    if (!t->session) {
        if (g.began && g.began < now && now - g.began <= TRACK_GAP) t->start = g.began;
        t->session = t->start;
    }
    t->last = now, t->active = true;
    track_commit(t);  // (a line that couldn't be added before)
    track_save(t);
}
