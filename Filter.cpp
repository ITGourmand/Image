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

        const Filter Sepia("Sépia", [](Pixel* pixels, size_t count) {
            for (size_t i = 0; i < count; ++i) {
                uint32_t r = pixels[i].r;
                uint32_t g = pixels[i].g;
                uint32_t b = pixels[i].b;
                pixels[i].r = std::clamp(uint32_t(r * 0.393f + g * 0.769f + b * 0.189f), 0u, 255u);
                pixels[i].g = std::clamp(uint32_t(r * 0.349f + g * 0.686f + b * 0.168f), 0u, 255u);
                pixels[i].b = std::clamp(uint32_t(r * 0.272f + g * 0.534f + b * 0.131f), 0u, 255u);
            }
        });

        Filter HueShift(float shift) {
            return Filter("Hue Shift", [shift](Pixel* pixels, size_t count) {
                for (size_t i = 0; i < count; ++i) {
                    HSL hsl = pixels[i].toHSL();
                    hsl.h = std::fmod(hsl.h + shift, 360.0f);
                    if (hsl.h < 0) hsl.h += 360.0f;
                    pixels[i] = Pixel(hsl, pixels[i].a);
                }
            });
        }

        Filter LuminosityShift(float shift) {
            return Filter("Luminosity Shift", [shift](Pixel* pixels, size_t count) {
                for (size_t i = 0; i < count; ++i) {
                    HSL hsl = pixels[i].toHSL();
                    hsl.l = std::clamp(hsl.l + shift, 0.0f, 1.0f);
                    pixels[i] = Pixel(hsl, pixels[i].a);
                }
            });
        }

        Filter MergeColor(const Pixel& blendColor, float factor) {
            const float clampedFactor = std::clamp(factor, 0.0f, 1.0f);
        
            return Filter("Fusion de Couleur", [blendColor, clampedFactor](Pixel* pixels, size_t count) {
                for (size_t i = 0; i < count; ++i) {
                    pixels[i] = PixelLerp(pixels[i], blendColor, clampedFactor);
                }
            });
        }
    }
}