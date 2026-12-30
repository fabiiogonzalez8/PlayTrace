#ifndef SCREEN_ALLACTIVITY_HPP
#define SCREEN_ALLACTIVITY_HPP

#include "ui/screen/TabScreen.hpp"
#include <map>
#include "ui/element/SortedList.hpp"

// Forward declaration due to circular dependency
namespace Main {
    class Application;
};

namespace Screen {
    // "All Activity" page
    class AllActivity : public TabScreen {
        private:

            // Pointers to elements
            Aether::Text * hours;
            Aether::Text * noStats;
            CustomElm::SortedList * list;

            // Choose sort overlay
            Aether::PopupList * sortOverlay;

            // Choose console overlay, the one chosen (empty for all), and playtime on each
            Aether::PopupList * filterOverlay;
            std::string filter;
            std::map<std::string, unsigned int> consoles;

            // Fill the list with the titles of the chosen console
            void populate();
            void setupFilter();
            Aether::PopupList * newOverlay(const std::string &);

            // Set elements and highlight one in overlay
            void setupOverlay();

        public:
            // Passed main application object
            AllActivity(Main::Application *);

            // Prepare user-specific elements
            void onLoad();
            // Delete elements created in onLoad()
            void onUnload();

            // Deletes overlay
            ~AllActivity();
    };
};

#endif