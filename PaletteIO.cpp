#include "PaletteIO.hpp"
#include <algorithm>
#include <cmath>

namespace gd {

    std::string PaletteIO::ToFormat(const std::string& prefix, const std::vector<std::pair<Pixel, Pixel>>& ordered) {
        std::string result;
        result.reserve(prefix.size() + (ordered.size() * 25) + 10);
        
        result += prefix;
        result += " => { ";
        
        for (size_t i = 0; i < ordered.size(); ++i) {
            result += "c";
            result += std::to_string(i + 1);
            result += ": \"";
            result += ordered[i].first.toHex();
            result += ".";
            result += ordered[i].second.toHex();
            result += "\"";
            if (i < ordered.size() - 1) result += ", ";
        }
        
        result += " }";
        return result;
    }

    std::string PaletteIO::ToFormat(const std::string& prefix, const ColorMapping& mapping) {
        return ToFormat(prefix, ToOrderedMapping(mapping));
    }

    ColorMapping PaletteIO::ParseMappingString(std::string_view line) {
        ColorMapping mapping;
        size_t start = line.find('{');
        size_t end = line.find('}');
        if (start == std::string_view::npos || end == std::string_view::npos) return mapping;

        std::string_view content = line.substr(start + 1, end - start - 1);
        
        size_t pos = 0;
        while ((pos = content.find('"', pos)) != std::string_view::npos) {
            size_t dot = content.find('.', pos);
            size_t closingQuote = content.find('"', dot);
            
            if (dot != std::string_view::npos && closingQuote != std::string_view::npos) {
                std::string hex1(content.substr(pos + 1, dot - pos - 1));
                std::string hex2(content.substr(dot + 1, closingQuote - dot - 1));
                mapping[Pixel(hex1)] = Pixel(hex2);
                pos = closingQuote + 1;
            } else {
                break;
            }
        }
        return mapping;
    }

    std::vector<std::pair<Pixel, Pixel>> PaletteIO::ToOrderedMapping(const ColorMapping& mapping) {
        struct SortEntry {
            std::pair<Pixel, Pixel> kv;
            HSL hsl;
        };

        std::vector<SortEntry> stage;
        stage.reserve(mapping.size());
        for (const auto& pair : mapping) {
            stage.push_back({pair, pair.first.toHSL()});
        }

        std::sort(stage.begin(), stage.end(), [](const SortEntry& a, const SortEntry& b) {
            if (std::abs(a.hsl.h - b.hsl.h) > 0.001f) return a.hsl.h < b.hsl.h;
            if (std::abs(a.hsl.l - b.hsl.l) > 0.001f) return a.hsl.l < b.hsl.l;
            return a.hsl.s < b.hsl.s; 
        });

        std::vector<std::pair<Pixel, Pixel>> ordered(stage.size());
        std::transform(stage.begin(), stage.end(), ordered.begin(),
            [](const SortEntry& entry) { return entry.kv; });
        return ordered;
    }
}
