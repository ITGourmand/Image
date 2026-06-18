#include "Image.hpp"
#include "Transformer.hpp"
#include <filesystem>
#include <algorithm>
#include <cstring>
#include <stdexcept>

#if defined(__GNUC__) || defined(__clang__)
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif

#define STB_IMAGE_IMPLEMENTATION
#include "stb/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb/stb_image_write.h"

#if defined(__GNUC__) || defined(__clang__)
    #pragma GCC diagnostic pop
#endif

namespace gd {

    Image::Image(uint32_t width, uint32_t height, const Pixel& defaultColor)
        : m_width(width), m_height(height), m_pixels(width * height, defaultColor) {}

    Image::Image(uint32_t width, uint32_t height, const std::vector<Pixel>& pixels)
        : m_width(width), m_height(height), m_pixels(pixels)
    {
        if (m_pixels.size() != static_cast<size_t>(width * height)) {
            throw std::invalid_argument("Pixel vector size does not match dimensions.");
        }
    }

    Image::Image(uint32_t width, uint32_t height, const Pixel* pixelArray)
        : m_width(width), m_height(height)
    {
        if (pixelArray && width > 0 && height > 0) {
            m_pixels.assign(pixelArray, pixelArray + (width * height));
        }
    }

    uint32_t Image::GetWidth() const { return m_width; }
    uint32_t Image::GetHeight() const { return m_height; }
    bool Image::IsEmpty() const { return m_pixels.empty(); }

    void Image::SetPixel(uint32_t x, uint32_t y, const Pixel& p)
    {
        if (x < m_width && y < m_height) {
            m_pixels[y * m_width + x] = p;
        }
    }

    Pixel& Image::GetPixel(uint32_t x, uint32_t y)
    {
        if (x >= m_width || y >= m_height) {
            throw std::out_of_range("Image coordinates out of bounds.");
        }
        return m_pixels[y * m_width + x];
    }

    const Pixel& Image::GetPixel(uint32_t x, uint32_t y) const
    {
        if (x >= m_width || y >= m_height) {
            throw std::out_of_range("Image coordinates out of bounds.");
        }
        return m_pixels[y * m_width + x];
    }

    void Image::ReplaceColor(const Pixel& target, const Pixel& replacement) {
        std::replace(m_pixels.begin(), m_pixels.end(), target, replacement);
    }

    bool Image::HasColor(const Pixel& color) const {
        return std::find(m_pixels.begin(), m_pixels.end(), color) != m_pixels.end();
    }

    size_t Image::CountColor(const Pixel& color) const {
        return std::count(m_pixels.begin(), m_pixels.end(), color);
    }

    std::unordered_map<Pixel, uint32_t> Image::GetAllColorCounts() const {
        std::unordered_map<Pixel, uint32_t> counts;
        counts.reserve(256);
        for (const auto& p : m_pixels) {
            counts[p]++;
        }
        return counts;
    }

    Pixel& Image::operator()(uint32_t x, uint32_t y) { return m_pixels[y * m_width + x]; }
    const Pixel& Image::operator()(uint32_t x, uint32_t y) const { return m_pixels[y * m_width + x]; }

    Pixel* Image::GetData() { return m_pixels.data(); }
    const Pixel* Image::GetData() const { return m_pixels.data(); }

    void Image::Clear(const Pixel& color)
    {
        std::fill(m_pixels.begin(), m_pixels.end(), color);
    }

    void Image::Resize(uint32_t newWidth, uint32_t newHeight, const Pixel& fillColor)
    {
        m_width = newWidth;
        m_height = newHeight;
        m_pixels.assign(newWidth * newHeight, fillColor);
    }

    Image Image::Load(const std::string& filepath) {
        int width, height, channels;
        unsigned char* data = stbi_load(filepath.c_str(), &width, &height, &channels, 4);
        if (data == nullptr) {
            return Image();
        }
        Image img(static_cast<uint32_t>(width), static_cast<uint32_t>(height));
        std::memcpy(img.GetData(), data, width * height * sizeof(Pixel));
        stbi_image_free(data);
        return img;
    }

    bool Image::Save(const std::string& filepath) const {
        if (IsEmpty()) return false;
        std::string ext = std::filesystem::path(filepath).extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
        int success = 0;
        int stride = m_width * sizeof(Pixel);
        if (ext == ".png") {
            success = stbi_write_png(filepath.c_str(), m_width, m_height, 4, m_pixels.data(), stride);
        }
        else if (ext == ".jpg" || ext == ".jpeg") {
            success = stbi_write_jpg(filepath.c_str(), m_width, m_height, 4, m_pixels.data(), 90);
        }
        else if (ext == ".bmp") {
            success = stbi_write_bmp(filepath.c_str(), m_width, m_height, 4, m_pixels.data());
        }
        else if (ext == ".tga") {
            success = stbi_write_tga(filepath.c_str(), m_width, m_height, 4, m_pixels.data());
        }
        return success != 0;
    }

    void Image::ApplyFilter(const Filter& filter, bool useCache) {
        if (m_pixels.empty()) return;

        if (!useCache) {
            filter.rule(m_pixels.data(), m_pixels.size());
            return;
        }

        ColorMapping cache;
        cache.reserve(256);
        for (auto& p : m_pixels) {
            auto it = cache.find(p);
            if (it != cache.end()) {
                p = it->second;
            } else {
                Pixel original = p;
                Pixel temp = p;
                filter.rule(&temp, 1);
                p = temp;
                cache[original] = p;
            }
        }
    }

    Image Image::GetFiltered(const Filter& filter, bool useCache) const {
        Image copy = *this;
        copy.ApplyFilter(filter, useCache);
        return copy;
    }

    void Image::ApplyTransformer(const Transformer& transformer) {
        *this = transformer.rule(*this);
    }

    void Image::ApplyTransformer(const Transformer& transformer) {
        *this = transformer.rule(*this);
    }

    Image Image::GetTransformed(const Transformer& transformer) const {
        return transformer.rule(*this);
    }

    std::ostream& operator<<(std::ostream& os, const Image& img) {
        os << "gd::Image[" << img.GetWidth() << "x" << img.GetHeight() << "] "
           << (img.IsEmpty() ? "(Empty)" : "(Valid Data)");
        return os;
    }
}
