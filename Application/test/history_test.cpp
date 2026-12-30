// Sessions worked out from the launchers' notes, with a made-up SD card ("make test")
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <utime.h>
#include "nx/History.hpp"
#include "nx/Backup.hpp"
#include "utils/Year.hpp"

static const std::string root = "/tmp/history_test_sd";
static const uint64_t T = 1790000000;

static void put(const std::string & path, const std::string & text, uint64_t time = 0) {
    std::filesystem::create_directories(std::filesystem::path(root + path).parent_path());
    std::ofstream(root + path) << text;
    if (time != 0) {
        utimbuf t = {static_cast<time_t>(time), static_cast<time_t>(time)};
        utime((root + path).c_str(), &t);
    }
}
static std::string at(uint64_t t) { return "[" + std::to_string(T + t) + "] "; }
static const NX::TrackedSession * find(const std::vector<NX::TrackedSession> & all, const std::string & key, uint64_t start) {
    for (const NX::TrackedSession & s : all) {
        if (s.titleID == NX::keyToTitleID(key) && s.start() == T + start) return &s;
    }
    return nullptr;
}

// Console and launcher of a game, and the days of the summary
static void summary() {
    auto text = [](uint64_t id, const char * key, const char * cover) { return NX::originOf(id, key, cover).text(); };
    assert(text(0x0400000000099000, "title:0400000000099000", "/nx2-flow/cache/0400000000099000") == "Switch 2  \u00B7  nx2-flow");
    assert(text(0x0100000000012000, "title:0100000000012000", "/switch/GAMES/Switch1/a.nuplay/icon") == "Switch  \u00B7  NUPlay");
    assert(text(0x0100000000012000, "", "") == "Switch");
    assert(text(NX::keyToTitleID("PSX:a.cue"), "PSX:a.cue", "/psx/covers/a") == "PS1  \u00B7  NUPlay");
    assert(text(NX::keyToTitleID("GBA:a.gba"), "", "") == "");

    setenv("TZ", "Europe/Madrid", 1);
    tzset();
    const time_t now = 1774864800;     // 2026-03-30 12:00. The day before had 23 hours
    using Utils::Time::dayStart;
    assert(now - dayStart(now, 0) == 12 * 3600 && dayStart(now, 0) - dayStart(now, -1) == 23 * 3600 && dayStart(now, 1) - dayStart(now, 0) == 24 * 3600);
    auto streak = [now](std::vector<int> back) {
        return Utils::Time::streak(now, [&](time_t from, time_t to) {
            return std::any_of(back.begin(), back.end(), [&](int b) { return dayStart(now, -b) + 3600 >= from && dayStart(now, -b) + 3600 <= to; });
        });
    };
    assert(streak({}) == 0 && streak({0}) == 1 && streak({1, 2, 4}) == 2 && streak({0, 1, 2, 3, 5}) == 4 && streak({2, 3}) == 0);
}

static std::string get(const std::string & path) {
    std::ifstream f(root + path);
    return std::string(std::istreambuf_iterator<char>(f), {});
}

