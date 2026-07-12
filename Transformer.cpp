#include "Transformer.hpp"
#include "Image.hpp"
#include <algorithm>

namespace gd {

    Transformer::Transformer(std::string name, std::function<Image(const Image&)> r)
        : name(std::move(name)), rule(std::move(r)) {}

    namespace Transformers {

        const Transformer FlipHorizontal("Miroir Horizontal", [](const Image& img) {
            uint32_t w = img.GetWidth();
            uint32_t h = img.GetHeight();
            Image result(w, h);
            for (uint32_t y = 0; y < h; ++y) {
                for (uint32_t x = 0; x < w; ++x) {
                    result(w - 1 - x, y) = img(x, y);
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
                    result(x, h - 1 - y) = img(x, y);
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
                    result(h - 1 - y, x) = img(x, y);
                }
            }
            return result;
        });

        Transformer Crop(uint32_t startX, uint32_t startY, uint32_t cropW, uint32_t cropH) {
            return Transformer("Recadrage", [startX, startY, cropW, cropH](const Image& img) {
                uint32_t w = img.GetWidth();
                uint32_t h = img.GetHeight();
                uint32_t actualW = (startX + cropW > w) ? (w - startX) : cropW;
                uint32_t actualH = (startY + cropH > h) ? (h - startY) : cropH;
                Image result(actualW, actualH);
                for (uint32_t y = 0; y < actualH; ++y) {
                    for (uint32_t x = 0; x < actualW; ++x) {
                        result(x, y) = img(startX + x, startY + y);
                    }
                }
                return result;
            });
        }

        Transformer Append(const Image& otherImage, uint8_t flags) {
            return Transformer("Append Générique", [otherImage, flags](const Image& baseImg) {
                
                bool up    = (flags & AppendDirection::AppendUp);
                bool down  = (flags & AppendDirection::AppendDown);
                bool left  = (flags & AppendDirection::AppendLeft);
                bool right = (flags & AppendDirection::AppendRight);

                if (up && down)    { up = false; down = false; }
                if (left && right) { left = false; right = false; }

                const uint32_t w1 = baseImg.GetWidth();
                const uint32_t h1 = baseImg.GetHeight();
                const uint32_t w2 = otherImage.GetWidth();
                const uint32_t h2 = otherImage.GetHeight();

                const bool isVertical   = up || down;
                const bool isHorizontal = left || right;
                const bool isCenter     = !isVertical && !isHorizontal;

                const uint32_t totalW = isHorizontal ? (w1 + w2) : std::max(w1, w2);
                const uint32_t totalH = isVertical   ? (h1 + h2) : std::max(h1, h2);

                Image result(totalW, totalH, BLANK);

                const uint32_t x1 = isCenter ? (totalW - w1) / 2 : (left  ? w2 : 0);
                const uint32_t y1 = isCenter ? (totalH - h1) / 2 : (up    ? h2 : 0);
                const uint32_t x2 = isCenter ? (totalW - w2) / 2 : (right ? w1 : 0);
                const uint32_t y2 = isCenter ? (totalH - h2) / 2 : (down  ? h1 : 0);

                auto drawBase = [&]() {
                    for (uint32_t y = 0; y < h1; ++y) {
                        for (uint32_t x = 0; x < w1; ++x) {
                            result(x1 + x, y1 + y) = baseImg(x, y);
                        }
                    }
                };
        
                auto drawOther = [&]() {
                    for (uint32_t y = 0; y < h2; ++y) {
                        for (uint32_t x = 0; x < w2; ++x) {
                            result(x2 + x, y2 + y) = otherImage(x, y);
                        }
                    }
                };

                if (isCenter && (w2 > w1 || h2 > h1)) {
                    drawOther();
                    drawBase();
                } else {
                    drawBase();
                    drawOther();
                }

                return result;
            });
        }

        Transformer Merge(const Image& otherImage, float factor) {
            const float clampedFactor = std::clamp(factor, 0.0f, 1.0f);
        
            return Transformer("Fusion d'Images", [otherImage, clampedFactor](const Image& baseImg) {
                const uint32_t w1 = baseImg.GetWidth();
                const uint32_t h1 = baseImg.GetHeight();
                const uint32_t w2 = otherImage.GetWidth();
                const uint32_t h2 = otherImage.GetHeight();

                const uint32_t intersectW = std::min(w1, w2);
                const uint32_t intersectH = std::min(h1, h2);
        
                Image result = baseImg;
                for (uint32_t y = 0; y < intersectH; ++y) {
                    for (uint32_t x = 0; x < intersectW; ++x) {
                        result(x, y) = PixelLerp(baseImg(x, y), otherImage(x, y), clampedFactor);
                    }
                }
        
                return result;
            });
        }
    }
}