#pragma once

#include <string>
#include <functional>

namespace gd {

    class Image;

    struct Transformer {
        std::string name;
        std::function<Image(const Image&)> rule;

        Transformer(std::string name, std::function<Image(const Image&)> r);
    };

    namespace Transformers {
        extern const Transformer FlipHorizontal;
        extern const Transformer FlipVertical;
        extern const Transformer Rotate90;
        Transformer CreateCrop(uint32_t startX, uint32_t startY, uint32_t cropW, uint32_t cropH);
    }
}