// A year, with a session over New Year's midnight and another over a common one
static void year() {
    auto at = [](int y, int mon, int day, int h, int min = 0) {
        struct tm t = {};
        t.tm_year = y - 1900, t.tm_mon = mon - 1, t.tm_mday = day, t.tm_hour = h, t.tm_min = min, t.tm_isdst = -1;
        return static_cast<uint64_t>(mktime(&t));
    };
    auto s = [](uint64_t id, uint64_t from, uint64_t to) { return NX::TrackedSession{id, "", "", {{from, to}}, ""}; };
    const std::vector<NX::TrackedSession> all = {
        s(1, at(2025, 12, 31, 23), at(2026, 1, 1, 1)), s(2, at(2026, 1, 2, 23, 30), at(2026, 1, 3, 1)), s(1, at(2026, 1, 3, 12), at(2026, 1, 3, 12) + 30),
        s(3, at(2026, 7, 5, 10), at(2026, 7, 5, 10) + 30), s(1, at(2026, 12, 31, 10), at(2026, 12, 31, 11))
    };
    const Utils::Time::Year y = Utils::Time::sumUp(all, 2026);
    assert(y.total == 3600 + 5400 + 30 + 30 + 3600 && y.months[0] == 9030 && y.months[6] == 30 && y.months[11] == 3600);
    assert(y.days == 4 && y.streak == 3 && y.added == 2 && y.longest == 5400 && y.longestTitle == 2);
    assert(y.top.size() == 3 && y.top[0].second == 1 && y.top[0].first == 7230);
    assert(Utils::Time::sumUp(all, 2025).total == 3600 && Utils::Time::sumUp(all, 2025).added == -1 && Utils::Time::sumUp({}, 2026).top.empty());
}

// A backup brought to another console, where one user has the same name and another ID
static void backup() {
    std::filesystem::remove_all(root);
    const std::string ana(32, 'a'), bea(32, 'b'), now(32, 'c'), config = "/config/NX-Activity-Log/", data = "/switch/NX-Activity-Log/";
    put(config + "config.ini", "old");
    put(config + "adjustments.conf", "0100000000000001:" + std::string(32, 'A') + ":-60\n0100000000000001:" + bea + ":5\n");
    put(data + "custom/0100000000000001.txt", "My name");
    const std::vector<NX::TrackedSession> all = {
        {1, "Native", "", {{100, 200}, {250, 300}}, "own:0000000000000001", ana}, {2, "Tab\there", "/c", {{400, 500}}, "title:0000000000000002", ana + "," + bea}
    };
    assert(NX::listBackups(root).empty() && NX::saveBackup(root, "1", all, {{ana, "Ana"}, {bea, "Bea"}}) && NX::saveBackup(root, "2", {}, {}));
    put(data + "backups/3/config.ini", "not whole");
    assert((NX::listBackups(root) == std::vector<std::string>{"2", "1"}));

    put(config + "config.ini", "new");
    put(data + "custom/0100000000000001.txt", "Other");
    assert(!NX::restoreBackup(root, "3", {}) && get(config + "config.ini") == "new");
    for (int twice = 0; twice < 2; twice++) {
        assert(NX::restoreBackup(root, "1", {{now, "Ana"}, {std::string(32, 'd'), "Eva"}}));
        assert(get(config + "config.ini") == "old" && get(data + "custom/0100000000000001.txt") == "My name");
        assert(get(config + "adjustments.conf").find("0100000000000001:" + now + ":-60\n") == 0);
        const std::vector<NX::TrackedSession> back = NX::readTrackedSessions({root + RESTORED_FILE});
        assert(back.size() == 2 && back[0].titleID == 1 && back[0].stretches == all[0].stretches && back[0].users == now && back[0].name == "Native");
        assert(back[1].name == "Tab here" && back[1].users == now + "," + bea && NX::originOf(1ull << 56, back[0].key, "").text() == "Switch");

        // Only where there is nothing: the log is no obstacle for a launcher's game
        assert(NX::missingSessions(back, {}, {}).size() == 2 && NX::missingSessions(back, back, {}).empty());
        assert(NX::missingSessions(back, {}, {{0, 1000}}).size() == 1 && NX::missingSessions(back, {}, {{300, 400}}).size() == 2);
    }
}

