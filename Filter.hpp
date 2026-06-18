#pragma once

#include <string>
#include <functional>
#include "Pixel.hpp"

namespace gd {
    struct Filter {
        std::string name;
        std::function<void(Pixel* pixels, size_t count)> rule;

        Filter(std::string name, std::function<void(Pixel* pixels, size_t count)> r);
    };
}

namespace gd {
    namespace Filters {
        extern const Filter Sepia;
        extern const Filter Grayscale;
        extern const Filter Negative;
        
        Filter CreateHueShift(float shift);
        Filter CreateLuminosityShift(float shift);
    }
}
