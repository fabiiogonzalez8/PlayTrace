#ifndef UTILS_LANGUAGECODE_HPP
#define UTILS_LANGUAGECODE_HPP

#include <string>
#include "Types.hpp"

// The console's language code ("es", "es-419", "en-US"...), read as text: libnx looks it up in a list, and may not find it
namespace Utils {
    // The app's language for it. Default if there's no translation.
    inline Language languageFromCode(const std::string & code) {
        if (code == "zh-TW" || code == "zh-Hant") {
            return ChineseTraditional;
        }
        const std::string two = code.substr(0, 2);
        return two == "en" ? English : two == "es" ? Spanish : two == "fr" ? French : two == "de" ? German : two == "it" ? Italian :
               two == "pt" ? Portugese : two == "ru" ? Russian : two == "tr" ? Turkish : two == "zh" ? Chinese : two == "ko" ? Korean : Default;
    }

    // Which of the names in a title's control data is for it (American English if none is)
    inline int nameIndexFromCode(const std::string & code) {
        static const char * const order[16] = {"en-US", "en-GB", "ja", "fr", "de", "es-419", "es", "it", "nl", "fr-CA", "pt", "ru", "ko", "zh-Hant", "zh-Hans", "pt-BR"};
        for (int i = 0; i < 16; i++) {
            if (code == order[i]) {
                return i;
            }
        }
        if (code == "zh-TW") {
            return 13;
        } else if (code == "zh-CN") {
            return 14;
        }
        for (int i = 2; i < 16; i++) {
            if (std::string(order[i]) == code.substr(0, 2)) {
                return i;
            }
        }
        return 0;
    }
};

#endif
