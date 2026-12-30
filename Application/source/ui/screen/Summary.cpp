#include <regex>
#include "Application.hpp"
#include "ui/screen/Summary.hpp"
#include "utils/Lang.hpp"
#include "utils/Utils.hpp"
#include "utils/Year.hpp"

// Corners of cards
#define CARD_RADIUS 14

namespace Screen {
    Summary::Summary(Main::Application * a) : TabScreen(a, ScreenID::Summary) {
        this->body = nullptr;
        this->year = 0;
        this->changed = false;
        this->controls->addControl(Aether::Button::X, "summary.year.button"_lang);
        this->onButtonPress(Aether::Button::X, [this]() {
            // (January has little to show yet)
            const struct tm now = Utils::Time::getTmForCurrentTime();
            this->setYear(this->year != 0 ? 0 : now.tm_year + 1900 - (now.tm_mon == 0 ? 1 : 0));
        });
        this->onButtonPress(Aether::Button::B, [this]() {
            if (this->year != 0) {
                this->setYear(0);
            } else if (this->app->isUserPage()) {
                this->app->exit();
            } else {
                this->app->setScreen(ScreenID::UserSelect);
            }
        });
        this->onButtonPress(Aether::Button::ZL, [this]() {
            if (this->year != 0 && !this->sessions.empty() && this->year > Utils::Time::yearOf(this->sessions.front().start())) {
                this->setYear(this->year - 1);
            }
        });
        this->onButtonPress(Aether::Button::ZR, [this]() {
            if (this->year != 0 && this->year < Utils::Time::yearOf(std::time(nullptr))) {
                this->setYear(this->year + 1);
            }
        });
    }

    void Summary::setYear(int y) {
        this->year = y;
        this->changed = true;
    }

    void Summary::update(uint32_t dt) {
        if (this->changed) {
            this->onUnload();
            this->onLoad();
        }
        TabScreen::update(dt);
    }

    // Longer than the width (if there is one): it scrolls
    Aether::Text * Summary::addText(Aether::Element * to, int x, int y, const std::string & str, int size, const Aether::Colour & colour, int width) {
        Aether::Text * t = new Aether::Text(to->x() + x, to->y() + y, str, size);
        t->setColour(colour);
        if (width != 0 && t->w() > width) {
            t->setW(width);
            t->setCanScroll(true);
        }
        to->addElement(t);
        return t;
    }

    Aether::Element * Summary::addCard(int x, int y, int w, int h) {
        Aether::Element * card = new Aether::Element(x, y, w, h);
        Aether::Rectangle * r = new Aether::Rectangle(x, y, w, h, CARD_RADIUS);
        r->setColour(this->app->theme()->altBG());
        card->addElement(r);
        return card;
    }

    void Summary::addTitle(size_t index, const std::string & time, const std::string & note, int x, int y, int w, int h, int size) {
        Theme * theme = this->app->theme();
        NX::Title * title = this->app->titleVector()[index];
        Aether::Element * card = this->addCard(x, y, w, h);
        Aether::Image * image = new Aether::Image(x + 20, y + h - size - 20, title->imgPtr(), title->imgSize(), Aether::Render::Wait);
        image->setScaleDimensions(size, size);
        image->renderSync();
        card->addElement(image);

        const int left = size + 40, top = h - size - 20, width = w - left - 20;
        this->addText(card, left, top, title->name(), 22, theme->text(), width);
        this->addText(card, left, top + 36, time, 22, theme->accent(), width);
        this->addText(card, left, top + 70, this->app->playdata()->originOf(title->titleID()).text(), 18, theme->mutedText(), width);
        if (!note.empty()) {
            this->addText(card, left, top + 98, note, 18, theme->mutedText(), width);
        }
        card->onPress([this, index]() {
            this->app->setActiveTitle(index);
            this->app->pushScreen();
            this->app->setScreen(ScreenID::Details);
        });
        this->body->addElement(card);
    }

