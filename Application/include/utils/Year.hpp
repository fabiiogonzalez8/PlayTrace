#ifndef UTILS_YEAR_HPP
#define UTILS_YEAR_HPP

#include <map>
#include <set>
#include "nx/Sessions.hpp"
#include "utils/Week.hpp"

namespace Utils::Time {
    struct Year {
        uint64_t total = 0, months[12] = {};
        int days = 0, streak = 0;               // Days with a minute or more, and the most of them in a row
        int added = -1;                         // Games never played before. -1: there is nothing from before
        uint64_t longest = 0, longestTitle = 0; // The longest session
        std::vector<std::pair<uint64_t, uint64_t>> top;     // Seconds and title ID, most played first
    };

    inline int yearOf(time_t t) {
        return std::localtime(&t)->tm_year + 1900;
    }

    inline Year sumUp(const std::vector<::NX::TrackedSession> & sessions, int year) {
        Year y;
        std::map<int, uint64_t> days;
        std::map<uint64_t, uint64_t> titles;
        std::set<uint64_t> before;
        for (const ::NX::TrackedSession & s : sessions) {
            uint64_t length = 0;
            for (const std::pair<uint64_t, uint64_t> & part : s.stretches) {
                // Cut at each midnight
                for (time_t from = part.first; from < static_cast<time_t>(part.second);) {
                    const time_t to = std::min<time_t>(part.second, dayStart(from, 1));
                    const struct tm t = *std::localtime(&from);
                    if (t.tm_year + 1900 == year) {
                        days[t.tm_yday] += to - from;
                        y.months[t.tm_mon] += to - from;
                        length += to - from;
                    } else if (t.tm_year + 1900 < year) {
                        before.insert(s.titleID);
                    }
                    from = to;
                }
            }
            if (length > 0) {
                titles[s.titleID] += length;
                y.total += length;
                if (length > y.longest) {
                    y.longest = length;
                    y.longestTitle = s.titleID;
                }
            }
        }
        int last = -2, row = 0;
        for (const std::pair<const int, uint64_t> & d : days) {
            if (d.second >= 60) {
                row = (d.first == last + 1 ? row + 1 : 1);
                last = d.first;
                y.days++;
                y.streak = std::max(y.streak, row);
            }
        }
        for (const std::pair<const uint64_t, uint64_t> & t : titles) {
            y.top.push_back({t.second, t.first});
        }
        std::stable_sort(y.top.begin(), y.top.end(), [](const auto & a, const auto & b) { return a.first > b.first; });
        if (!before.empty()) {
            y.added = std::count_if(titles.begin(), titles.end(), [&before](const auto & t) { return before.count(t.first) == 0; });
        }
        return y;
    }
};

#endif
