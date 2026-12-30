#include <cctype>
#include <dirent.h>
#include <set>
#include <sstream>
#include <sys/stat.h>
#include "nx/Backup.hpp"

#define CONFIG_DIR "/config/NX-Activity-Log"
#define CUSTOM_DIR "/switch/NX-Activity-Log/custom"

namespace NX {
    // Written aside first: a full card or a power cut leaves the old file (the console doesn't rename over one)
    static bool writeFile(const std::string & path, const std::string & data) {
        const std::string tmp = path + ".tmp";
        std::ofstream file(tmp, std::ios::binary | std::ios::trunc);
        file << data;
        file.close();
        if (!file.good()) {
            remove(tmp.c_str());
            return false;
        }
        remove(path.c_str());
        return rename(tmp.c_str(), path.c_str()) == 0;
    }

    static bool readFile(const std::string & path, std::string & data) {
        std::ifstream file(path, std::ios::binary);
        std::ostringstream all;
        if (!file.is_open()) {
            return false;
        }
        if (file.peek() != EOF) {
            all << file.rdbuf();
        }
        data = all.str();
        return !file.bad();
    }

    static std::vector<std::string> filesIn(const std::string & dir) {
        std::vector<std::string> names;
        DIR * d = opendir(dir.c_str());
        while (struct dirent * e = d == nullptr ? nullptr : readdir(d)) {
            if (e->d_name[0] != '.') {
                names.push_back(e->d_name);
            }
        }
        if (d != nullptr) {
            closedir(d);
        }
        return names;
    }

    // Copies what is there. False if some of it couldn't be
    static bool copyAll(const std::string & from, const std::string & to, const std::vector<std::string> & names) {
        bool good = true;
        std::string data;
        for (const std::string & name : names) {
            if (readFile(from + "/" + name, data)) {
                good = writeFile(to + "/" + name, data) && good;
            }
        }
        return good;
    }

    static std::string clean(std::string s) {
        std::replace_if(s.begin(), s.end(), [](unsigned char c) { return c < 0x20; }, ' ');
        return s;
    }

    static std::string lower(std::string s) {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
        return s;
    }

    bool saveBackup(const std::string & root, const std::string & name, const std::vector<TrackedSession> & sessions, const UserNames & users) {
        const std::string dir = root + BACKUP_DIR "/" + name;
        for (const std::string & d : {root + BACKUP_DIR, dir, dir + "/custom"}) {
            mkdir(d.c_str(), 0777);
        }
        std::ostringstream names, list;
        for (const std::pair<std::string, std::string> & u : users) {
            names << u.first << '\t' << clean(u.second) << '\n';
        }
        for (const TrackedSession & s : sessions) {
            for (const std::pair<uint64_t, uint64_t> & t : s.stretches) {
                list << s.start() << '\t' << t.first << '\t' << t.second << '\t' << clean(s.key) << '\t' << clean(s.name) << '\t' << clean(s.cover) << '\t' << s.users << '\n';
            }
        }
        // (the sessions last: a backup without them isn't whole)
        return copyAll(root + CONFIG_DIR, dir, {"config.ini", "hidden.conf", "adjustments.conf", "theme.ini", "background.png"})
            && copyAll(root + CUSTOM_DIR, dir + "/custom", filesIn(root + CUSTOM_DIR))
            && writeFile(dir + "/users.tsv", names.str()) && writeFile(dir + "/sessions.tsv", list.str());
    }

    std::vector<std::string> listBackups(const std::string & root) {
        std::vector<std::string> names = filesIn(root + BACKUP_DIR);
        names.erase(std::remove_if(names.begin(), names.end(), [&root](const std::string & name) {
            struct stat st;
            return stat((root + BACKUP_DIR "/" + name + "/sessions.tsv").c_str(), &st) != 0;
        }), names.end());
        std::sort(names.rbegin(), names.rend());
        return names;
    }

    bool restoreBackup(const std::string & root, const std::string & name, const UserNames & here) {
        const std::string dir = root + BACKUP_DIR "/" + name;
        std::string data, line;
        if (!readFile(dir + "/sessions.tsv", data)) {
            return false;
        }

        // The user here for each one there
        UserNames known;
        std::string users;
        readFile(dir + "/users.tsv", users);
        std::istringstream names(users);
        while (std::getline(names, line)) {
            const size_t tab = line.find('\t');
            if (tab == std::string::npos) {
                continue;
            }
            const std::string id = lower(line.substr(0, tab)), called = line.substr(tab + 1);
            std::string now = id;
            if (std::none_of(here.begin(), here.end(), [&id](const auto & u) { return lower(u.first) == id; })) {
                for (const std::pair<std::string, std::string> & u : here) {
                    if (clean(u.second) == called) {
                        now = lower(u.first);
                    }
                }
            }
            known.push_back({id, now});
        }
        auto userHere = [&known](const std::string & id) {
            for (const std::pair<std::string, std::string> & u : known) {
                if (u.first == lower(id)) {
                    return u.second;
                }
            }
            return lower(id);
        };

        // Sessions: after those of an earlier restore
        std::string all;
        readFile(root + RESTORED_FILE, all);
        std::set<std::string> lines;
        std::istringstream before(all), added(data);
        while (std::getline(before, line)) {
            lines.insert(line);
        }
        while (std::getline(added, line)) {
            const size_t tab = line.rfind('\t');
            if (tab == std::string::npos) {
                continue;
            }
            std::istringstream ids(line.substr(tab + 1));
            std::string id, mapped;
            while (std::getline(ids, id, ',')) {
                mapped += (mapped.empty() ? "" : ",") + userHere(id);
            }
            line = line.substr(0, tab + 1) + mapped;
            if (lines.insert(line).second) {
                all += line + "\n";
            }
        }
        mkdir((root + CUSTOM_DIR).c_str(), 0777);
        if (!writeFile(root + RESTORED_FILE, all)) {
            return false;
        }

        // Title:user:seconds
        bool good = true;
        if (readFile(dir + "/adjustments.conf", data)) {
            std::istringstream file(data);
            std::string out;
            while (std::getline(file, line)) {
                if (line.size() > 50 && line[16] == ':' && line[49] == ':') {
                    out += line.substr(0, 17) + userHere(line.substr(17, 32)) + line.substr(49) + "\n";
                }
            }
            good = writeFile(root + CONFIG_DIR "/adjustments.conf", out);
        }
        good = copyAll(dir, root + CONFIG_DIR, {"config.ini", "hidden.conf", "theme.ini", "background.png"}) && good;
        return copyAll(dir + "/custom", root + CUSTOM_DIR, filesIn(dir + "/custom")) && good;
    }

    std::vector<TrackedSession> missingSessions(const std::vector<TrackedSession> & restored, const std::vector<TrackedSession> & known, const std::vector<std::pair<uint64_t, uint64_t>> & logged) {
        std::vector<TrackedSession> out;
        for (const TrackedSession & r : restored) {
            auto same = [&r](const TrackedSession & t) { return t.start() < r.end() && t.end() > r.start(); };
            // Of a title itself, the console's log is better. A launcher's game is what the log has as the title it ran over
            const bool own = r.key.rfind("own:", 0) == 0;
            if (std::none_of(known.begin(), known.end(), same) && (out.empty() || out.back().end() <= r.start())
                && !(own && std::any_of(logged.begin(), logged.end(), [&r](const auto & l) { return l.first < r.end() && l.second > r.start(); }))) {
                out.push_back(r);
            }
        }
        return out;
    }
};
