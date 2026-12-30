#ifndef BACKUP_HPP
#define BACKUP_HPP

#include <string>
#include <utility>
#include <vector>
#include "nx/Sessions.hpp"

#define BACKUP_DIR "/switch/NX-Activity-Log/backups"
#define RESTORED_FILE "/switch/NX-Activity-Log/restored.tsv"

// Copies of the whole history (the console's own log included), the settings, and the corrected names and covers
namespace NX {
    // 32 hex digits, and name
    typedef std::vector<std::pair<std::string, std::string>> UserNames;

    bool saveBackup(const std::string & root, const std::string & name, const std::vector<TrackedSession> &, const UserNames &);

    // Names of the whole ones, newest first
    std::vector<std::string> listBackups(const std::string & root);

    // Replaces the settings, and leaves the sessions where PlayData takes those that are missing.
    // Users that aren't on this console are looked for by name.
    bool restoreBackup(const std::string & root, const std::string & name, const UserNames &);

    // The restored sessions to add to the known ones: those at a time when there is nothing else
    std::vector<TrackedSession> missingSessions(const std::vector<TrackedSession> & restored, const std::vector<TrackedSession> & known, const std::vector<std::pair<uint64_t, uint64_t>> & logged);
};

#endif
