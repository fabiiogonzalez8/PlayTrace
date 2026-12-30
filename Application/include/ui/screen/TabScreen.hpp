#ifndef SCREEN_TABSCREEN_HPP
#define SCREEN_TABSCREEN_HPP

#include "Types.hpp"

namespace Main {
    class Application;
};

namespace Screen {
    // What the four main screens share: the header with the sections, L/R to go through them, and the bar below
    class TabScreen : public Aether::Screen {
        private:
            ScreenID tab;
            Aether::Container * tabs;

            // Go this many sections to the right
            void move(int);

        protected:
            Main::Application * app;
            Aether::ControlBar * controls;

            // To be called from onLoad() and onUnload()
            void addHeader();
            void removeHeader();

        public:
            TabScreen(Main::Application *, ScreenID);
    };
};

#endif
