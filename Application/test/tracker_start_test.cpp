// startTracker against a made-up kaiHEN and SD card, in the current folder ("make test")
#undef NDEBUG
#include <cassert>
#define TRACKER_SOURCE "in.nso"
#define TRACKER_FOLDER "sd/kaihen/plugins/nx-activity-tracker"
#include "../source/nx/Tracker.cpp"
using S = NX::TrackerState;
Result ro_rc, start_rc, finish_rc;
int busy, waits, starts;
u32 last_action;

int main() {
    const char *installed = TRACKER_FOLDER "/nx-activity-tracker.nso";
    std::filesystem::remove_all("sd");
    std::ofstream("in.nso", std::ios::binary) << std::string("NSO0\0one", 8);
    Result rc;
    // First time: installed and started, even if kaiHEN is busy for a while
    busy = 3, waits = 5;
    assert(NX::startTracker(&rc) == S::Started && rc == 0 && last_action == 5);
    assert(NX::readFile(installed) == std::string("NSO0\0one", 8));
    // Same file, and it runs: left alone
    start_rc = MAKERESULT(Module_Libnx, LibnxError_AlreadyInitialized);
    assert(NX::startTracker(&rc) == S::Running && rc == 0 && last_action == 1);
    start_rc = 0xb5c;
    assert(NX::startTracker(&rc) == S::Running);
    // A newer .nro replaces it
    start_rc = 0;
    std::ofstream("in.nso", std::ios::binary) << "NSO0two";
    assert(NX::startTracker(&rc) == S::Started && last_action == 5 && NX::readFile(installed) == "NSO0two");
    // What can go wrong
    start_rc = KAIHEN_RESULT_UNKNOWN_COMMAND;
    assert(NX::startTracker(&rc) == S::OldKaiHEN);
    start_rc = 0, finish_rc = 0x55c;
    assert(NX::startTracker(&rc) == S::Failed && rc == 0x55c);
    finish_rc = 0, waits = 100000;
    assert(NX::startTracker(&rc) == S::Failed);
    waits = 0, busy = 100000;
    assert(NX::startTracker(&rc) == S::Failed && rc == 0x95c);
    busy = 0, ro_rc = 7;
    assert(NX::startTracker(&rc) == S::NoKaiHEN && rc == 7);
    std::filesystem::remove("in.nso");
    assert(NX::startTracker(&rc) == S::NoCard);
    puts("start: ok");
}
