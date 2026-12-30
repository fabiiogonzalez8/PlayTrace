#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <kaihen.h>
#include "nx/Tracker.hpp"

#ifndef TRACKER_SOURCE
#define TRACKER_SOURCE "romfs:/nx-activity-tracker.nso"
#define TRACKER_FOLDER "/kaihen/plugins/nx-activity-tracker"
#endif

namespace NX {
    // From kaiHEN's protocol.h of 2026-12-06 on, newer than the one in ounce-devkit's package
    enum { RunPluginAction = 100, GetPluginActionStatus = 101 };
    enum { ActionStart = 1, ActionForceRestart = 5 };
    enum { PhaseFinished = 3 };
    enum { OutcomeRunning = 2, OutcomePublished = 3 };
    struct ActionRequest { HenPluginName name; u32 action, reserved; };
    struct ActionStatus { u32 phase, stage; Result result; u32 outcome; u64 process_id; };
    static_assert(sizeof(ActionRequest) == 72 && sizeof(ActionStatus) == 24);
    static const Result BUSY = 0x95c, UNKNOWN_PROCESS = 0xb5c;

    static std::string readFile(const char * path) {
        std::ifstream in(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), {});
    }

    // Returns false if the card doesn't take it. A file cut short is replaced the next time, and kaiHEN refuses it.
    static bool install(const std::string & plugin) {
        std::error_code ec;
        std::filesystem::create_directories(TRACKER_FOLDER, ec);
        const char * path = TRACKER_FOLDER "/nx-activity-tracker.nso";
        std::ofstream(path, std::ios::binary | std::ios::trunc) << plugin;
        return readFile(path) == plugin;
    }

    static Result runAction(Service * hen, u32 action) {
        ActionRequest request = {{"nx-activity-tracker"}, action, 0};
        Result rc = BUSY;
        for (int i = 0; i < 50 && rc == BUSY; i++) {
            if (i) svcSleepThread(100000000);
            rc = serviceDispatchIn(hen, RunPluginAction, request);
        }
        return rc;
    }

    TrackerState startTracker(Result * out_rc) {
        *out_rc = 0;
        const std::string plugin = readFile(TRACKER_SOURCE);
        const bool changed = readFile(TRACKER_FOLDER "/nx-activity-tracker.nso") != plugin;
        if (plugin.empty() || (changed && !install(plugin))) return TrackerState::NoCard;

        Service ro, hen;
        Result rc = kaihenGetRoSession(&ro);
        if (R_SUCCEEDED(rc)) rc = kaihenOpenHomebrewSession(&ro, &hen);
        if (R_FAILED(rc)) {
            *out_rc = rc;
            return TrackerState::NoKaiHEN;
        }

        // (forced, as the plugin doesn't listen to a request to close: it saves as it goes)
        rc = runAction(&hen, changed ? ActionForceRestart : ActionStart);
        TrackerState state = TrackerState::Failed;
        if (rc == MAKERESULT(Module_Libnx, LibnxError_AlreadyInitialized) || (rc == UNKNOWN_PROCESS && !changed)) {
            rc = 0;
            state = TrackerState::Running;
        } else if (rc == KAIHEN_RESULT_UNKNOWN_COMMAND) {
            state = TrackerState::OldKaiHEN;
        } else if (R_SUCCEEDED(rc)) {
            ActionStatus status = {};
            for (int i = 0; i < 200 && status.phase != PhaseFinished; i++) {
                svcSleepThread(100000000);
                rc = serviceDispatchOut(&hen, GetPluginActionStatus, status);
                if (R_FAILED(rc)) break;
            }
            if (R_SUCCEEDED(rc)) rc = status.result;
            if (R_SUCCEEDED(rc) && status.phase == PhaseFinished && (status.outcome == OutcomeRunning || status.outcome == OutcomePublished))
                state = TrackerState::Started;
        }
        serviceClose(&hen);
        *out_rc = rc;
        return state;
    }
};
