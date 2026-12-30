// PlayData run on a PC with a made-up log of the console. From Application/:
//   g++ -std=gnu++20 -Itest/stub -Iinclude -Ilibs/json/include -o /tmp/p test/playdata_test.cpp source/nx/PlayData.cpp && /tmp/p
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <future>
#include <sstream>
#include <string>
#include <vector>
#define private public
#include "nx/Library.hpp"
#include "nx/PlayData.hpp"
#undef private
#include "utils/Time.hpp"

static const u64 HOST = 0x0400111100000000, OTHER = 0x0100222200000000, GAME = 0x0100aabbccdd0000;
static const AccountUid ANA = {{1, 2}}, BEA = {{3, 4}};
static std::vector<PdmPlayEvent> events;

static void applet(u64 id, u8 type, u64 time) {
    PdmPlayEvent e = {};
    e.play_event_type = PdmPlayEventType_Applet;
    e.event_data.applet.program_id[0] = id >> 32, e.event_data.applet.program_id[1] = (u32)id;
    e.event_data.applet.event_type = type;
    e.timestamp_user = e.timestamp_steady = time;
    events.push_back(e);
}
static void played(u64 id, AccountUid u, u64 from, u64 to) {
    applet(id, PdmAppletEventType_Launch, from);
    PdmPlayEvent e = {};
    e.play_event_type = PdmPlayEventType_Account;
    for (int k = 0; k < 4; k++) e.event_data.account.uid[k] = (u32)(u.uid[k / 2] >> (k % 2 ? 0 : 32));
    e.timestamp_user = e.timestamp_steady = from;
    events.push_back(e);
    applet(id, PdmAppletEventType_InFocus, from);
    applet(id, PdmAppletEventType_OutOfFocus, to);
    applet(id, PdmAppletEventType_Exit, to);
}

Result pdmqryQueryPlayEvent(s32 at, PdmPlayEvent * out, s32 count, s32 * got) {
    *got = std::max(0, std::min(count, (s32)events.size() - at));
    std::copy_n(events.begin() + at, *got, out);
    return 0;
}
Result pdmqryQueryPlayStatisticsByApplicationIdAndUserAccountId(u64 id, AccountUid u, bool, PdmPlayStatistics * s) {
    if (u.uid[0] != ANA.uid[0]) return 1;
    if (id == HOST) *s = {1000, 9000, 1600ull * 1000000000, 2};       // one launch as a host, one as itself
    else if (id == OTHER) *s = {5000, 5100, 100ull * 1000000000, 1};
    else return 1;
    return 0;
}
Result accountListAllUsers(AccountUid * out, s32, s32 * n) { return out[0] = ANA, out[1] = BEA, *n = 2, 0; }

bool operator ==(const AccountUid & a, const AccountUid & b) { return a.uid[0] == b.uid[0] && a.uid[1] == b.uid[1]; }

namespace NX {
    Title::Title(const TitleID id, const std::string & name, const std::string &, const std::string &) : titleID_(id), is_installed(false), name_(name), ptr(nullptr), size(0), is_known(!isCode(name)) {}
    bool Title::isKnown() { return this->is_known; }
    TitleID Title::titleID() { return this->titleID_; }
    std::string Title::name() { return this->name_; }
    Title::~Title() {}
}
namespace Utils::Time {
    struct tm getTmForCurrentTime() { time_t t = 2000000000; return *localtime(&t); }
    uint32_t posixTimestampToPdm(uint64_t t) { return (uint32_t)t; }    // (not converted, to compare)
}

