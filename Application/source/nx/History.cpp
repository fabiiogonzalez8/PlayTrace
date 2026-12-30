#include <algorithm>
#include <cstring>
#include <ctime>
#include "nx/History.hpp"
#include "../../../Plugin/source/tracker.h"

// The same start noted in two places
#define SAME_START 60
// How long the console takes at most to open the title again
#define RELAUNCH 300

namespace NX {
    static uint64_t apart(uint64_t a, uint64_t b) {
        return a > b ? a - b : b - a;
    }

    // File name without folder nor extension
    static std::string stem(const std::string & file) {
        std::string base = file.substr(file.rfind('/') + 1);
        size_t dot = base.rfind('.');
        return dot == std::string::npos || dot == 0 ? base : base.substr(0, dot);
    }

    static bool isTitleID(const std::string & s) {
        return s.size() == 16 && s.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos;
    }

    static std::string titleKey(std::string id) {
        std::transform(id.begin(), id.end(), id.begin(), [](unsigned char c) { return std::tolower(c); });
        return "title:" + id;
    }

    // The tag NUPlay has for a console, from the name it writes in run.log
    static std::string consoleTag(const std::string & name) {
        static const char * const tags[][2] = {
            {"PlayStation", "PSX"}, {"PlayStation 2", "PS2"}, {"PlayStation Portable", "PSP"}, {"Game Boy", "GB"}, {"Game Boy Color", "GBC"},
            {"Game Boy Advance", "GBA"}, {"NES", "NES"}, {"Super Nintendo", "SNES"}, {"Mega Drive", "MD"}, {"Saturn", "SATURN"},
            {"Dreamcast", "DC"}, {"Nintendo 3DS", "3DS"}
        };
        for (const char * const (& tag)[2] : tags) {
            if (name == tag[0]) {
                return tag[1];
            }
        }
        return name;
    }

    static Launch emulated(uint64_t when, const std::string & tag, const std::string & file, const std::string & name) {
        return {when, false, tag + ":" + file, name, "/switch/GAMES/emulators/" + tag + "/covers/" + stem(file)};
    }

    static void fromNUPlay(const std::string & root, std::vector<Launch> & out) {
        // The last games of each console: tag, time, file, name
        struct Recent { std::string tag, file, name; uint64_t when; };
        std::vector<Recent> recent;
        std::string line;
        std::ifstream list(root + "/switch/NUPlay/recent.txt");
        while (std::getline(list, line)) {
            line.erase(line.find_last_not_of("\r") + 1);
            size_t a = line.find('\t'), b = line.find('\t', a + 1), c = line.find('\t', b + 1);
            if (a != std::string::npos && b != std::string::npos && c != std::string::npos) {
                recent.push_back({line.substr(0, a), line.substr(b + 1, c - b - 1), line.substr(c + 1), std::strtoull(line.c_str() + a + 1, nullptr, 10)});
            }
        }
        auto nameOf = [&recent](const std::string & file) {
            for (const Recent & r : recent) {
                if (r.file == file && !r.name.empty()) {
                    return r.name;
                }
            }
            return stem(file);
        };

        // Every start: "[time] what", then how it went
        std::ifstream log(root + "/switch/NUPlay/run.log");
        size_t added = 0;
        while (std::getline(log, line)) {
            line.erase(line.find_last_not_of("\r") + 1);
            const std::string result = "  envSetNextLoad rc=";
            if (line.rfind(result, 0) == 0) {
                if (added != 0 && std::strtoul(line.c_str() + result.size(), nullptr, 16) != 0) {
                    out.pop_back();
                }
                added = 0;
                continue;
            }
            size_t close = line.find("] ");
            if (line.empty() || line[0] != '[' || close == std::string::npos) {
                continue;
            }
            uint64_t when = std::strtoull(line.c_str() + 1, nullptr, 10);
            std::string what = line.substr(close + 2);
            size_t before = out.size();
            size_t at;
            if (what.rfind("game archive=", 0) == 0 && (at = what.rfind(" folder=")) != std::string::npos) {
                std::string file = what.substr(13, at - 13), id = what.substr(at + 8, 16);
                if (isTitleID(id)) {
                    out.push_back({when, false, titleKey(id), nameOf(file), "/switch/GAMES/covers/" + stem(file)});
                }
            } else if (what.rfind("launch archive=", 0) == 0 && (at = what.rfind(" port=")) != std::string::npos) {
                std::string file = what.substr(15, at - 15);
                out.push_back({when, false, "NX2:" + file, nameOf(file), "/switch/GAMES/covers/" + stem(file)});
            } else if (what == "Switch 1 (put back)") {
                out.push_back({when, false, "", "", ""});
            } else if (what.rfind("Switch 1 ", 0) == 0) {
                // The unpacked game says which title it is. Until then, its file may
                std::string file = what.substr(9);
                std::string folder = "/switch/GAMES/Switch1/" + (file.size() > 7 && file.substr(file.size() - 7) == ".nuplay" ? file : file.substr(0, file.rfind('.')) + ".nuplay");
                char id[40] = "", name[200] = "";
                std::string key = "NX1:" + file;
                at = file.find('[');
                if (track_value(root.c_str(), (folder + "/info.txt").c_str(), "title_id", '=', id, sizeof(id)) && isTitleID(id)) {
                    key = titleKey(id);
                } else if (at != std::string::npos && isTitleID(file.substr(at + 1, 16))) {
                    key = titleKey(file.substr(at + 1, 16));
                }
                track_value(root.c_str(), (folder + "/info.txt").c_str(), "title", '=', name, sizeof(name));
                out.push_back({when, true, key, name[0] ? name : nameOf(file), folder + "/icon"});
            } else if ((at = what.find(" game=")) != std::string::npos) {
                std::string tag = consoleTag(what.substr(0, at)), file = what.substr(at + 6);
                out.push_back(emulated(when, tag, file, nameOf(file)));
            }
            added = out.size() - before;
        }

        // Emulators inside NUPlay aren't in that log
        for (const Recent & r : recent) {
            Launch l = emulated(r.when, r.tag, r.file, r.name);
            if (r.tag != "NX1" && r.tag != "NX2" && std::none_of(out.begin(), out.end(), [&l](const Launch & o) {
                return apart(o.when, l.when) <= 5 && !o.key.empty();
            })) {
                out.push_back(l);
            }
        }
    }

