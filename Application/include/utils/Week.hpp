#ifndef UTILS_WEEK_HPP
#define UTILS_WEEK_HPP

#include <ctime>

namespace Utils::Time {
    // When the day that is this many days after now's began (days are not always 24 hours long)
    inline time_t dayStart(time_t now, int days) {
        struct tm t = *std::localtime(&now);
        t.tm_hour = t.tm_min = t.tm_sec = 0;
        t.tm_mday += days;
        t.tm_isdst = -1;
        return std::mktime(&t);
    }

    // Days in a row with play up to today. Today doesn't break it, as it isn't over
    // ponytail: goes over the whole log for each day. Sum up the days once if a long streak makes the screen slow
    template <typename F>
    int streak(time_t now, F played) {
        int days = 0;
        for (int back = 0; back < 3650; back++) {
            if (played(dayStart(now, -back), dayStart(now, 1 - back) - 1)) {
                days++;
            } else if (back > 0) {
                break;
            }
        }
        return days;
    }
};

#endif
