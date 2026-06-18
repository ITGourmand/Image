// --- Filter.cpp ---
#include "Filter.hpp"
#include <cmath>
#include <algorithm>

namespace gd {
    Filter::Filter(std::string name, std::function<void(Pixel* pixels, size_t count)> r) 
        : name(std::move(name)), rule(std::move(r)) {}
}

namespace gd {
    namespace Filters {
    
        const Filter Grayscale("Noir et Blanc", [](Pixel* pixels, size_t count) {
            for (size_t i = 0; i < count; ++i) {
                uint8_t avg = (uint32_t(pixels[i].r) + pixels[i].g + pixels[i].b) / 3;
                pixels[i].r = avg;
                pixels[i].g = avg;
                pixels[i].b = avg;
            }
        });

        const Filter Negative("Négatif", [](Pixel* pixels, size_t count) {
            for (size_t i = 0; i < count; ++i) {
                pixels[i].r = 255 - pixels[i].r;
                pixels[i].g = 255 - pixels[i].g;
                pixels[i].b = 255 - pixels[i].b;
            }
        });

        Filter CreateHueShift(float shift) {
            return Filter("Hue Shift", [shift](Pixel* pixels, size_t count) {
                for (size_t i = 0; i < count; ++i) {
                    HSL hsl = pixels[i].toHSL();
                    hsl.h = std::fmod(hsl.h + shift, 360.0f);
                    if (hsl.h < 0) hsl.h += 360.0f;
                    pixels[i] = Pixel(hsl, pixels[i].a);
                }
            });
        }
    }
}