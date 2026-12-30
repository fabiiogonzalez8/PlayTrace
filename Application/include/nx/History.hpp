#ifndef HISTORY_HPP
#define HISTORY_HPP

#include <string>
#include <vector>
#include "nx/Sessions.hpp"

// Works out play sessions without the plugin: the launchers note when each game was started, and the console's log says when
// the title that hbmenu was opened over was on screen
namespace NX {
    struct Launch {
        uint64_t when;
        bool relaunch;      // The console closes the title and opens it again as the game (LayeredFS)
        std::string key;    // As in sessions.tsv. Empty: no game from here on
        std::string name;
        std::string cover;
    };

    // A title in the console's log, from launch to exit
    struct HostRun {
        uint64_t start;
        uint64_t end;
        std::vector<std::pair<uint64_t, uint64_t>> focus;
    };

    // Every start known: those noted by the launchers now, and those seen by earlier calls. Sorted, and saved for the next one.
    std::vector<Launch> collectLaunches(const std::string & root, uint64_t now);

    // Leaves out what overlaps the sessions measured by the plugin
    std::vector<TrackedSession> sessionsFromLaunches(const std::vector<Launch> &, const std::vector<HostRun> &, const std::vector<TrackedSession> & tracked);
};

#endif