    void Summary::addWeek(int x, int y, int w, int h) {
        Theme * theme = this->app->theme();
        const time_t now = std::time(nullptr);
        auto played = [this](time_t from, time_t to) {
            NX::RecentPlayStatistics * s = this->app->playdata()->getRecentStatisticsForUser(from, to, this->app->activeUser()->ID());
            const unsigned int secs = s->playtime;
            delete s;
            return secs;
        };

        // ponytail: weeks start on Monday everywhere
        const int monday = -(Utils::Time::getTm(now).tm_wday + 6) % 7;
        unsigned int days[7], week = 0, most = 1;
        for (int i = 0; i < 7; i++) {
            days[i] = monday + i > 0 ? 0 : played(Utils::Time::dayStart(now, monday + i), Utils::Time::dayStart(now, monday + i + 1) - 1);
            week += days[i];
            most = std::max(most, days[i]);
        }
        // (up to the same moment of last week, as this one isn't over)
        const unsigned int before = played(Utils::Time::dayStart(now, monday - 7), Utils::Time::dayStart(now, -7) + (now - Utils::Time::dayStart(now, 0)));

        Aether::Element * card = this->addCard(x, y, w, h);
        this->addText(card, 24, 20, "summary.week"_lang, 20, theme->mutedText());
        this->addText(card, 24, 54, Utils::playtimeToString(week), 40, theme->text());
        const unsigned int apart = week > before ? week - before : before - week;
        std::string change = "summary.same"_lang;
        if (apart >= 60) {
            change = std::regex_replace(week > before ? "summary.more"_lang : "summary.less"_lang, std::regex("\\$\\[t]"), Utils::playtimeToString(apart / 60 * 60));
        }
        if (week + before > 0) {
            this->addText(card, 24, 112, change, 20, theme->accent(), 325);
            this->addText(card, 24, 140, "summary.lastWeek"_lang, 18, theme->mutedText(), 325);
        }

        const int streak = Utils::Time::streak(now, [&played](time_t from, time_t to) { return played(from, to) >= 60; });
        this->addText(card, 24, h - 48, std::regex_replace(streak == 1 ? "summary.streak1"_lang : "summary.streak"_lang, std::regex("\\$\\[d]"), std::to_string(streak)), 20, theme->mutedText(), 325);

        // Bars, today's in the main colour
        static const char * const names[] = {"mon", "tue", "wed", "thu", "fri", "sat", "sun"};
        const int step = 50, wide = 30, left = w - 24 - 7 * step + (step - wide), bottom = h - 56, tall = h - 90;
        for (int i = 0; i < 7; i++) {
            const int high = std::max<int>(4, static_cast<uint64_t>(tall) * days[i] / most);
            Aether::Rectangle * r = new Aether::Rectangle(x + left + i * step, y + bottom - high, wide, high, high >= 12 ? 5 : 0);
            Aether::Colour colour = (i == -monday ? theme->accent() : theme->mutedText());
            if (i != -monday) {
                colour.setA(days[i] == 0 ? 60 : 130);
            }
            r->setColour(colour);
            card->addElement(r);
            Aether::Text * t = this->addText(card, 0, bottom + 10, Utils::Lang::string(std::string("summary.day.") + names[i]), 18, i == -monday ? theme->accent() : theme->mutedText());
            t->setX(x + left + i * step + (wide - t->w()) / 2);
        }
        this->body->addElement(card);
    }

    void Summary::showYear() {
        Theme * theme = this->app->theme();
        const std::vector<NX::Title *> titles = this->app->titleVector();
        const std::vector<uint64_t> hidden = this->app->config()->hiddenTitles();
        const std::string user = NX::userKey(this->app->activeUser()->ID());
        this->sessions = this->app->playdata()->allSessions();
        this->sessions.erase(std::remove_if(this->sessions.begin(), this->sessions.end(), [&](const NX::TrackedSession & s) {
            return s.users.find(user) == std::string::npos || std::find(hidden.begin(), hidden.end(), s.titleID) != hidden.end();
        }), this->sessions.end());
        const Utils::Time::Year y = Utils::Time::sumUp(this->sessions, this->year);

        auto fill = [](const std::string & str, const std::string & with) {
            return std::regex_replace(str, std::regex("\\$\\[.]"), with);
        };
        auto days = [&fill](int n) {
            return n == 1 ? "summary.year.day"_lang : fill("summary.year.days"_lang, std::to_string(n));
        };

        // Playtime and months. (ZL and ZR beside the year)
        const int w = 720, h = 270;
        Aether::Element * card = this->addCard(40, 104, w, h);
        this->addText(card, 24, 20, "\uE0E6", 20, theme->mutedText());
        Aether::Text * heading = this->addText(card, 60, 20, fill("summary.year.heading"_lang, std::to_string(this->year)), 20, theme->mutedText());
        this->addText(card, 60 + heading->w() + 14, 20, "\uE0E7", 20, theme->mutedText());
        this->addText(card, 24, 54, Utils::playtimeToString(y.total / 60 * 60), 36, theme->text(), 250);
        const uint64_t most = std::max<uint64_t>(1, *std::max_element(y.months, y.months + 12));
        const int step = 34, wide = 22, left = w - 24 - 12 * step, bottom = h - 50, tall = h - 84;
        for (int i = 0; i < 12; i++) {
            const bool best = (y.total > 0 && y.months[i] == most);
            const int high = std::max<int>(4, tall * y.months[i] / most);
            Aether::Rectangle * r = new Aether::Rectangle(40 + left + i * step, 104 + bottom - high, wide, high, high >= 12 ? 5 : 0);
            Aether::Colour colour = best ? theme->accent() : theme->mutedText();
            if (!best) {
                colour.setA(y.months[i] == 0 ? 60 : 130);
            }
            r->setColour(colour);
            card->addElement(r);
            Aether::Text * t = this->addText(card, 0, bottom + 10, Utils::Time::getShortMonthString(i), 13, best ? theme->accent() : theme->mutedText());
            t->setX(40 + left + i * step + (wide - t->w()) / 2);
        }
        this->body->addElement(card);

        this->addText(this->body, 40, 400 - 88, "summary.year.top"_lang, 22, theme->text());
        if (y.top.empty()) {
            this->addText(this->body, 40, 450 - 88, "common.noActivity"_lang, 20, theme->mutedText());
            return;
        }

        // Figures
        std::map<std::string, uint64_t> consoles;
        for (const std::pair<uint64_t, uint64_t> & t : y.top) {
            consoles[this->app->playdata()->originOf(t.second).console] += t.first;
        }
        consoles.erase("");
        std::vector<std::pair<std::string, std::string>> facts = {
            {"summary.year.played"_lang, days(y.days)},
            {"summary.year.streak"_lang, days(y.streak)},
            {"summary.year.games"_lang, std::to_string(y.top.size())}
        };
        if (y.added >= 0) {
            facts.push_back({"summary.year.new"_lang, std::to_string(y.added)});
        }
        facts.push_back({"summary.year.longest"_lang, Utils::playtimeToString(y.longest / 60 * 60)});
        if (!consoles.empty()) {
            facts.push_back({"summary.year.console"_lang, std::max_element(consoles.begin(), consoles.end(), [](const auto & a, const auto & b) { return a.second < b.second; })->first});
        }
        card = this->addCard(784, 104, 456, h);
        const int row = (h - 40) / static_cast<int>(facts.size());
        for (size_t i = 0; i < facts.size(); i++) {
            const int at = 20 + i * row + (row - 26) / 2;
            this->addText(card, 24, at, facts[i].first, 20, theme->mutedText(), 270);
            Aether::Text * t = this->addText(card, 0, at, facts[i].second, 20, theme->accent());
            t->setX(784 + 456 - 24 - t->w());
        }
        this->body->addElement(card);

        size_t shown = 0;
        for (size_t i = 0; i < y.top.size() && shown < 3; i++) {
            const uint64_t id = y.top[i].second;
            auto it = std::find_if(titles.begin(), titles.end(), [id](NX::Title * t) { return t->titleID() == id; });
            if (it != titles.end()) {
                this->addTitle(it - titles.begin(), Utils::playtimeToString(y.top[i].first), "", 40 + 408 * shown++, 444, 384, 160, 120);
            }
        }
    }

