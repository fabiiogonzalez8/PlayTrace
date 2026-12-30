// The tracker run on a PC over a made-up SD card:  gcc -Wall -Wextra -o /tmp/t Plugin/test/tracker_test.c && /tmp/t  (not as root)
#undef NDEBUG
#include <assert.h>
#include <unistd.h>
#include "../source/tracker.h"

static char root[64];
static Tracker t;

static void put(const char *path, const char *text) {
    char cmd[900];
    snprintf(cmd, sizeof cmd, "mkdir -p \"$(dirname '%s%s')\"", root, path);
    assert(!system(cmd));
    FILE *f = track_open(root, path, "w");
    assert(f);
    fputs(text, f), fclose(f);
}
static void drop(const char *path) {
    char full[600];
    snprintf(full, sizeof full, "%s%s", root, path);
    assert(!remove(full));
}
static void lock(const char *path, int locked) {
    char full[600];
    snprintf(full, sizeof full, "%s%s", root, path);
    assert(!chmod(full, locked ? 0 : 0644));
}
static void play(int64_t from, int64_t to, uint64_t pid, uint64_t program, bool focused) {
    for (int64_t n = from; n <= to; n += TRACK_POLL) track_step(&t, n, pid, program, focused);
}
static void logged(const char *want) {  // the log's text, which is then emptied
    char got[4000] = "";
    FILE *f = track_open(root, TRACK_DIR "/sessions.tsv", "r");
    if (f) got[fread(got, 1, sizeof got - 1, f)] = 0, fclose(f), drop(TRACK_DIR "/sessions.tsv");
    if (strcmp(got, want)) fprintf(stderr, "got:\n%swanted:\n%s", got, want), assert(0);
}

int main(void) {
    assert(getuid() != 0);
    strcpy(root, "/tmp/trackXXXXXX");
    assert(mkdtemp(root));
    track_start(&t, root);
#define FLOW "/nx2-flow/0100aabbccdd0000"

    // nx2-flow's loader: menu, game, back in the menu (same process all along)
    put("/nx2-flow/cache/library.txt", "/g/a.nup\t1\t2\t0100aabbccdd0000\tSome Game\tPub\t1.0\t\t\n");
    put("/nx2-flow/0100000000001000/running", "5\n");  // (left by a game closed long ago)
    play(1000, 1050, 7, 0x10, true);
    logged("");
    put(FLOW "/running", "1055\n");
    play(1060, 1200, 7, 0x10, true);
    drop(FLOW "/running");
    play(1210, 1230, 7, 0x10, true);
    logged("1055\t1055\t1210\ttitle:0100aabbccdd0000\tSome Game\t/nx2-flow/cache/0100aabbccdd0000\n");

    // paused at HOME, then asleep, then closed from HOME: `running` stays, and isn't taken for the next process's
    put(FLOW "/running", "2000\n");
    play(2000, 2100, 8, 0x10, true);
    play(2110, 2300, 8, 0x10, false);
    play(2310, 2400, 8, 0x10, true);
    play(9000, 9100, 8, 0x10, true);
    play(9110, 9130, 0, 0, true);
    play(9140, 9300, 9, 0x10, true);
#define SOME "\ttitle:0100aabbccdd0000\tSome Game\t/nx2-flow/cache/0100aabbccdd0000\n"
    logged("2000\t2000\t2110" SOME "2000\t2310\t2400" SOME "2000\t9000\t9110" SOME);

    // the names nx2-flow keeps for NSPs and game cards
    char name[200];
    put("/nx2-flow/cache/0100000000002000.nspfacts", "bits=64\ntitle=An NSP\n");
    put("/nx2-flow/cache/00ff.xcigames", "size=4\n0100000000003000=A Card\n");
    assert(track_flow_name(root, "0100000000002000", name, sizeof name) && !strcmp(name, "An NSP"));
    assert(track_flow_name(root, "0100000000003000", name, sizeof name) && !strcmp(name, "A Card"));
    assert(!track_flow_name(root, "0100000000004000", name, sizeof name));

    // LayeredFS: the game is the donor's process, and no other title is
    put("/nx2-flow/.layered", "nx2-flow layered 1\nhome\t/nx2-flow/games/Zed\nfolder\t0100111111110000\nkept\t0\ndonor\t0100111111110000\n");
    put("/nx2-flow/games/Zed/info.txt", "# x\ntitle_id=0100222222220000\ntitle=Zed\n");
    play(10000, 10050, 10, 0x0100333333330000, true);
    play(10060, 10120, 11, 0x0100111111110000, true);
    drop("/nx2-flow/.layered");
    play(10130, 10130, 0, 0, true);
    logged("10060\t10060\t10130\ttitle:0100222222220000\tZed\t/nx2-flow/games/Zed/icon\n");

    // NUPlay: a Switch 2 game with its loader
    put("/switch/NUPlay/recent.txt", "NX2\t20010\tMy Game [v1].nup\tMy Game\nGBA\t3\tx.gba\tx\n");
    put("/switch/GAMES/.nx2/0400AABBCCDD0000/running", "20012\n");
    play(20000, 20000, 12, 0x10, false);
    play(20020, 20100, 12, 0x10, true);
    drop("/switch/GAMES/.nx2/0400AABBCCDD0000/running");
    play(20110, 20110, 12, 0x10, true);
    logged("20012\t20012\t20110\ttitle:0400aabbccdd0000\tMy Game\t/switch/GAMES/covers/My Game [v1]\n");

    // an emulator with an NRO of its own, then one inside NUPlay
    put("/switch/NUPlay/back-to.txt", "emulators 8 0\n");
    put("/switch/NUPlay/recent.txt", "PSX\t20200\tsub/Orbit.cue\tOrbit\n");
    play(20200, 20300, 12, 0x10, true);
    drop("/switch/NUPlay/back-to.txt");
    play(20310, 20310, 12, 0x10, true);
    logged("20200\t20200\t20310\tPSX:sub/Orbit.cue\tOrbit\t/switch/GAMES/emulators/PSX/covers/Orbit\n");
    put("/switch/NUPlay/recent.txt", "GBA\t20400\tStar.gba\tStar\n");
    play(20400, 20400, 12, 0x10, true);  // (no log yet)
    put("/switch/GAMES/emulators/GBA/log.txt", "");
    lock("/switch/GAMES/emulators/GBA/log.txt", 1);
    play(20410, 20500, 12, 0x10, true);
    lock("/switch/GAMES/emulators/GBA/log.txt", 0);
    play(20510, 20600, 12, 0x10, true);
    logged("20400\t20400\t20510\tGBA:Star.gba\tStar\t/switch/GAMES/emulators/GBA/covers/Star\n");

    // the power is cut: what was saved is added at the next start, up to a minute short
    put(FLOW "/running", "30000\n");
    play(30000, 30150, 13, 0x10, true);
    track_start(&t, root);
    logged("30000\t30000\t30120" SOME);
    assert(!track_exists(root, TRACK_DIR "/current.tsv"));

    char cmd[100];
    snprintf(cmd, sizeof cmd, "rm -r %s", root);
    assert(!system(cmd));
    puts("tracker: ok");
}
