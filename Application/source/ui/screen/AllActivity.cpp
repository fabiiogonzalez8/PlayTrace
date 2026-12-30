#include "ui/screen/AllActivity.hpp"
#include "Application.hpp"
#include "utils/Lang.hpp"
#include "utils/Utils.hpp"
#include "utils/Time.hpp"

namespace Screen {
    AllActivity::AllActivity(Main::Application * a) : TabScreen(a, ScreenID::AllActivity) {
        this->controls->addControl(Aether::Button::X, "common.buttonHint.sort"_lang);
        this->controls->addControl(Aether::Button::Y, "common.buttonHint.console"_lang);
        this->noStats = new Aether::Text(0, 350, "common.noActivity"_lang, 20);
        this->noStats->setX((1280 - this->noStats->w())/2);
        this->noStats->setColour(this->app->theme()->mutedText());
        this->addElement(this->noStats);
        this->sortOverlay = this->newOverlay("common.sort.heading"_lang);
        this->filterOverlay = this->newOverlay("allActivity.console"_lang);

        // Add callbacks for buttons
        this->onButtonPress(Aether::Button::X, [this](){
            this->setupOverlay();
        });
        this->onButtonPress(Aether::Button::Y, [this](){
            this->setupFilter();
        });
        this->onButtonPress(Aether::Button::ZR, [this](){
            this->app->setHoldDelay(30);
        });
        this->onButtonRelease(Aether::Button::ZR, [this](){
            this->app->setHoldDelay(100);
        });
        this->onButtonPress(Aether::Button::ZL, [this](){
            this->app->setHoldDelay(30);
        });
        this->onButtonRelease(Aether::Button::ZL, [this](){
            this->app->setHoldDelay(100);
        });
    }

    Aether::PopupList * AllActivity::newOverlay(const std::string & heading) {
        Aether::PopupList * overlay = new Aether::PopupList(heading);
        overlay->setBackLabel("common.buttonHint.back"_lang);
        overlay->setOKLabel("common.buttonHint.ok"_lang);
        overlay->setBackgroundColour(this->app->theme()->altBG());
        overlay->setHighlightColour(this->app->theme()->accent());
        overlay->setLineColour(this->app->theme()->fg());
        overlay->setListLineColour(this->app->theme()->mutedLine());
        overlay->setTextColour(this->app->theme()->text());
        return overlay;
    }

    void AllActivity::setupFilter() {
        this->filterOverlay->removeEntries();
        auto add = [this](const std::string & console, const std::string & label) {
            this->filterOverlay->addEntry(label, [this, console]() {
                this->filter = console;
                const SortType sort = this->list->sort();
                this->list->removeAllElements();
                this->populate();
                this->list->setSort(sort);
            }, this->filter == console);
        };

        // Most played first
        add("", "allActivity.allConsoles"_lang);
        std::vector<std::pair<std::string, unsigned int>> sorted(this->consoles.begin(), this->consoles.end());
        std::stable_sort(sorted.begin(), sorted.end(), [](const auto & a, const auto & b) { return a.second > b.second; });
        for (const std::pair<std::string, unsigned int> & c : sorted) {
            add(c.first, c.first + "  (" + Utils::playtimeToString(c.second) + ")");
        }

        this->setFocussed(this->list);
        this->app->addOverlay(this->filterOverlay);
    }

    void AllActivity::setupOverlay() {
        // Empty previous entries
        this->sortOverlay->removeEntries();

        // Add entries and highlight current sort
        SortType sort = this->list->sort();
        for (int i = 0; i < SortType::TotalSorts; i++) {
            SortType s = (SortType)i;
            this->sortOverlay->addEntry(toString(s), [this, s](){
                this->list->setSort(s);
            }, sort == s);
        }

        // List is focussed when overlay is closed
        this->setFocussed(this->list);

        this->app->addOverlay(this->sortOverlay);
    }

