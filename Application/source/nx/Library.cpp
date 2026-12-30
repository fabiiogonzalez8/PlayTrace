#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>
#include <zlib.h>
#include "nx/Library.hpp"
#include "../../../Plugin/source/tracker.h"

#define KEPT TRACK_DIR "/games"
#define MAX_IMAGE (8 << 20)

namespace NX {
    static uint64_t number(const std::string & s, size_t at, int bytes) {
        uint64_t n = 0;
        for (int i = bytes; i-- > 0;) {
            n = n << 8 | (at + i < s.size() ? static_cast<unsigned char>(s[at + i]) : 0);
        }
        return n;
    }

    // Some of a file, or nothing if it isn't all there
    static bool readAt(std::ifstream & file, uint64_t at, size_t size, std::string & out) {
        out.resize(size);
        file.clear();
        return file.seekg(static_cast<std::streamoff>(at)) && file.read(&out[0], size);
    }

    static std::string readFile(const std::string & path, size_t most) {
        std::ifstream file(path, std::ios::binary);
        std::string out;
        if (file.is_open()) {
            out.resize(most);
            file.read(&out[0], most);
            out.resize(file.gcount());
        }
        return out;
    }

    static std::string lower(std::string s) {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
        return s;
    }

    static std::string base(const std::string & path) {
        return path.substr(path.rfind('/') + 1);
    }

    static std::string noEnding(const std::string & path) {
        size_t dot = path.rfind('.'), slash = path.rfind('/');
        return dot == std::string::npos || dot == 0 || (slash != std::string::npos && dot <= slash + 1) ? path : path.substr(0, dot);
    }

    // A file's name without its endings nor what is in brackets
    static std::string plainName(std::string name) {
        name = base(name);
        for (const char * end : {".001", ".nup", ".nsp", ".nsz", ".xci", ".xcz", ".nuplay"}) {
            const size_t n = std::strlen(end);
            if (name.size() > n && lower(name.substr(name.size() - n)) == end) {
                name.resize(name.size() - n);
            }
        }
        for (size_t a; (a = name.find('[')) != std::string::npos;) {
            size_t b = name.find(']', a);
            name.erase(a, b == std::string::npos ? b : b - a + 1);
        }
        size_t from = name.find_first_not_of(' '), to = name.find_last_not_of(' ');
        return from == std::string::npos ? "" : name.substr(from, to - from + 1);
    }

    static uint64_t idInName(const std::string & name) {
        for (size_t at = name.find('['); at != std::string::npos; at = name.find('[', at + 1)) {
            if (name.size() > at + 17 && name[at + 17] == ']' && name.find_first_not_of("0123456789abcdefABCDEF", at + 1) == at + 17) {
                return std::strtoull(name.c_str() + at + 1, nullptr, 16);
            }
        }
        return 0;
    }

    static uint64_t idInNpdm(const std::string & npdm) {
        const uint64_t at = number(npdm, 0x70, 4);
        return npdm.compare(0, 4, "META") == 0 && at + 0x18 <= npdm.size() && npdm.compare(at, 4, "ACI0") == 0 ? number(npdm, at + 0x10, 8) : 0;
    }

    // An NSP says it in the name of its ticket
    static uint64_t idInNsp(const std::string & path) {
        const std::string head = readFile(path, 0x10000);
        uint64_t id = 0;
        for (size_t at = 0; head.compare(0, 4, "PFS0") == 0 && (at = head.find(".tik", at)) != std::string::npos; at++) {
            if (at >= 32 && (id == 0 || (id & 0xFFF) != 0)) {
                id = std::strtoull(head.substr(at - 32, 16).c_str(), nullptr, 16);
            }
        }
        return id;
    }

    std::string nameFromNacp(const std::string & nacp, int wanted) {
        const size_t each = 0x300;
        if (nacp.size() < 0x3216) {
            return "";
        }
        std::string names = nacp.substr(0, 16 * each);
        // Newer titles have them compressed
        if (nacp[0x3215] == 1) {
            std::string packed = nacp.substr(2, std::min<size_t>(number(nacp, 0, 2), 0x2FFE));
            names.assign(32 * each, 0);
            z_stream z = {};
            z.next_in = reinterpret_cast<Bytef *>(&packed[0]);
            z.avail_in = packed.size();
            z.next_out = reinterpret_cast<Bytef *>(&names[0]);
            z.avail_out = names.size();
            if (inflateInit2(&z, -MAX_WBITS) != Z_OK) {
                return "";
            }
            inflate(&z, Z_FINISH);
            inflateEnd(&z);
        }
        for (int i = -1; i < static_cast<int>(names.size() / each); i++) {
            const std::string name = names.substr((i < 0 ? wanted : i) * each, 0x200);
            if (name[0] != 0) {
                return name.substr(0, name.find('\0'));
            }
        }
        return "";
    }

