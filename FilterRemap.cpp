#include "FilterRemap.hpp"
#include <limits>
#include <cmath>
#include <algorithm>

namespace gd {
    namespace Filters {

        Filter CreatePaletteRemap(const ColorMapping& rules, float const maxHUE) {
            struct PaletteEntry {
                Pixel from;
                Pixel to;
                HSL fromHSL;
                HSL toHSL;
            };
            
            std::vector<PaletteEntry> fastRules;
            fastRules.reserve(rules.size());
            for (const auto& [f, t] : rules) {
                fastRules.push_back({f, t, f.toHSL(), t.toHSL()});
            }

            return Filter("Palette Remap", [fastRules, maxHUE](const Pixel& pixel) -> Pixel {
                if (pixel.a == 0 || fastRules.empty()) return pixel;

                uint32_t bestProximity = std::numeric_limits<uint32_t>::max();
                const PaletteEntry* best = nullptr;

                for (const auto& entry : fastRules) {
                    int dr = pixel.r - entry.from.r;
                    int dg = pixel.g - entry.from.g;
                    int db = pixel.b - entry.from.b;
                    uint32_t proximity = 2 * dr * dr + 4 * dg * dg + 3 * db * db;
                    
                    if (proximity == 0) return entry.to; 
                    if (proximity < bestProximity) {
                        bestProximity = proximity;
                        best = &entry;
                    }
                }

                HSL currentHSL = pixel.toHSL();
                float hueDiff = currentHSL.h - best->fromHSL.h;
                hueDiff = std::fmod(hueDiff + 540.0f, 360.0f) - 180.0f;
                
                if (std::abs(hueDiff) > maxHUE) {
                    return pixel;
                }
                
                float h = best->toHSL.h + hueDiff;
                h = std::fmod(h, 360.0f);
                if (h < 0) h += 360.0f;

                HSL finalHSL;
                finalHSL.h = h;
                finalHSL.s = std::clamp(best->toHSL.s + (currentHSL.s - best->fromHSL.s), 0.0f, 1.0f);
                finalHSL.l = std::clamp(best->toHSL.l + (currentHSL.l - best->fromHSL.l), 0.0f, 1.0f);

                return Pixel(finalHSL, pixel.a);
            });
        }

        Filter CreateLabelRemap(const PaletteLabel& source, const PaletteLabel& target, float maxHUE) {
            ColorMapping mapping;

            size_t rampCount = std::min(source.ramps.size(), target.ramps.size());
            for (size_t i = 0; i < rampCount; ++i) {
                const auto& s = source.ramps[i];
                const auto& t = target.ramps[i];
                
                if (s.dark && t.dark)   mapping[*s.dark]  = *t.dark;
                if (s.mid && t.mid)     mapping[*s.mid]   = *t.mid;
                if (s.light && t.light) mapping[*s.light] = *t.light;
                if (s.outline && t.outline) mapping[*s.outline] = *t.outline;
            }

            for (const auto& color : source.stabilizers) {
                mapping[color] = color;
            }

            return CreatePaletteRemap(mapping, maxHUE);
        }
    }
}
