#ifndef THEME_PRESETS_HPP
#define THEME_PRESETS_HPP

#include "Types.hpp"

namespace ThemePreset {
    // PlayTrace at night
    const ThemeSet Dark {
        Aether::Colour{240, 153, 123, 255}, // accent
        Aether::Colour{37, 33, 50, 255},    // altBG (cards)
        Aether::Colour{23, 21, 31, 255},    // bg
        Aether::Colour{74, 68, 94, 255},    // fg
        Aether::Colour{240, 153, 123, 255}, // highlight1
        Aether::Colour{255, 205, 184, 255}, // highlight2
        Aether::Colour{51, 45, 69, 255},    // highlightBG
        Aether::Colour{74, 68, 94, 255},    // mutedLine
        Aether::Colour{181, 176, 196, 255}, // mutedText
        Aether::Colour{240, 153, 123, 50},  // selected
        Aether::Colour{244, 241, 250, 255}  // text
    };

    // PlayTrace by day
    const ThemeSet Light {
        Aether::Colour{176, 70, 36, 255},   // accent
        Aether::Colour{255, 255, 255, 255}, // altBG (cards)
        Aether::Colour{242, 239, 247, 255}, // bg
        Aether::Colour{205, 199, 220, 255}, // fg
        Aether::Colour{216, 90, 48, 255},   // highlight1
        Aether::Colour{240, 153, 123, 255}, // highlight2
        Aether::Colour{255, 249, 246, 255}, // highlightBG
        Aether::Colour{205, 199, 220, 255}, // mutedLine
        Aether::Colour{98, 91, 115, 255},   // mutedText
        Aether::Colour{216, 90, 48, 50},    // selected
        Aether::Colour{35, 30, 48, 255}     // text
    };
};

#endif