    Library::Library(const std::string & root, int language) : root(root), language(language), scanned(false) {}

    // Where NUPlay has a console's games: the usual folder, or the one chosen by the user
    std::string Library::folderOf(const std::string & tag) {
        char own[400];
        if (track_value(this->root.c_str(), "/switch/NUPlay/folders.txt", tag.c_str(), '\t', own, sizeof(own))) {
            return std::strcmp(own, "/") == 0 ? "" : own;
        }
        return tag == "NX1" || tag == "NX2" ? "/switch/GAMES" : "/switch/GAMES/emulators/" + tag;
    }

    // ponytail: a NUP in parts is read only if its description is in the first (nx2-flow keeps what it read of the others)
    bool Library::readNup(const std::string & path, uint64_t & id, GameInfo * info) {
        std::ifstream file(this->root + path, std::ios::binary);
        std::string head, toc, block;
        if (!file.is_open() || !readAt(file, 0, 0x80, head) || head.compare(0, 4, std::string("NUP\1", 4)) != 0) {
            return false;
        }
        const uint32_t count = number(head, 0x48, 4);
        if (count == 0 || count > 256 || !readAt(file, number(head, 8, 8), 0x30 + count * 0x40, toc) || toc.compare(0, 4, std::string("TOC\1", 4)) != 0) {
            return false;
        }

        // The game itself, then its updates
        uint64_t update = 0, program = 0;
        id = 0;
        for (int kind = 0; kind < 2; kind++) {
            for (uint32_t k = 0; k < count; k++) {
                const size_t p = 0x30 + k * 0x40;
                if (toc[p + 0x18] != kind) {
                    continue;
                }
                uint64_t & known = (kind == 0 ? id : update);
                known = known == 0 ? number(toc, p, 8) : known;
                const uint32_t size = number(toc, p + 0x28, 4);
                if ((info == nullptr && known != 0) || size > MAX_IMAGE || !readAt(file, number(toc, p + 0x20, 8), size, block)) {
                    continue;
                }
                // Facts, numbered from where the program's description is
                int first = -1;
                std::string text;
                for (size_t at = 0; at + 8 <= block.size();) {
                    const int type = number(block, at, 2);
                    const uint64_t n = number(block, at + 4, 4);
                    at += 8;
                    if (n > block.size() - at) {
                        break;
                    }
                    const std::string fact = block.substr(at, n);
                    at += n;
                    if (first < 0 && fact.compare(0, 4, "META") == 0) {
                        first = type;
                        program = program == 0 ? idInNpdm(fact) : program;
                    } else if (info != nullptr && isImage(fact)) {
                        info->image = info->image.empty() ? fact : info->image;
                    } else if (info != nullptr && type == std::max(first, 0) + 1 && info->name.empty()) {
                        info->name = nameFromNacp(fact, this->language);
                    } else if (type == std::max(first, 0) + 4) {
                        text = fact.substr(0, fact.find('\0'));
                    }
                }
                if (info != nullptr && info->name.empty()) {
                    info->name = text;
                }
            }
        }
        id = id != 0 ? id : update != 0 ? update : program;
        return true;
    }