    // How far the times of the card's files are from the clock (a whole number of quarters of an hour: a time zone)
    static int64_t cardOffset(const std::string & root) {
        std::string path = root + TRACK_DIR "/clock.tmp";
        std::ofstream(path) << "x";
        struct stat st;
        int64_t off = 0;
        if (stat(path.c_str(), &st) == 0) {
            int64_t diff = static_cast<int64_t>(st.st_mtime) - static_cast<int64_t>(std::time(nullptr));
            off = (diff + (diff < 0 ? -450 : 450)) / 900 * 900;
        }
        remove(path.c_str());
        return off;
    }

    static void fromFlow(const std::string & root, std::vector<Launch> & out) {
        const int64_t offset = cardOffset(root);
        DIR * dir = opendir((root + "/nx2-flow").c_str());
        if (dir == nullptr) {
            return;
        }
        while (struct dirent * e = readdir(dir)) {
            const std::string id = e->d_name;
            if (!isTitleID(id)) {
                continue;
            }
            const std::string key = titleKey(id), folder = root + "/nx2-flow/" + id;
            char name[200] = "";
            auto add = [&](uint64_t when, bool relaunch) {
                if (!name[0] && !track_flow_name(root.c_str(), key.c_str() + 6, name, sizeof(name))) {
                    snprintf(name, sizeof(name), "%s", key.c_str() + 6);
                }
                out.push_back({when, relaunch, key, name, "/nx2-flow/cache/" + key.substr(6)});
            };

            // Left behind when the game was closed from HOME: when it started, to the second
            uint64_t began = 0;
            std::ifstream(folder + "/running") >> began;
            if (began != 0) {
                add(began, false);
            }
            // Its last two logs were created as it started. The log of a start through LayeredFS ends as the console takes over
            struct stat st;
            for (const char * log : {"/log.txt", "/log.prev.txt"}) {
                if (stat((folder + log).c_str(), &st) == 0) {
#ifdef __SWITCH__
                    uint64_t when = st.st_ctime - offset;
#else
                    uint64_t when = st.st_mtime - offset;   // (a PC doesn't tell when a file was created)
#endif
                    if (apart(when, began) > SAME_START) {
                        add(when, false);
                    }
                }
            }
            if (stat((folder + "/layered-log.txt").c_str(), &st) == 0) {
                add(st.st_mtime - offset, true);
            }
        }
        closedir(dir);
    }

