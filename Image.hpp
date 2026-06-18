#pragma once

#include <vector>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <iostream>
#include "Pixel.hpp"
#include "Filter.hpp"

namespace gd {

    struct Transformer;

    class Image
    {
    private:
        uint32_t m_width = 0;
        uint32_t m_height = 0;
        std::vector<Pixel> m_pixels;

    public:
        Image() = default;
        Image(uint32_t width, uint32_t height, const Pixel& defaultColor = BLANK);
        Image(uint32_t width, uint32_t height, const std::vector<Pixel>& pixels);
        Image(uint32_t width, uint32_t height, const Pixel* pixelArray);
        ~Image() = default;

        uint32_t GetWidth() const;
        uint32_t GetHeight() const;
        bool IsEmpty() const;

        void SetPixel(uint32_t x, uint32_t y, const Pixel& p);
        Pixel& GetPixel(uint32_t x, uint32_t y);
        const Pixel& GetPixel(uint32_t x, uint32_t y) const;

        void ReplaceColor(const Pixel& target, const Pixel& replacement);
        bool HasColor(const Pixel& color) const;
        size_t CountColor(const Pixel& color) const;
        std::unordered_map<Pixel, uint32_t> GetAllColorCounts() const;

        Pixel& operator()(uint32_t x, uint32_t y);
        const Pixel& operator()(uint32_t x, uint32_t y) const;

        Pixel* GetData();
        const Pixel* GetData() const;

        void Clear(const Pixel& color = BLANK);
        void Resize(uint32_t newWidth, uint32_t newHeight, const Pixel& fillColor = BLANK);

        static Image Load(const std::string& filepath);
        bool Save(const std::string& filepath) const;

        void ApplyFilter(const Filter& filter, bool useCache = false);
        Image GetFiltered(const Filter& filter, bool useCache = false) const;

        void ApplyTransformer(const Transformer& transformer);
        Image GetTransformed(const Transformer& transformer) const;
    };

    std::ostream& operator<<(std::ostream& os, const Image& img);
}
