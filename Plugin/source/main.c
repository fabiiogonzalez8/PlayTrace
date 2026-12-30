// kaiHEN plugin: looks every few seconds at which game of nx2-flow or NUPlay runs, and writes its play time (tracker.h).
#include <switch.h>
#include <kaihen/plugin.h>

#include "tracker.h"

u32 __nx_applet_type = AppletType_None;
size_t __nx_heap_size = 0x200000;

void __appInit(void) {}
void __appExit(void) {}

// The console's own play log says when a title goes to the background. When it says nothing of this one, it is taken as on screen.
static bool on_screen(u64 program) {
    static PdmPlayEvent events[32];
    s32 total = 0, first = 0, last = 0, got = 0;
    if (R_FAILED(pdmqryGetAvailablePlayEventRange(&total, &first, &last)) || total <= 0) return true;
    const s32 from = last - 31 > first ? last - 31 : first;
    if (R_FAILED(pdmqryQueryPlayEvent(from, events, 32, &got))) return true;
    for (s32 k = got - 1; k >= 0; k--) {
        const PdmPlayEvent *e = &events[k];
        if (e->play_event_type != PdmPlayEventType_Applet) continue;
        const u64 id = (u64)e->event_data.applet.program_id[0] << 32 | e->event_data.applet.program_id[1];
        if (id != program) continue;
        return e->event_data.applet.event_type != PdmAppletEventType_OutOfFocus &&
               e->event_data.applet.event_type != PdmAppletEventType_OutOfFocus4;
    }
    return true;
}

static void run(void *arg) {
    (void)arg;
    Handle ready;
    Result rc = pluginRuntimeInitialize(&ready);
    if (R_FAILED(rc)) return;
    svcSignalEvent(ready);

    rc = fsInitialize();
    if (R_SUCCEEDED(rc)) rc = fsdevMountSdmc();
    if (R_FAILED(rc)) {
        fsExit();
        pluginRuntimeExit();
        return;
    }
    static Tracker t;
    track_start(&t, "sdmc:");
    const Result time_rc = timeInitialize(), pm_rc = pmdmntInitialize(), info_rc = pminfoInitialize(), pdm_rc = pdmqryInitialize();
    // The knob for a system whose log reads differently: with this file, time at the HOME menu counts too
    const bool focus = R_SUCCEEDED(pdm_rc);
    FILE *f = track_open("sdmc:", TRACK_DIR "/plugin.log", "w");
    if (f) {
        fprintf(f, "time %x, pm:dmnt %x, pm:info %x, pdm:qry %x (0: it works; the first two are needed)\nthe HOME menu %s the count (unless there is an ignore-focus file)\n",
                time_rc, pm_rc, info_rc, pdm_rc, focus ? "pauses" : "doesn't pause");
        fclose(f);
    }
    rc = R_FAILED(time_rc) ? time_rc : pm_rc;
    if (R_SUCCEEDED(rc)) {
        for (;;) {
            u64 now = 0, pid = 0, program = 0;
            if (R_FAILED(pmdmntGetApplicationProcessId(&pid))) pid = 0;
            if (pid && (R_FAILED(info_rc) || R_FAILED(pminfoGetProgramId(&program, pid))) && R_FAILED(pmdmntGetProgramId(&program, pid))) program = 0;
            if (R_SUCCEEDED(timeGetCurrentTime(TimeType_UserSystemClock, &now)))
                track_step(&t, (s64)now, pid, program, !focus || !program || track_exists("sdmc:", TRACK_DIR "/ignore-focus") || on_screen(program));
            svcSleepThread(TRACK_POLL * 1000000000ll);
        }
    }
    timeExit();
    fsdevUnmountAll();
    fsExit();
    pluginRuntimeExit();
}

// (a plugin's own stack is 8 KB, too little for the file functions)
int main(void) {
    static Thread thread;
    Result rc = threadCreate(&thread, run, NULL, NULL, 0x20000, 0x2C, -2);
    if (R_SUCCEEDED(rc)) rc = threadStart(&thread);
    if (R_SUCCEEDED(rc)) rc = threadWaitForExit(&thread);
    return rc;
}
