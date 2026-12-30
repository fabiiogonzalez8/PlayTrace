#ifndef SESSIONS_HPP
#define SESSIONS_HPP

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

// Reads what the kaiHEN plugin writes (Plugin/source/tracker.h): play sessions of games run by nx2-flow and NUPlay
namespace NX {
    struct TrackedSession {
        uint64_t titleID;       // The game's, or one made from its console and file name for an emulator's
        std::string name;
        std::string cover;      // Path of its picture without the extension
        std::vector<std::pair<uint64_t, uint64_t>> stretches;   // Start + end of each stretch between pauses
        std::string key;        // As written in sessions.tsv
        std::string users = ""; // Whose it is, if known: 32 hex digits each, with commas between

        uint64_t start() const { return stretches.front().first; }
        uint64_t end() const { return stretches.back().second; }
        uint64_t playtime() const {
            uint64_t total = 0;
            for (const std::pair<uint64_t, uint64_t> & s : stretches) {
                total += s.second - s.first;
            }
            return total;
        }
    };

    // "title:<16 hex digits>" is a real title ID, and "own:" one that no launcher opened. Anything else is hashed (FNV-1a), with a top digit that no title has.
    inline uint64_t keyToTitleID(const std::string & key) {
        if (key.rfind("title:", 0) == 0) {
            return std::strtoull(key.c_str() + 6, nullptr, 16);
        }
        if (key.rfind("own:", 0) == 0) {
            return std::strtoull(key.c_str() + 4, nullptr, 16);
        }
        uint64_t hash = 0xcbf29ce484222325;
        for (const char c : key) {
            hash = (hash ^ static_cast<unsigned char>(c)) * 0x100000001b3;
        }
        return (hash >> 4) | 0xE000000000000000;
    }

    // What a game is for, and what opened it ("" if not known)
    struct Origin {
        std::string console;
        std::string launcher;

        std::string text() const {
            return console.empty() || launcher.empty() ? console + launcher : console + "  \u00B7  " + launcher;
        }
    };

    // From its title ID, and from the key and cover of a session (both empty if it has none)
    inline Origin originOf(uint64_t titleID, const std::string & key, const std::string & cover) {
        static const char * const names[][2] = {
            {"NX1", "Switch"}, {"NX2", "Switch 2"}, {"PSX", "PS1"}, {"MD", "Mega Drive"}, {"SATURN", "Saturn"}, {"DC", "Dreamcast"}
        };
        Origin origin;
        const std::string tag = key.substr(0, key.find(':'));
        if (tag.empty() || tag == "title" || tag == "own") {
            origin.console = titleID >> 56 == 0x04 ? "Switch 2" : titleID >> 56 == 0x01 ? "Switch" : "";
        } else {
            origin.console = tag;
            for (const char * const (& name)[2] : names) {
                if (tag == name[0]) {
                    origin.console = name[1];
                }
            }
        }
        if (!key.empty() && tag != "own") {
            origin.launcher = cover.rfind("/nx2-flow/", 0) == 0 ? "nx2-flow" : "NUPlay";
        }
        return origin;
    }

    // Reads all sessions, oldest first. Damaged lines are skipped, and a line present twice is taken once.
    inline std::vector<TrackedSession> readTrackedSessions(const std::vector<std::string> & paths) {
        std::vector<TrackedSession> sessions;
        std::vector<uint64_t> ids;      // Session start written in the file, for each of sessions

        for (const std::string & path : paths) {
            std::ifstream file(path);
            std::string line;
            while (std::getline(file, line)) {
                std::vector<std::string> field;
                size_t from = 0, tab;
                while ((tab = line.find('\t', from)) != std::string::npos) {
                    field.push_back(line.substr(from, tab - from));
                    from = tab + 1;
                }
                field.push_back(line.substr(from));
                if (field.size() != 6 && field.size() != 7) {
                    continue;
                }

                uint64_t id = std::strtoull(field[0].c_str(), nullptr, 10);
                uint64_t start = std::strtoull(field[1].c_str(), nullptr, 10);
                uint64_t end = std::strtoull(field[2].c_str(), nullptr, 10);
                uint64_t titleID = keyToTitleID(field[3]);
                if (titleID == 0 || start == 0 || end <= start) {
                    continue;
                }

                // Add to the last session if it's the same one
                if (!sessions.empty() && ids.back() == id && sessions.back().titleID == titleID) {
                    std::pair<uint64_t, uint64_t> & last = sessions.back().stretches.back();
                    if (start == last.first) {
                        last.second = std::max(last.second, end);
                    } else if (start >= last.second) {
                        sessions.back().stretches.push_back({start, end});
                    }
                    continue;
                }
                ids.push_back(id);
                sessions.push_back({titleID, field[4].empty() ? field[3] : field[4], field[5], {{start, end}}, field[3], field.size() == 7 ? field[6] : ""});
            }
        }

        std::stable_sort(sessions.begin(), sessions.end(), [](const TrackedSession & a, const TrackedSession & b) {
            return a.start() < b.start();
        });
        return sessions;
    }
};

#endif
