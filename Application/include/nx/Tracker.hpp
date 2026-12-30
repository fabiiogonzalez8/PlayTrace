#ifndef NX_TRACKER_HPP
#define NX_TRACKER_HPP

#include <switch.h>

namespace NX {
    enum class TrackerState { Running, Started, OldKaiHEN, NoKaiHEN, NoCard, Failed };

    // Puts the plugin inside this .nro on the SD card, and has kaiHEN start it without a restart of the console.
    // From then on kaiHEN starts it at each boot. *out_rc is what failed.
    TrackerState startTracker(Result * out_rc);
};

#endif
