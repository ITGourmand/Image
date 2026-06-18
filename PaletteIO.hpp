#pragma once

#include <vector>
#include <string>
#include <string_view>
#include "FilterRemap.hpp"
#include "Pixel.hpp"

namespace gd {
    class PaletteIO {
        
    public:
        static std::string ToFormat(const std::string& prefix, const std::vector<std::pair<Pixel, Pixel>>& ordered);
        static std::string ToFormat(const std::string& prefix, const ColorMapping& mapping);
        static ColorMapping ParseMappingString(std::string_view line);

    private:
        static std::vector<std::pair<Pixel, Pixel>> ToOrderedMapping(const ColorMapping& mapping);
    };
}
