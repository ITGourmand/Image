#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include "mixbox.h"

#if defined(__GNUC__) || defined(__clang__)
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wpedantic"
#endif

namespace gd {

    struct HSL {
        float h, s, l;
    };

    struct HSV {
        float h, s, v;
    };

    struct Lab {
        float L, a, b;
    };

    constexpr uint32_t nDefaultPixel = 0xFFFFFFFF;
    constexpr float INV_255 = 1.0f / 255.0f;

    struct Pixel {
        union {
            uint32_t n = nDefaultPixel;
            struct {
                uint8_t r, g, b, a;
            };
        };

        constexpr Pixel() { n = nDefaultPixel; }
        constexpr Pixel(uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha = 255) 
            : r(red), g(green), b(blue), a(alpha) {}
        constexpr Pixel(uint32_t p) { n = p; }
        
        Pixel(const HSL &hsl, uint8_t alpha = 255);
        Pixel(const HSV &hsv, uint8_t alpha = 255);
        Pixel(const Lab &c, uint8_t alpha = 255);
        Pixel(std::string_view hex);

        Pixel &operator=(const Pixel &v) = default;

        uint32_t ToABGR() const;
        uint32_t ToRGBA() const;
        HSL toHSL() const;
        HSV toHSV() const;
        Lab toOklab() const;
        std::string toHex(bool includeAlpha = false) const;
        float getDeltaEsq(const Pixel &other) const;

        bool operator==(const Pixel &p) const { return n == p.n; }
        bool operator!=(const Pixel &p) const { return n != p.n; }

        Pixel operator*(const float i) const;
        Pixel operator/(const float i) const;
        Pixel &operator*=(const float i);
        Pixel &operator/=(const float i);

        Pixel operator+(const Pixel &p) const;
        Pixel operator-(const Pixel &p) const;
        Pixel &operator+=(const Pixel &p);
        Pixel &operator-=(const Pixel &p);

        Pixel operator*(const Pixel &p) const;
        Pixel &operator*=(const Pixel &p);

        bool operator>(const Pixel &p) const { return n > p.n; }
        bool operator<(const Pixel &p) const { return n < p.n; }

        Pixel inv() const { return Pixel(255 - r, 255 - g, 255 - b, a); }
    };

    std::ostream &operator<<(std::ostream &os, const Pixel &p);

    Pixel PixelF(float red, float green, float blue, float alpha = 1.0f);
    Pixel PixelHSL(float h, float s, float l, float alpha = 1.0f);
    Pixel PixelHSV(float h, float s, float v, float alpha = 1.0f);
    Pixel PixelLab(float L, float a, float b, float alpha = 1.0f);

    Pixel PixelLerp(const gd::Pixel &p1, const gd::Pixel &p2, float t);
    Pixel PixelPaintLerp(const gd::Pixel &p1, const gd::Pixel &p2, float t);

    extern const Pixel GREY, DARK_GREY, VERY_DARK_GREY;
    extern const Pixel RED, DARK_RED, VERY_DARK_RED;
    extern const Pixel YELLOW, DARK_YELLOW, VERY_DARK_YELLOW;
    extern const Pixel GREEN, DARK_GREEN, VERY_DARK_GREEN;
    extern const Pixel CYAN, DARK_CYAN, VERY_DARK_CYAN;
    extern const Pixel BLUE, DARK_BLUE, VERY_DARK_BLUE;
    extern const Pixel MAGENTA, DARK_MAGENTA, VERY_DARK_MAGENTA;
    extern const Pixel PINK, DARK_PINK, VERY_DARK_PINK;
    extern const Pixel WHITE, BLACK, BLANK, TANGERINE;

    using ColorMapping = std::unordered_map<Pixel, Pixel>;
} // namespace gd

namespace std {
    template <>
    struct hash<gd::Pixel> {
        size_t operator()(const gd::Pixel &p) const {
            return std::hash<uint32_t>{}(p.n);
        }
    };
} // namespace std
#if defined(__GNUC__) || defined(__clang__)
    #pragma GCC diagnostic pop
#endif