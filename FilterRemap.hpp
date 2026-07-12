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

    namespace Filters {
        Filter ColorRemap(const Pixel& srcColor, const Pixel& tgtColor, float tolerance = 45.0f);
        Filter PaletteRemap(const ColorMapping& palette, float tolerance = 45.0f);
        Filter LabelRemap(const PaletteLabel& source, const PaletteLabel& target, float maxHUE = 360.0f);
    }
}