int main() {
    summary();
    year();
    backup();
    std::filesystem::remove_all(root);
    const std::string ok = "  envSetNextLoad rc=00000000\n";
    put("/switch/NUPlay/run.log",
        at(100) + "game archive=My game (a folder=b).nup folder=0100AABBCCDD0000 game.cfg=ok mine=[] known=[]\n  loader args\n" + ok +
        at(1000) + "PlayStation 2 game=sub/Rac.iso\n  args\n" + ok +
        at(1500) + "PlayStation 2 game=Broken.iso\n  args\n  envSetNextLoad rc=0000CAFE\n" +
        at(5000) + "Switch 1 Zelda [0100000000010000].nsp\n  args\n" + ok +
        at(9000) + "Switch 1 (put back)\n  args\n" + ok + "garbage\n[5\n");
    put("/switch/NUPlay/recent.txt",
        "GBA\t" + std::to_string(T + 2000) + "\tStar.gba\tStar Game\nPS2\t" + std::to_string(T + 1001) + "\tsub/Rac.iso\tRacing\nNX2\t" +
        std::to_string(T + 101) + "\tMy game (a folder=b).nup\tMy Game\n");
    put("/nx2-flow/0100111122220000/running", std::to_string(T + 20000) + "\n");
    put("/nx2-flow/0100111122220000/log.txt", "x", T + 20002);
    put("/nx2-flow/0100111122220000/log.prev.txt", "x", T + 15000);
    put("/nx2-flow/cache/0100111122220000.nspfacts", "title=Flow Game\n");
    put("/nx2-flow/0100333344440000/layered-log.txt", "x", T + 30000);
    put("/nx2-flow/covers/x.jpg", "x");

    std::vector<NX::Launch> launches = NX::collectLaunches(root, T + 50000);
    assert(launches.size() == 9);       // 5 of NUPlay's and its end mark, 3 of nx2-flow's... and this app
    assert(NX::collectLaunches(root, T + 50100).size() == 10);     // only one more: this app again
    std::filesystem::remove(root + "/switch/NUPlay/recent.txt");
    std::filesystem::remove(root + "/nx2-flow/0100111122220000/log.prev.txt");
    launches = NX::collectLaunches(root, T + 50200);
    assert(launches.size() == 11);      // what the launchers forget is kept

    // hbmenu's title, on screen but for a while; then the title that Zelda takes the place of, and so on
    std::vector<NX::HostRun> runs = {
        {T, T + 3000, {{T, T + 300}, {T + 400, T + 2900}}},
        {T + 4900, T + 5010, {{T + 4900, T + 5010}}},
        {T + 5020, T + 8000, {{T + 5021, T + 8000}}},
        {T + 14900, T + 22000, {{T + 14900, T + 16000}, {T + 19900, T + 21000}}},
        {T + 29000, T + 30010, {{T + 29000, T + 30010}}},
        {T + 40000, T + 41000, {{T + 40000, T + 41000}}}
    };
    std::vector<NX::TrackedSession> s = NX::sessionsFromLaunches(launches, runs, {});
    assert(s.size() == 6);
    const NX::TrackedSession * g = find(s, "title:0100aabbccdd0000", 100);
    assert(g && g->playtime() == 200 + 600 && g->stretches.size() == 2 && g->name == "My Game" && g->cover == "/switch/GAMES/covers/My game (a folder=b)");
    g = find(s, "PS2:sub/Rac.iso", 1000);
    assert(g && g->playtime() == 1000 && g->name == "Racing" && g->cover == "/switch/GAMES/emulators/PS2/covers/Rac");
    g = find(s, "GBA:Star.gba", 2000);
    assert(g && g->end() == T + 2900 && g->name == "Star Game");
    g = find(s, "title:0100000000010000", 5021);        // in the run after, not the one it was started from
    assert(g && g->end() == T + 8000);
    g = find(s, "title:0100111122220000", 15000);
    assert(g && g->playtime() == 1000 + 100 && g->name == "Flow Game");
    assert(find(s, "title:0100111122220000", 20000));
    // (the last one never opened: the title came back too late)

    // What the plugin measured isn't counted twice
    s = NX::sessionsFromLaunches(launches, runs, {{1, "", "", {{T + 50, T + 500}}}});
    assert(s.size() == 5 && !find(s, "title:0100aabbccdd0000", 100));
    std::filesystem::remove_all(root);
    puts("history: ok");
}
