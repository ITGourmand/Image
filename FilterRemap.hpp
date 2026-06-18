#pragma once

#include <vector>
#include <string>
#include <unordered_map>
#include <optional>
#include "Filter.hpp"
#include "Pixel.hpp"

namespace gd {
    struct ColorRamp {
        std::optional<Pixel> dark;
        std::optional<Pixel> mid;
        std::optional<Pixel> light;
        std::optional<Pixel> outline;
    };

    struct PaletteLabel {
        std::string name;
        std::vector<ColorRamp> ramps;
        std::vector<Pixel> stabilizers;
    };

    using ColorMapping = std::unordered_map<Pixel, Pixel>;
}

namespace gd {
    namespace Filters {
        Filter CreatePaletteRemap(const ColorMapping& rules, float const maxHUE = 360.0f);
        Filter CreateLabelRemap(const PaletteLabel& source, const PaletteLabel& target, float maxHUE = 360.0f);
    }
}