    // Notes where each game is
    void Library::scan(const std::string & dir, int deeper) {
        DIR * d = opendir((this->root + dir + "/").c_str());
        if (d == nullptr) {
            return;
        }
        std::vector<std::string> folders;
        while (struct dirent * e = readdir(d)) {
            const std::string name = e->d_name, small = lower(name), path = dir + "/" + name;
            struct stat st;
            if (name[0] == '.') {
                continue;
            }
            if (e->d_type == DT_DIR || (e->d_type == DT_UNKNOWN && stat((this->root + path).c_str(), &st) == 0 && S_ISDIR(st.st_mode))) {
                folders.push_back(path);
                continue;
            }
            uint64_t id = 0;
            if (small.find(".nup") != std::string::npos || small.find(".nux") != std::string::npos || small == "00" || small == "0") {
                this->readNup(path, id, nullptr);
            } else if (small.find(".nsp") != std::string::npos || small.find(".nsz") != std::string::npos ||
                       small.find(".xci") != std::string::npos || small.find(".xcz") != std::string::npos) {
                id = idInName(name);
                id = id != 0 ? id : idInNsp(this->root + path);
                // (an update's or added content's name isn't the game's)
                id = (id & 0xFFF) == 0 ? id : 0;
            }
            if (id != 0) {
                this->places[id & ~0xFFFull].push_back(path);
            }
        }
        closedir(d);

        for (const std::string & folder : folders) {
            char text[600] = "";
            uint64_t id = 0;
            if (track_value(this->root.c_str(), (folder + "/info.txt").c_str(), "title_id", '=', text, sizeof(text))) {
                id = std::strtoull(text, nullptr, 16);
            }
            if (id == 0) {
                // "<title id> <kind> <name>"
                id = std::strtoull(readFile(this->root + folder + "/direct.txt", 16).c_str(), nullptr, 16);
            }
            if (id == 0) {
                id = idInNpdm(readFile(this->root + folder + "/exefs/main.npdm", 0x10000));
            }
            struct stat st;
            if (id != 0) {
                this->places[id & ~0xFFFull].push_back(folder);
            } else if (deeper > 0 && stat((this->root + folder + "/exefs").c_str(), &st) != 0) {
                this->scan(folder, deeper - 1);
            }
        }
    }

    // What a game's file or folder says of it. Fills in what is missing.
    void Library::read(const std::string & path, GameInfo & info) {
        struct stat st;
        if (stat((this->root + path).c_str(), &st) != 0) {
            return;
        }
        GameInfo found;
        if (!S_ISDIR(st.st_mode)) {
            uint64_t id;
            this->readNup(path, id, &found);
        } else {
            char text[600] = "";
            if (track_value(this->root.c_str(), (path + "/info.txt").c_str(), "title", '=', text, sizeof(text))) {
                found.name = text;
            }
            for (const std::string & dir : {this->root + path, this->root + path + "/control"}) {
                if (found.name.empty()) {
                    found.name = nameFromNacp(readFile(dir + "/control.nacp", 0x4000), this->language);
                }
                DIR * d = found.image.empty() ? opendir(dir.c_str()) : nullptr;
                while (struct dirent * e = d == nullptr ? nullptr : readdir(d)) {
                    // icon.jpg, icon.png, icon_<language>.dat
                    if (found.image.empty() && lower(e->d_name).rfind("icon", 0) == 0) {
                        const std::string image = readFile(dir + "/" + e->d_name, MAX_IMAGE);
                        found.image = isImage(image) ? image : "";
                    }
                }
                if (d != nullptr) {
                    closedir(d);
                }
            }
            if (found.name.empty()) {
                std::string line = readFile(this->root + path + "/direct.txt", 500);
                line.resize(std::min(line.size(), line.find_first_of("\r\n")));
                size_t kind = line.find(' '), name = kind == std::string::npos ? kind : line.find(' ', kind + 1);
                found.name = name == std::string::npos ? "" : line.substr(name + 1);
            }
        }
        if (info.name.empty() && !isCode(found.name)) {
            info.name = found.name;
        }
        if (info.image.empty()) {
            info.image = found.image;
        }
    }