    void Summary::showWeek() {
        // Titles played this month, and the last one
        const time_t now = std::time(nullptr);
        const time_t month = Utils::Time::dayStart(now, 1 - Utils::Time::getTm(now).tm_mday);
        const std::vector<NX::Title *> titles = this->app->titleVector();
        const std::vector<uint64_t> hidden = this->app->config()->hiddenTitles();
        const AccountUid user = this->app->activeUser()->ID();
        std::vector<std::pair<unsigned int, size_t>> top;
        size_t last = 0;
        unsigned int lastTime = 0, lastTotal = 0;
        for (size_t i = 0; i < titles.size(); i++) {
            const TitleID id = titles[i]->titleID();
            if (std::find(hidden.begin(), hidden.end(), id) != hidden.end()) {
                continue;
            }
            NX::RecentPlayStatistics * recent = this->app->playdata()->getRecentStatisticsForTitleAndUser(id, month, now, user);
            if (recent->playtime >= 60) {
                top.push_back({recent->playtime, i});
            }
            delete recent;
            NX::PlayStatistics * all = this->app->playdata()->getStatisticsForUser(id, user);
            if (all->launches > 0 && all->lastPlayed > lastTime) {
                last = i;
                lastTime = all->lastPlayed;
                lastTotal = all->playtime;
            }
            delete all;
        }
        std::stable_sort(top.begin(), top.end(), [](const auto & a, const auto & b) { return a.first > b.first; });

        this->addWeek(40, 104, 720, 270);
        if (lastTime != 0) {
            for (const AdjustmentValue & a : this->app->config()->adjustmentValues()) {
                if (a.titleID == titles[last]->titleID() && a.userID == user) {
                    lastTotal += a.value;
                }
            }
            this->addTitle(last, Utils::playtimeToString(lastTotal), Utils::lastPlayedToString(pdmPlayTimestampToPosix(lastTime)), 784, 104, 456, 270, 150);
            this->addText(this->body, 804, 124 - 88, "summary.last"_lang, 20, this->app->theme()->mutedText());
        }

        this->addText(this->body, 40, 400 - 88, "summary.month"_lang, 22, this->app->theme()->text());
        for (size_t i = 0; i < top.size() && i < 3; i++) {
            this->addTitle(top[i].second, Utils::playtimeToString(top[i].first), "", 40 + 408 * i, 444, 384, 160, 120);
        }
        if (top.empty()) {
            this->addText(this->body, 40, 450 - 88, "common.noActivity"_lang, 20, this->app->theme()->mutedText());
        }
    }

    void Summary::onLoad() {
        this->changed = false;
        this->controls->updateControl(Aether::Button::X, this->year == 0 ? "summary.year.button"_lang : "summary.week"_lang);
        this->addHeader();
        this->body = new Aether::Container(0, 88, 1280, 560);
        if (this->year == 0) {
            this->showWeek();
        } else {
            this->showYear();
        }
        this->addElement(this->body);
        if (this->body->hasSelectable()) {
            this->setFocused(this->body);
        }
    }

    void Summary::onUnload() {
        this->removeHeader();
        this->removeElement(this->body);
        this->body = nullptr;
    }
};
