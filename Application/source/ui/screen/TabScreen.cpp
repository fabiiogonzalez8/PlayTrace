#include "Application.hpp"
#include "ui/screen/TabScreen.hpp"
#include "utils/Lang.hpp"

// The sections, from left to right
static const std::pair<ScreenID, const char *> sections[] = {
    {ScreenID::Summary, "common.screen.summary"}, {ScreenID::RecentActivity, "common.screen.activity"},
    {ScreenID::AllActivity, "common.screen.games"}, {ScreenID::Settings, "common.screen.settings"}
};
static constexpr int total = std::size(sections);

namespace Screen {
    TabScreen::TabScreen(Main::Application * a, ScreenID id) {
        this->app = a;
        this->tab = id;
        this->tabs = nullptr;

        Aether::Rectangle * r = new Aether::Rectangle(40, 655, 1200, 1);
        r->setColour(this->app->theme()->mutedLine());
        this->addElement(r);
        this->controls = new Aether::ControlBar();
        this->controls->setDisabledColour(this->app->theme()->text());
        this->controls->setEnabledColour(this->app->theme()->text());
        this->controls->addControl(Aether::Button::PLUS, "common.buttonHint.exit"_lang);
        this->controls->addControl(Aether::Button::A, "common.buttonHint.ok"_lang);
        this->controls->addControl(Aether::Button::B, "common.buttonHint.back"_lang);
        this->addElement(this->controls);

        this->onButtonPress(Aether::Button::PLUS, [this]() {
            this->app->exit();
        });
        this->onButtonPress(Aether::Button::B, [this]() {
            if (this->app->isUserPage()) {
                this->app->exit();
            } else {
                this->app->setScreen(ScreenID::UserSelect);
            }
        });
        this->onButtonPress(Aether::Button::L, [this]() {
            this->move(-1);
        });
        this->onButtonPress(Aether::Button::R, [this]() {
            this->move(1);
        });
    }

    void TabScreen::move(int by) {
        for (int i = 0; i < total; i++) {
            if (sections[i].first == this->tab) {
                this->app->setScreen(sections[(i + by + total) % total].first);
            }
        }
    }

    void TabScreen::addHeader() {
        Theme * theme = this->app->theme();
        this->tabs = new Aether::Container(0, 0, 1280, 88);
        auto text = [this](int x, const std::string & str, int size, const Aether::Colour & colour) {
            Aether::Text * t = new Aether::Text(x, 0, str, size);
            t->setY(44 - t->h()/2);
            t->setColour(colour);
            return t;
        };

        Aether::Image * logo = new Aether::Image(40, 20, "romfs:/icon/logo.png");
        this->tabs->addElement(logo);
        this->tabs->addElement(text(102, "PlayTrace", 26, theme->text()));

        // Sections, between L and R
        Aether::Text * t = text(290, "\uE0E4", 22, theme->mutedText());
        this->tabs->addElement(t);
        int x = t->x() + t->w() + 14;
        Aether::Element * active = nullptr;
        for (const std::pair<ScreenID, const char *> & s : sections) {
            const bool current = (s.first == this->tab);
            t = text(x + 16, Utils::Lang::string(s.second), 22, current ? theme->accent() : theme->mutedText());
            Aether::Element * e = new Aether::Element(x, 20, t->w() + 32, 48);
            e->addElement(t);
            if (current) {
                Aether::Rectangle * line = new Aether::Rectangle(x + 16, 65, t->w(), 3);
                line->setColour(theme->accent());
                e->addElement(line);
                active = e;
            }
            const ScreenID id = s.first;
            e->onPress([this, id]() {
                if (id != this->tab) {
                    this->app->setScreen(id);
                }
            });
            this->tabs->addElement(e);
            x += e->w() + 6;
        }
        this->tabs->addElement(text(x + 8, "\uE0E5", 22, theme->mutedText()));
        this->tabs->setFocused(active);

        // User
        Aether::Image * image = new Aether::Image(1192, 20, this->app->activeUser()->imgPtr(), this->app->activeUser()->imgSize(), Aether::Render::Wait);
        image->setScaleDimensions(48, 48);
        image->renderSync();
        this->tabs->addElement(image);
        t = text(0, this->app->activeUser()->username(), 20, theme->mutedText());
        t->setX(1178 - t->w());
        this->tabs->addElement(t);

        this->addElement(this->tabs);
    }

    void TabScreen::removeHeader() {
        this->removeElement(this->tabs);
        this->tabs = nullptr;
    }
};