    GameInfo Library::find(uint64_t titleID, const std::string & key, const std::string & name, const std::string & cover) {
        char hex[17], text[600] = "";
        snprintf(hex, sizeof(hex), "%016llx", static_cast<unsigned long long>(titleID));
        const bool title = titleID >> 60 != 0xE;        // (see keyToTitleID)
        const size_t colon = key.find(':');
        const std::string tag = title || colon == std::string::npos ? "" : key.substr(0, colon);
        const std::string file = tag.empty() ? "" : key.substr(colon + 1);

        // A name that is only its file's gives way to the game's own
        GameInfo info;
        const bool isFile = name.find('[') != std::string::npos || (title && !cover.empty() && name == base(cover));
        if (!isCode(name) && name != key && !isFile) {
            info.name = name;
        } else if (title && track_flow_name(this->root.c_str(), hex, text, sizeof(text)) && !isCode(text)) {
            info.name = plainName(text);
        }

        // Pictures, without their ending
        std::vector<std::string> pictures;
        if (!cover.empty()) {
            pictures.push_back(cover);
        }
        std::string place;
        if (title) {
            pictures.push_back(std::string("/nx2-flow/cache/") + hex);
            pictures.push_back(std::string("/nx2-flow/covers/") + hex);
            if (track_value(this->root.c_str(), "/nx2-flow/covers/ids.txt", hex, '=', text, sizeof(text))) {
                pictures.push_back(std::string("/nx2-flow/covers/") + text);
            }
        } else if (!tag.empty()) {
            // The names NUPlay looks for: covers/, beside the game, or its folder's cover. A PSP game's EBOOT is called by its folder
            const std::string dir = this->folderOf(tag), up = file.find('/') == std::string::npos ? "" : file.substr(0, file.rfind('/'));
            std::string stem = base(noEnding(file));
            if (lower(stem) == "eboot" && !up.empty()) {
                stem = base(up);
                info.name = lower(info.name) == "eboot" || info.name.empty() ? stem : info.name;
            }
            place = dir + "/" + file;
            pictures.push_back("/switch/GAMES/emulators/" + tag + "/covers/" + stem);
            pictures.push_back(dir + "/covers/" + stem);
            pictures.push_back("/switch/GAMES/covers/" + stem);
            pictures.push_back(noEnding(place));
            if (!up.empty()) {
                pictures.push_back(dir + "/" + up + "/cover");
            }
        }
        for (const std::string & picture : pictures) {
            for (const char * ending : {".jpg", ".png", ".jpeg"}) {
                if (info.image.empty()) {
                    const std::string image = readFile(this->root + picture + ending, MAX_IMAGE);
                    info.image = isImage(image) ? image : "";
                }
            }
        }

        // What was found another time: opening every game takes a while, and it may have been deleted since
        const std::string kept = this->root + KEPT "/" + hex;
        auto missing = [&info]() { return info.name.empty() || info.image.empty(); };
        if (missing()) {
            const GameInfo old = {readFile(kept + ".txt", 600), readFile(kept + ".img", MAX_IMAGE)};
            info.name = info.name.empty() ? old.name : info.name;
            info.image = info.image.empty() && isImage(old.image) ? old.image : info.image;
        }

        // The game's own files
        if (missing() && (title || tag == "NX1" || tag == "NX2")) {
            const GameInfo before = info;
            std::vector<std::string> paths;
            if (title) {
                if (!this->scanned) {
                    this->scanned = true;
                    char games[400];
                    const bool own = track_value(this->root.c_str(), "/nx2-flow/menu.cfg", "games", '=', games, sizeof(games));
                    // (as deep as nx2-flow looks)
                    this->scan(!own ? "/nx2-flow/games" : std::strcmp(games, "/") == 0 ? "" : games, 3);
                    for (const char * dir : {"/nx2", "/nx2-flow/usb", "/nx2-flow/pc"}) {
                        this->scan(dir, 0);
                    }
                    this->scan(this->folderOf("NX2"), 1);
                    if (this->folderOf("NX1") != this->folderOf("NX2")) {
                        this->scan(this->folderOf("NX1"), 1);
                    }
                }
                auto it = this->places.find(titleID & ~0xFFFull);
                if (it != this->places.end()) {
                    paths = it->second;
                }
            } else {
                const bool parts = place.size() > 4 && place.compare(place.size() - 4, 4, ".001") == 0;
                paths = {place, noEnding(parts ? noEnding(place) : place) + ".nuplay"};
            }
            for (const std::string & path : paths) {
                if (missing()) {
                    this->read(path, info);
                }
            }
            if (title && info.name.empty() && !paths.empty() && !isCode(plainName(paths[0]))) {
                info.name = plainName(paths[0]);
            }

            mkdir((this->root + KEPT).c_str(), 0777);
            if (info.name != before.name) {
                std::ofstream(kept + ".txt", std::ios::binary) << info.name;
            }
            if (info.image != before.image) {
                std::ofstream(kept + ".img", std::ios::binary) << info.image;
            }
        }

        // The file's name is better than nothing
        for (const std::string & last : {name == key ? "" : plainName(name), plainName(noEnding(file))}) {
            if (info.name.empty() && !isCode(last)) {
                info.name = last;
            }
        }
        return info;
    }
};