int main() {
    // The host with hbmenu over it for 1000 s, another title, and the host itself for 600 s
    played(HOST, ANA, 1000, 2000);
    played(OTHER, ANA, 5000, 5100);
    played(HOST, ANA, 8400, 9000);

    const char * path = "/tmp/playdata_test.tsv";
    FILE * f = fopen(path, "w");
    fputs("1100\t1100\t1200\ttitle:0100aabbccdd0000\tGame\t/c\n"
          "1100\t1300\t1500\ttitle:0100aabbccdd0000\tGame\t/c\n"
          "1100\t1300\t1500\ttitle:0100aabbccdd0000\tGame\t/c\n"    // twice: a power cut
          "1600\t1600\t1650\tGBA:Star.gba\tStar\t/s\n"
          "garbage\n1\t2\n"
          "7000\t7000\t7040\ttitle:0100aabbccdd0000\tGame\t/c\n", f);     // the console's log says nothing of this one
    fclose(f);
    std::vector<NX::TrackedSession> read = NX::readTrackedSessions({"/tmp/not-there", path});
    remove(path);
    assert(read.size() == 3 && read[0].stretches.size() == 2 && read[0].playtime() == 300);
    const u64 star = read[1].titleID;
    assert(star == NX::keyToTitleID("GBA:Star.gba") && star >> 60 == 0xE);

    NX::PlayData data;
    data.applyTrackedSessions(read);

    auto recent = [&data](u64 id, u64 from, u64 to, AccountUid u) {
        NX::RecentPlayStatistics * s = data.getRecentStatisticsForTitleAndUser(id, from, to, u);
        std::pair<u32, u32> got(s->playtime, s->launches);
        delete s;
        return got;
    };
    typedef std::pair<u32, u32> P;
    assert(recent(HOST, 0, 7999, ANA) == P(0, 0));          // no longer the host's
    assert(recent(HOST, 0, 20000, ANA) == P(600, 1));       // but its own time stays
    assert(recent(OTHER, 0, 20000, ANA) == P(100, 1));
    assert(recent(GAME, 0, 6000, ANA) == P(300, 1));        // the user that opened the host
    assert(recent(GAME, 0, 6000, BEA) == P(0, 0));
    assert(recent(GAME, 0, 20000, BEA) == P(40, 1));        // whose it was isn't known: everyone's
    assert(recent(GAME, 1350, 20000, ANA) == P(190, 2));    // cut by the period's start
    assert(recent(star, 0, 20000, ANA) == P(50, 1));
    NX::RecentPlayStatistics * all = data.getRecentStatisticsForUser(0, 20000, ANA);
    assert(all->playtime == 300 + 50 + 100 + 40 + 600 && all->launches == 5);
    delete all;

    auto stats = [&data](u64 id, AccountUid u) {
        NX::PlayStatistics * s = data.getStatisticsForUser(id, u);
        NX::PlayStatistics got = *s;
        delete s;
        return got;
    };
    assert(stats(HOST, ANA).playtime == 600 && stats(HOST, ANA).launches == 1);
    NX::PlayStatistics g = stats(GAME, ANA);
    assert(g.playtime == 340 && g.launches == 2 && g.firstPlayed == 1100 && g.lastPlayed == 7040);
    assert(stats(GAME, BEA).playtime == 40 && stats(OTHER, BEA).launches == 0);

    std::vector<NX::PlaySession> sessions = data.getPlaySessionsForUser(GAME, ANA);
    assert(sessions.size() == 2 && sessions[0].startTimestamp == 1100 && sessions[0].endTimestamp == 1500 && sessions[0].playtime == 300);

    // All of it, for backups: what a launcher opened, and what none did
    std::vector<NX::TrackedSession> whole = data.allSessions();
    assert(whole.size() == 5 && whole[0].key == "title:0100aabbccdd0000" && whole[0].name == "Game" && whole[0].stretches == read[0].stretches && whole[0].users == NX::userKey(ANA));
    assert(whole[2].key == "own:0100222200000000" && whole[2].playtime() == 100 && whole[3].users == NX::userKey(ANA) + "," + NX::userKey(BEA));
    assert(NX::keyToTitleID(whole[4].key) == HOST && whole[4].playtime() == 600);

    // Brought back: what the console's totals have from before its log began isn't counted twice, unlike what they never had
    auto old = [](u64 id, u64 from, u64 to) { return NX::UserSession{{id, "", "", {{from, to}}, "own:x"}, {ANA}}; };
    data.tracked.push_back(old(OTHER, 6000, 6100));
    assert(stats(OTHER, ANA).playtime == 100);
    data.tracked.push_back(old(OTHER, 2000, 2030));
    assert(stats(OTHER, ANA).playtime == 130 && stats(OTHER, ANA).firstPlayed == 2000);
    data.tracked.resize(3);

    // Imported events go before the console's own, but for those that are in both
    auto event = [](u64 t) { return new NX::PlayEvent{NX::PlayEvent_Applet, {}, HOST, NX::Applet_Launch, t, t}; };
    std::vector<NX::PlayEvent *> own = {event(50), event(60)}, imported = {event(10), event(50)};
    std::vector<NX::PlayEvent *> merged = data.mergePlayEvents(own, imported);
    assert(merged.size() == 3 && merged[0]->clockTimestamp == 10 && merged[1]->clockTimestamp == 50 && merged[2]->clockTimestamp == 60);
    for (NX::PlayEvent * e : merged) delete e;

    std::vector<NX::Title *> missing = data.getMissingTitles({});
    assert(missing.size() == 2 && data.eventTitleIDs().size() == 4);
    for (NX::Title * t : missing) delete t;

    // The last title crashed: it has no exit
    played(OTHER, ANA, 10000, 10300);
    events.pop_back();
    NX::PlayData crashed;
    NX::RecentPlayStatistics * last = crashed.getRecentStatisticsForTitleAndUser(OTHER, 9500, 20000, ANA);
    assert(last->playtime == 300 && last->launches == 1 && crashed.getPlaySessionsForUser(OTHER, ANA).back().endTimestamp == 10300);
    delete last;
    events.pop_back();                                      // or it's the one this app runs over
    NX::PlayData open;
    last = open.getRecentStatisticsForTitleAndUser(OTHER, 9500, 20000, ANA);
    assert(last->playtime == 0 && last->launches == 0);
    delete last;
    puts("playdata: ok");
}
