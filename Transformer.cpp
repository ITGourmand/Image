#include "Transformer.hpp"
#include "Image.hpp"
#include <algorithm>

namespace gd {

    Transformer::Transformer(std::string name, std::function<Image(const Image&)> r)
        : name(name), rule(r) {}

    namespace Transformers {

        const Transformer FlipHorizontal("Miroir Horizontal", [](const Image& img) {
            uint32_t w = img.GetWidth();
            uint32_t h = img.GetHeight();
            Image result(w, h);
            for (uint32_t y = 0; y < h; ++y) {
                for (uint32_t x = 0; x < w; ++x) {
                    result.SetPixel(w - 1 - x, y, img.GetPixel(x, y));
                }
            }
            return result;
        });

        const Transformer FlipVertical("Miroir Vertical", [](const Image& img) {
            uint32_t w = img.GetWidth();
            uint32_t h = img.GetHeight();
            Image result(w, h);
            for (uint32_t y = 0; y < h; ++y) {
                for (uint32_t x = 0; x < w; ++x) {
                    result.SetPixel(x, h - 1 - y, img.GetPixel(x, y));
                }
            }
            return result;
        });

        const Transformer Rotate90("Rotation 90°", [](const Image& img) {
            uint32_t w = img.GetWidth();
            uint32_t h = img.GetHeight();
            Image result(h, w);
            for (uint32_t y = 0; y < h; ++y) {
                for (uint32_t x = 0; x < w; ++x) {
                    result.SetPixel(h - 1 - y, x, img.GetPixel(x, y));
                }
            }
            return result;
        });

        Transformer CreateCrop(uint32_t startX, uint32_t startY, uint32_t cropW, uint32_t cropH) {
            return Transformer("Recadrage", [startX, startY, cropW, cropH](const Image& img) {
                uint32_t w = img.GetWidth();
                uint32_t h = img.GetHeight();
                uint32_t actualW = (startX + cropW > w) ? (w - startX) : cropW;
                uint32_t actualH = (startY + cropH > h) ? (h - startY) : cropH;
                Image result(actualW, actualH);
                for (uint32_t y = 0; y < actualH; ++y) {
                    for (uint32_t x = 0; x < actualW; ++x) {
                        result.SetPixel(x, y, img.GetPixel(startX + x, startY + y));
                    }
                }
                return result;
            });
        }
    }
}