    void AllActivity::onLoad() {
        this->addHeader();

        // Create list
        this->list = new CustomElm::SortedList(10, 88, 1260, 559);
        this->list->setCatchup(11);
        this->list->setHeadingColour(this->app->theme()->mutedText());
        this->list->setScrollBarColour(this->app->theme()->mutedLine());
        this->hours = new Aether::Text(0, 690, "0", 20);
        this->hours->setY(this->hours->y() - this->hours->h()/2);
        this->hours->setColour(this->app->theme()->mutedText());
        this->addElement(this->hours);
        this->populate();
        // (another user may not have the console chosen before)
        if (!this->filter.empty() && this->consoles.count(this->filter) == 0) {
            this->filter = "";
            this->populate();
        }
        this->list->setSort(this->app->config()->lSort());
        this->addElement(this->list);
        this->setFocussed(this->list);
    }

    void AllActivity::populate() {
        std::vector<AdjustmentValue> adjustments = this->app->config()->adjustmentValues();
        std::vector<NX::Title *> t = this->app->titleVector();
        std::vector<uint64_t> hidden = this->app->config()->hiddenTitles();
        unsigned int totalSecs = 0;
        this->consoles.clear();
        for (size_t i = 0; i < t.size(); i++) {
            // Skip over hidden games
            if (std::find(hidden.begin(), hidden.end(), t[i]->titleID()) != hidden.end()) {
                continue;
            }

            // Get statistics and append adjustment if needed
            NX::PlayStatistics * ps = this->app->playdata()->getStatisticsForUser(t[i]->titleID(), this->app->activeUser()->ID());
            std::vector<AdjustmentValue>::iterator it = std::find_if(adjustments.begin(), adjustments.end(), [this, t, i](AdjustmentValue val) {
                return (val.titleID == t[i]->titleID() && val.userID == this->app->activeUser()->ID());
            });
            if (it != adjustments.end()) {
                ps->playtime += (*it).value;
            }

            // Skip unplayed titles
            if (ps->launches == 0) {
                // Add in dummy data if not launched before (due to adjustment)
                ps->firstPlayed = Utils::Time::posixTimestampToPdm(Utils::Time::getTimeT(Utils::Time::getTmForCurrentTime()));
                ps->lastPlayed = ps->firstPlayed;
                ps->launches = 1;

                if (ps->playtime == 0) {
                    delete ps;
                    continue;
                }
            }

            // Skip those of other consoles
            const NX::Origin origin = this->app->playdata()->originOf(t[i]->titleID());
            if (!origin.console.empty()) {
                this->consoles[origin.console] += ps->playtime;
            }
            if (!this->filter.empty() && origin.console != this->filter) {
                delete ps;
                continue;
            }
            totalSecs += ps->playtime;

            // "Convert" PlayStatistics to SortInfo
            SortInfo * si = new SortInfo;
            si->name = t[i]->name();
            si->titleID = t[i]->titleID();
            si->firstPlayed = ps->firstPlayed;
            si->lastPlayed = ps->lastPlayed;
            si->playtime = ps->playtime;
            si->launches = ps->launches;

            // Create ListActivity and add to list
            CustomElm::ListActivity * la = new CustomElm::ListActivity();
            la->setImage(t[i]->imgPtr(), t[i]->imgSize());
            la->setTitle(t[i]->name());
            la->setPlaytime(Utils::playtimeToString(ps->playtime));
            const std::string from = origin.text();
            la->setLeftMuted((from.empty() ? "" : from + "  \u00B7  ") + Utils::lastPlayedToString(pdmPlayTimestampToPosix(ps->lastPlayed)));
            la->setRightMuted(Utils::launchesToPlayedString(ps->launches));
            la->onPress([this, i](){
                this->app->setActiveTitle(i);
                this->app->pushScreen();
                this->app->setScreen(ScreenID::Details);
            });
            la->setTitleColour(this->app->theme()->text());
            la->setPlaytimeColour(this->app->theme()->accent());
            la->setMutedColour(this->app->theme()->mutedText());
            la->setCardColour(this->app->theme()->altBG());
            this->list->addElement(la, si);
            delete ps;
        }

        this->noStats->setHidden(!this->consoles.empty() || totalSecs != 0);

        // Total of what is shown
        this->hours->setString((this->filter.empty() ? "" : this->filter + "  \u00B7  ") + Utils::playtimeToTotalPlaytimeString(totalSecs));
        this->hours->setX(50);
    }

    void AllActivity::onUnload() {
        this->removeHeader();
        this->removeElement(this->hours);
        this->removeElement(this->list);
    }

    AllActivity::~AllActivity() {
        delete this->sortOverlay;
        delete this->filterOverlay;
    }
};
