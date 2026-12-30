#ifndef TITLE_HPP
#define TITLE_HPP

#include <list>
#include "Types.hpp"

namespace NX {
    class Title {
        private:
            // Game's titleID
            TitleID titleID_;
            // Is the game installed?
            bool is_installed;
            // Game's name
            std::string name_;
            // Pointer to and size of image
            u8 * ptr;
            u32 size;
            // Did the console (or a launcher) say what it is?
            bool is_known;
            // Was a picture found?
            bool has_image;
            // What the user corrected (empty if nothing). Old pictures are kept: a screen may still be drawing them
            std::string own_name;
            std::list<std::string> own_images;

            std::string customPath();
            void readCustom();

            void finish();
            void setImage(const std::string &);

        public:
            // The constructor derives all relevant info from given titleID
            Title(TitleID, bool);

            // Creates title that is not installed. The last arguments are the path of its
            // icon without the extension (a default icon is used if there is none) and its key (see Sessions.hpp)
            Title(const TitleID, const std::string &, const std::string & = "", const std::string & = "");

            // These functions return Title's data
            TitleID titleID();
            bool isInstalled();
            bool isKnown();
            bool hasImage();
            std::string name();
            u8 * imgPtr();
            u32 imgSize();

            // Changes the name, or the picture for a copy of a file's. False if it can't be saved, or isn't a picture
            bool setCustomName(const std::string &);
            bool setCustomImage(const std::string & path);
            // Back to the original ones
            void removeCustom();
            bool isCustom();

            // Frees memory icon is stored in
            ~Title();
    };
};

#endif