    std::vector<Launch> collectLaunches(const std::string & root, uint64_t now) {
        mkdir((root + "/switch").c_str(), 0777);
        mkdir((root + TRACK_DIR).c_str(), 0777);
        const std::string path = root + TRACK_DIR "/launches.tsv", tmp = path + ".tmp";

        // Known from before: time, relaunch, key, name, cover
        std::vector<Launch> all;
        std::ifstream file(path);
        if (!file.is_open()) {
            file.clear();
            file.open(tmp);
        }
        std::string line;
        while (std::getline(file, line)) {
            size_t t[4], from = 0;
            bool whole = true;
            for (size_t & tab : t) {
                tab = line.find('\t', from);
                whole = whole && tab != std::string::npos;
                from = tab + 1;
            }
            if (whole) {
                all.push_back({std::strtoull(line.c_str(), nullptr, 10), line[t[0] + 1] == '1', line.substr(t[1] + 1, t[2] - t[1] - 1),
                               line.substr(t[2] + 1, t[3] - t[2] - 1), line.substr(t[3] + 1)});
            }
        }
        file.close();

        std::vector<Launch> found;
        fromNUPlay(root, found);
        fromFlow(root, found);
        for (Launch & l : found) {
            // (a clock that was never set, or was ahead)
            if (l.when < 1500000000 || l.when > now) {
                continue;
            }
            for (std::string * s : {&l.key, &l.name, &l.cover}) {
                std::replace_if(s->begin(), s->end(), [](unsigned char c) { return c < 0x20; }, ' ');
            }
            // NUPlay's are exact: two quick starts of one game are two. nx2-flow's come from several files
            const uint64_t margin = l.cover.rfind("/nx2-flow/", 0) == 0 ? SAME_START : 0;
            if (std::none_of(all.begin(), all.end(), [&](const Launch & o) { return o.key == l.key && apart(o.when, l.when) <= margin; })) {
                all.push_back(l);
            }
        }
        // This app is open now, so no game is
        all.push_back({now, false, "", "", ""});
        std::stable_sort(all.begin(), all.end(), [](const Launch & a, const Launch & b) { return a.when < b.when; });

        // (the console doesn't rename over a file)
        std::ofstream save(tmp, std::ios::trunc);
        for (const Launch & l : all) {
            save << l.when << '\t' << l.relaunch << '\t' << l.key << '\t' << l.name << '\t' << l.cover << '\n';
        }
        save.close();
        if (save.good()) {
            remove(path.c_str());
            rename(tmp.c_str(), path.c_str());
        }
        return all;
    }

    // ponytail: a game that was quit without closing the title counts until the next start, or until this app or the title is closed or
    // opened, as nothing says when its launcher's menu came back. The plugin, when it runs, does see that.
    std::vector<TrackedSession> sessionsFromLaunches(const std::vector<Launch> & launches, const std::vector<HostRun> & runs, const std::vector<TrackedSession> & tracked) {
        std::vector<TrackedSession> sessions;
        for (size_t i = 0; i < launches.size(); i++) {
            const Launch & l = launches[i];
            const uint64_t id = l.key.empty() ? 0 : keyToTitleID(l.key);
            if (id == 0) {
                continue;
            }
            const HostRun * run = nullptr;
            for (const HostRun & r : runs) {
                if (l.relaunch ? r.start + 5 >= l.when && r.start <= l.when + RELAUNCH : r.start <= l.when + 5 && r.end > l.when) {
                    run = &r;
                    break;
                }
            }
            if (run == nullptr) {
                continue;
            }

            uint64_t end = run->end;
            for (size_t j = i + 1; j < launches.size(); j++) {
                if (launches[j].when > l.when) {
                    end = std::min(end, launches[j].when);
                    break;
                }
            }
            TrackedSession s = {id, l.name.empty() ? l.key : l.name, l.cover, {}, l.key};
            for (const std::pair<uint64_t, uint64_t> & f : run->focus) {
                uint64_t from = std::max(f.first, l.when), to = std::min(f.second, end);
                if (from < to) {
                    s.stretches.push_back({from, to});
                }
            }
            if (s.stretches.empty() || std::any_of(tracked.begin(), tracked.end(), [&s](const TrackedSession & t) {
                return t.start() < s.end() && t.end() > s.start();
            })) {
                continue;
            }
            sessions.push_back(s);
        }
        return sessions;
    }
};
