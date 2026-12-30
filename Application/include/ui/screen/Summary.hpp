#ifndef SCREEN_SUMMARY_HPP
#define SCREEN_SUMMARY_HPP

#include "ui/screen/TabScreen.hpp"

namespace Screen {
    // This week, the last game and the most played ones of the month. Or a whole year
    class Summary : public TabScreen {
        private:
            // Holds everything made in onLoad()
            Aether::Container * body;
            // The year shown, or 0 for the week. Made again before the next frame if it changes
            int year;
            bool changed;
            std::vector<NX::TrackedSession> sessions;

            void showWeek();
            void showYear();
            void setYear(int);

            Aether::Text * addText(Aether::Element *, int x, int y, const std::string &, int size, const Aether::Colour &, int width = 0);
            Aether::Element * addCard(int x, int y, int w, int h);
            // Card of a title that opens its details
            // (index in the title vector)
            void addTitle(size_t index, const std::string & time, const std::string & note, int x, int y, int w, int h, int image);
            void addWeek(int x, int y, int w, int h);

        public:
            Summary(Main::Application *);

            void update(uint32_t);
            void onLoad();
            void onUnload();
    };
};

#endif
