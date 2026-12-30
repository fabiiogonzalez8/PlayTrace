// A made-up kaiHEN for tracker_start_test.cpp
#pragma once
#include <switch.h>
struct Service { int unused; };
struct HenPluginName { char name[64]; };
#define KAIHEN_RESULT_UNKNOWN_COMMAND 0x1ba0a
#define MAKERESULT(module, description) ((module) | (description) << 9)
enum { Module_Libnx = 345, LibnxError_AlreadyInitialized = 3 };
extern Result ro_rc, start_rc, finish_rc;
extern int busy, waits, starts;
extern u32 last_action;
inline Result kaihenGetRoSession(Service *) { return ro_rc; }
inline Result kaihenOpenHomebrewSession(Service *, Service *) { return 0; }
inline void serviceClose(Service *) {}
inline void svcSleepThread(s64) {}
template <class T> Result serviceDispatchIn(Service *, u32, const T &in) {
    if (busy && busy--) return 0x95c;
    starts++, last_action = in.action;
    return start_rc;
}
template <class T> Result serviceDispatchOut(Service *, u32, T &out) {
    out = {};
    if (waits && waits--) { out.phase = 2; return 0; }
    out.phase = 3, out.result = finish_rc, out.outcome = finish_rc ? 0 : 2;
    return 0;
}
