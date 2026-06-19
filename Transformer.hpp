#pragma once

#include <string>
#include <functional>
#include <cstdint>

namespace gd {

    class Image;

    struct Transformer {
        std::string name;
        std::function<Image(const Image&)> rule;

        Transformer(std::string name, std::function<Image(const Image&)> r);
    };

    namespace Transformers {
        enum AppendDirection : uint8_t {
            AppendRight = 1 << 0, // 1
            AppendLeft  = 1 << 1, // 2
            AppendUp    = 1 << 2, // 4
            AppendDown  = 1 << 3  // 8
        };
        extern const Transformer FlipHorizontal;
        extern const Transformer FlipVertical;
        extern const Transformer Rotate90;
        Transformer Crop(uint32_t startX, uint32_t startY, uint32_t cropW, uint32_t cropH);
        Transformer Append(const Image& otherImage, uint8_t flags = AppendRight);
        Transformer Merge(const Image& otherImage, float factor = 0.5f);
    }
}