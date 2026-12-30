#include "ui/element/ListActivity.hpp"

// Space above and below the card
#define GAP 4

namespace CustomElm {
    ListActivity::ListActivity() : AsyncItem() {
        Element::setH(ListActivity::height);

        // The card, with a gap to the next one
        this->card = new Aether::Rectangle(this->x(), this->y() + GAP, 100, this->h() - 2*GAP, 14);
        this->addElement(this->card);

        // Start with blank elements
        this->icon       = new Aether::Image(0, 0, "", Aether::Render::Wait);
        this->title      = new Aether::Text(0, 0, "", 20, Aether::Render::Wait);
        this->playtime   = new Aether::Text(0, 0, "", 20, Aether::Render::Wait);
        this->mutedLeft  = new Aether::Text(0, 0, "", 20, Aether::Render::Wait);
        this->mutedRight = new Aether::Text(0, 0, "", 20, Aether::Render::Wait);
        this->rank       = new Aether::Text(0, 0, "", 20, Aether::Render::Wait);
    }

    void ListActivity::positionElements() {
        this->card->setRectSize(this->w(), this->h() - 2*GAP);

        this->mutedRight->setX(this->x() + this->w() - this->mutedRight->w() - 20);
        this->rank->setX(this->x() + this->w() - this->rank->w() - 20);

        if (this->title->textureWidth() > this->rank->x() - this->title->x() - 25) {
            this->title->setW(this->rank->x() - this->title->x() - 25);
        }
    }

    void ListActivity::processText(Aether::Text * & text, std::function<Aether::Text * ()> getNew) {
        // Remove original
        this->removeTexture(text);
        this->removeElement(text);

        // Get (and assign) new text object
        text = getNew();

        // Don't add if empty string
        if (!text->string().empty()) {
            this->addElement(text);
            this->addTexture(text);
        }
    }

    void ListActivity::update(uint32_t dt) {
        // Update normally first
        AsyncItem::update(dt);

        // Match the card's alpha with the icon's
        Aether::Colour col = this->card->colour();
        col.setA(this->icon->colour().a());
        this->card->setColour(col);
        this->card->setHidden(this->icon->hidden());
    }

    void ListActivity::setImage(uint8_t * ptr, uint32_t size) {
        // Remove original
        this->removeTexture(this->icon);
        this->removeElement(this->icon);

        // Add new icon and render it asynchronously
        this->icon = new Aether::Image(0, 0, ptr, size, Aether::Render::Wait);
        this->icon->setXYWH(this->x() + 14, this->y() + 14, this->h() - 28, this->h() - 28);
        this->icon->setScaleDimensions(this->icon->w(), this->icon->h());
        this->addElement(this->icon);
        this->addTexture(this->icon);
    }

    void ListActivity::setTitle(const std::string & title) {
        this->processText(this->title, [this, title]() {
            Aether::Text * t = new Aether::Text(this->x() + 130, this->y() + 18, title, 22, Aether::Render::Wait);
            t->setCanScroll(true);
            t->setScrollSpeed(75);
            return t;
        });
    }

    void ListActivity::setPlaytime(const std::string & playtime) {
        this->processText(this->playtime, [this, playtime]() {
            return new Aether::Text(this->x() + 130, this->y() + 52, playtime, 20, Aether::Render::Wait);
        });
    }

    void ListActivity::setLeftMuted(const std::string & text) {
        this->processText(this->mutedLeft, [this, text]() {
            return new Aether::Text(this->x() + 130, this->y() + 86, text, 18, Aether::Render::Wait);
        });
    }

    void ListActivity::setRightMuted(const std::string & text) {
        this->processText(this->mutedRight, [this, text]() {
            return new Aether::Text(this->x() + this->w(), this->y() + 86, text, 18, Aether::Render::Wait);
        });
    }

    void ListActivity::setRank(const std::string & text) {
        this->processText(this->rank, [this, text]() {
            Aether::Text * t = new Aether::Text(this->x() + this->w(), this->y() + 18, text, 18, Aether::Render::Wait);
            t->setColour(this->mutedRight->colour());
            return t;
        });
    }

    void ListActivity::setTitleColour(const Aether::Colour & c) {
        this->title->setColour(c);
    }

    void ListActivity::setPlaytimeColour(const Aether::Colour & c) {
        this->playtime->setColour(c);
    }

    void ListActivity::setMutedColour(const Aether::Colour & c) {
        this->mutedLeft->setColour(c);
        this->mutedRight->setColour(c);
        this->rank->setColour(c);
    }

    void ListActivity::setCardColour(const Aether::Colour & c) {
        this->card->setColour(c);
    }
};
