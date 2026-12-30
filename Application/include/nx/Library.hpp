#ifndef LIBRARY_HPP
#define LIBRARY_HPP

#include <cstdint>
#include <map>
#include <string>
#include <vector>

// Finds a game's name and picture on the SD card: what nx2-flow and NUPlay keep of it, or its own files (folders and NUPs)
namespace NX {
    struct GameInfo {
        std::string name;       // Empty: not found
        std::string image;      // A JPEG or PNG file's bytes. Empty: not found
    };

    // Is it an ID, a hash or a key instead of a name?
    inline bool isCode(const std::string & s) {
        return s.empty() || s.rfind("title:", 0) == 0 || (s.size() >= 16 && s.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos);
    }

    // A JPEG or PNG?
    inline bool isImage(const std::string & s) {
        return s.size() >= 4 && (s.compare(0, 2, "\xFF\xD8") == 0 || s.compare(0, 4, "\x89PNG") == 0);
    }

    // The name in a title's control data: in the wanted language, or the first there is
    std::string nameFromNacp(const std::string & nacp, int wanted);

    class Library {
        private:
            const std::string root;
            const int language;
            bool scanned;
            // Where the games are, by title ID
            std::map<uint64_t, std::vector<std::string>> places;

            std::string folderOf(const std::string & tag);
            void scan(const std::string & dir, int deeper);
            void read(const std::string & path, GameInfo & info);
            bool readNup(const std::string & path, uint64_t & id, GameInfo * info);

        public:
            Library(const std::string & root, int language);

            // Key, name and cover are those of a session (see Sessions.hpp), or empty
            GameInfo find(uint64_t titleID, const std::string & key, const std::string & name, const std::string & cover);
    };
};

#endif
