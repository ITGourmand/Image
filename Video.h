#pragma once

// ════════════════════════════════════════════════════════════════════════════
//  Video.h — gd::Video
//  Gestion d'animations image par image (GIF et formats statiques).
//  Compatible avec gd::Filter, gd::Image, gd::Pixel.
//
//  Dépendances : Image.h (qui inclut Pixel.h, Filter.h, stb_image, stb_image_write)
//  Nécessite stb_image >= 2.27 pour stbi_load_gif_from_memory.
// ════════════════════════════════════════════════════════════════════════════

#include "Image.hpp"   // Pixel.h, Filter.h, stb_image, stb_image_write

#include <vector>
#include <cstdint>
#include <stdexcept>
#include <algorithm>
#include <string>
#include <filesystem>
#include <fstream>
#include <unordered_map>
#include <cmath>
#include <numeric>
#include <functional>
#include <optional>
#include <cstdlib>   // free()

namespace gd {

// ════════════════════════════════════════════════════════════════════════════
//  Frame — une image + sa durée d'affichage
// ════════════════════════════════════════════════════════════════════════════

struct Frame {
    Image    image;
    uint16_t delay; ///< Durée en centisecondes (standard GIF : 1cs = 10ms)

    Frame() : delay(10) {}

    Frame(Image img, uint16_t delayCs = 10)
        : image(std::move(img)), delay(delayCs) {}

    /// Convertit un FPS en délai centisecondes
    static uint16_t fromFPS(float fps) {
        if (fps <= 0.0f) return 0;
        return static_cast<uint16_t>(std::round(100.0f / fps));
    }

    /// FPS de cette frame
    float getFPS() const {
        return (delay > 0) ? (100.0f / delay) : 0.0f;
    }

    /// Durée en secondes
    float getDuration() const { return delay / 100.0f; }
};


// ════════════════════════════════════════════════════════════════════════════
//  Détails internes — encodeur GIF
// ════════════════════════════════════════════════════════════════════════════

namespace detail {

    // ── Utilitaire ───────────────────────────────────────────────────────────

    inline void writeU16LE(std::vector<uint8_t>& out, uint16_t v) {
        out.push_back(static_cast<uint8_t>(v & 0xFF));
        out.push_back(static_cast<uint8_t>(v >> 8));
    }

    inline int ceilLog2(int n) {
        if (n <= 2) return 1;
        int b = 0;
        while ((1 << b) < n) ++b;
        return b;
    }

    // ── Palette locale ───────────────────────────────────────────────────────

    struct GifPalette {
        std::vector<Pixel> colors; ///< max 256 entrées (paddé à 2^bits)
        uint8_t bits = 8;          ///< taille = 2^bits
        uint8_t size = 0;          ///< = 1 << bits
        int     transparentIdx = -1; ///< -1 si pas de transparence
    };

    inline GifPalette buildPalette(const Image& img) {
        // Compte les fréquences de couleur
        std::unordered_map<uint32_t, uint32_t> freq;
        freq.reserve(256);

        bool hasTransparent = false;
        for (uint32_t y = 0; y < img.GetHeight(); ++y) {
            for (uint32_t x = 0; x < img.GetWidth(); ++x) {
                const Pixel& p = img.GetPixel(x, y);
                if (p.a < 128) hasTransparent = true;
                freq[p.n]++;
            }
        }

        // Trier par fréquence décroissante
        std::vector<std::pair<uint32_t, uint32_t>> sorted(freq.begin(), freq.end());
        std::sort(sorted.begin(), sorted.end(),
            [](const auto& a, const auto& b) { return a.second > b.second; });

        GifPalette palette;
        int maxColors = hasTransparent ? 255 : 256; // réserver 1 slot si transparent

        palette.colors.reserve(256);
        for (size_t i = 0; i < std::min((size_t)maxColors, sorted.size()); ++i) {
            palette.colors.push_back(Pixel(sorted[i].first));
        }

        // Ajouter couleur transparente en dernière position si nécessaire
        if (hasTransparent) {
            palette.transparentIdx = (int)palette.colors.size();
            palette.colors.push_back(Pixel(0, 0, 0, 0)); // entrée fantôme
        }

        // Assurer minimum 2 couleurs valides
        if (palette.colors.empty())      palette.colors.push_back(Pixel(0, 0, 0, 255));
        if (palette.colors.size() == 1)  palette.colors.push_back(Pixel(255, 255, 255, 255));

        int bits = ceilLog2((int)palette.colors.size());
        bits = std::clamp(bits, 1, 8);
        palette.bits = (uint8_t)bits;
        palette.size = (uint8_t)(1 << bits);

        // Padding à 2^bits entrées (requis par GIF)
        while ((int)palette.colors.size() < (int)palette.size) {
            palette.colors.push_back(Pixel(0, 0, 0, 0));
        }

        return palette;
    }

    inline uint8_t nearestColor(const Pixel& p, const GifPalette& palette) {
        // Pixel transparent → index dédié
        if (p.a < 128 && palette.transparentIdx >= 0) {
            return static_cast<uint8_t>(palette.transparentIdx);
        }

        uint8_t  best     = 0;
        uint32_t bestDist = std::numeric_limits<uint32_t>::max();

        int limit = (palette.transparentIdx >= 0)
                    ? palette.transparentIdx  // on exclut le slot transparent
                    : (int)palette.colors.size();

        for (int i = 0; i < limit; ++i) {
            const Pixel& c = palette.colors[i];
            int dr = (int)p.r - c.r;
            int dg = (int)p.g - c.g;
            int db = (int)p.b - c.b;
            uint32_t dist = 2*dr*dr + 4*dg*dg + 3*db*db;
            if (dist == 0) return (uint8_t)i;
            if (dist < bestDist) { bestDist = dist; best = (uint8_t)i; }
        }
        return best;
    }

    inline std::vector<uint8_t> quantizeImage(const Image& img,
                                               const GifPalette& palette) {
        std::vector<uint8_t> indices;
        indices.reserve(img.GetWidth() * img.GetHeight());

        std::unordered_map<uint32_t, uint8_t> cache;
        cache.reserve(256);

        for (uint32_t y = 0; y < img.GetHeight(); ++y) {
            for (uint32_t x = 0; x < img.GetWidth(); ++x) {
                const Pixel& p = img.GetPixel(x, y);
                auto it = cache.find(p.n);
                if (it != cache.end()) {
                    indices.push_back(it->second);
                } else {
                    uint8_t idx = nearestColor(p, palette);
                    cache[p.n] = idx;
                    indices.push_back(idx);
                }
            }
        }
        return indices;
    }

    // ── LZW Encoder (conforme spec GIF) ─────────────────────────────────────

    struct BitWriter {
        std::vector<uint8_t>& out;
        uint32_t buffer    = 0;
        int      bits      = 0;
        uint8_t  block[255];
        int      blockSize = 0;

        explicit BitWriter(std::vector<uint8_t>& o) : out(o) {}

        void write(uint32_t value, int n) {
            buffer |= (value << bits);
            bits   += n;
            while (bits >= 8) {
                block[blockSize++] = buffer & 0xFF;
                buffer >>= 8;
                bits   -= 8;
                if (blockSize == 255) flushBlock();
            }
        }

        void flushBlock() {
            if (blockSize > 0) {
                out.push_back(static_cast<uint8_t>(blockSize));
                out.insert(out.end(), block, block + blockSize);
                blockSize = 0;
            }
        }

        void finish() {
            if (bits > 0) {
                block[blockSize++] = buffer & 0xFF;
            }
            flushBlock();
            out.push_back(0x00); // Block terminator
        }
    };

    inline void lzwEncode(const std::vector<uint8_t>& indices,
                           int minCodeSize,
                           std::vector<uint8_t>& out) {
        const int clearCode = 1 << minCodeSize;
        const int eoiCode   = clearCode + 1;

        out.push_back(static_cast<uint8_t>(minCodeSize));
        BitWriter bw(out);

        int codeSize = minCodeSize + 1;
        int nextCode = eoiCode + 1;
        int maxCode  = 1 << codeSize;

        // Table LZW : clé = (prefix << 8 | suffix) → code
        std::unordered_map<uint64_t, int> table;
        table.reserve(4096);

        auto makeKey = [](int prefix, uint8_t suffix) -> uint64_t {
            return (static_cast<uint64_t>(prefix) << 8) | suffix;
        };

        bw.write(clearCode, codeSize);

        if (indices.empty()) {
            bw.write(eoiCode, codeSize);
            bw.finish();
            return;
        }

        int prefix = indices[0];

        for (size_t i = 1; i < indices.size(); ++i) {
            uint8_t suffix = indices[i];
            uint64_t key   = makeKey(prefix, suffix);

            auto it = table.find(key);
            if (it != table.end()) {
                prefix = it->second;
            } else {
                bw.write(prefix, codeSize);

                if (nextCode < 4096) {
                    table[key] = nextCode++;
                    if (nextCode > maxCode && codeSize < 12) {
                        ++codeSize;
                        maxCode <<= 1;
                    }
                } else {
                    // Table pleine → clear + réinitialisation
                    bw.write(clearCode, codeSize);
                    table.clear();
                    codeSize = minCodeSize + 1;
                    maxCode  = 1 << codeSize;
                    nextCode = eoiCode + 1;
                }
                prefix = suffix;
            }
        }

        bw.write(prefix,  codeSize);
        bw.write(eoiCode, codeSize);
        bw.finish();
    }

    // ── Assembleur GIF binaire ───────────────────────────────────────────────

    inline std::vector<uint8_t> encodeGif(const std::vector<Frame>& frames) {
        if (frames.empty()) return {};

        const uint32_t W = frames[0].image.GetWidth();
        const uint32_t H = frames[0].image.GetHeight();

        std::vector<uint8_t> out;
        out.reserve(W * H * frames.size() / 2 + 1024);

        // ── Header ──────────────────────────────────────────────────────────
        const char* hdr = "GIF89a";
        out.insert(out.end(), hdr, hdr + 6);

        // ── Logical Screen Descriptor ────────────────────────────────────────
        writeU16LE(out, static_cast<uint16_t>(W));
        writeU16LE(out, static_cast<uint16_t>(H));
        out.push_back(0x00); // Pas de Global Color Table
        out.push_back(0x00); // Indice BG
        out.push_back(0x00); // Pixel aspect ratio

        // ── Netscape App Extension (boucle infinie) ──────────────────────────
        out.push_back(0x21); out.push_back(0xFF); out.push_back(0x0B);
        const char* ns = "NETSCAPE2.0";
        out.insert(out.end(), ns, ns + 11);
        out.push_back(0x03); out.push_back(0x01);
        writeU16LE(out, 0);  // Loop count = 0 → infini
        out.push_back(0x00); // Block terminator

        // ── Frames ──────────────────────────────────────────────────────────
        for (const auto& frame : frames) {
            const Image& img = frame.image;
            GifPalette palette = buildPalette(img);
            std::vector<uint8_t> indices = quantizeImage(img, palette);
            bool hasTransp = (palette.transparentIdx >= 0);

            // Graphic Control Extension
            out.push_back(0x21); // Extension introducer
            out.push_back(0xF9); // GCE label
            out.push_back(0x04); // Taille bloc
            uint8_t gceFlags = 0;
            gceFlags |= (0x02 << 2); // Disposal = 2 (Restore to background)
            if (hasTransp) gceFlags |= 0x01;
            out.push_back(gceFlags);
            writeU16LE(out, frame.delay);
            out.push_back(hasTransp
                ? static_cast<uint8_t>(palette.transparentIdx)
                : 0);
            out.push_back(0x00); // Block terminator

            // Image Descriptor
            out.push_back(0x2C); // Image separator
            writeU16LE(out, 0); writeU16LE(out, 0);
            writeU16LE(out, static_cast<uint16_t>(img.GetWidth()));
            writeU16LE(out, static_cast<uint16_t>(img.GetHeight()));
            // Local Color Table présente, non entrelacée
            out.push_back(0x80 | (palette.bits - 1));

            // Local Color Table
            for (const auto& c : palette.colors) {
                out.push_back(c.r);
                out.push_back(c.g);
                out.push_back(c.b);
            }

            // Image Data (LZW)
            int minCodeSize = std::max(2, (int)palette.bits);
            lzwEncode(indices, minCodeSize, out);
        }

        out.push_back(0x3B); // GIF Trailer
        return out;
    }

} // namespace detail


// ════════════════════════════════════════════════════════════════════════════
//  Video
// ════════════════════════════════════════════════════════════════════════════

class Video {
private:
    std::vector<Frame> m_frames;
    uint32_t           m_width  = 0;
    uint32_t           m_height = 0;

    // Met à jour les dimensions à partir de la première frame
    void syncDimensions() {
        if (!m_frames.empty()) {
            m_width  = m_frames[0].image.GetWidth();
            m_height = m_frames[0].image.GetHeight();
        } else {
            m_width = m_height = 0;
        }
    }

public:

    // O------------------------------------------------------------------------------O
    // | CONSTRUCTORS                                                                 |
    // O------------------------------------------------------------------------------O

    Video() = default;

    /// Vidéo vide aux dimensions données (pour AddFrame ultérieur)
    explicit Video(uint32_t w, uint32_t h) : m_width(w), m_height(h) {}

    /// Construit depuis un vecteur de frames existant
    explicit Video(std::vector<Frame> frames) : m_frames(std::move(frames)) {
        syncDimensions();
    }

    ~Video() = default;

    // O------------------------------------------------------------------------------O
    // | GETTERS                                                                      |
    // O------------------------------------------------------------------------------O

    inline uint32_t GetWidth()      const { return m_width; }
    inline uint32_t GetHeight()     const { return m_height; }
    inline size_t   GetFrameCount() const { return m_frames.size(); }
    inline bool     IsEmpty()       const { return m_frames.empty(); }

    /// FPS moyen (basé sur le délai moyen des frames)
    float GetFPS() const {
        if (m_frames.empty()) return 0.0f;
        float sumDelay = 0.0f;
        for (const auto& f : m_frames) sumDelay += f.delay;
        float avg = sumDelay / (float)m_frames.size();
        return (avg > 0.0f) ? (100.0f / avg) : 0.0f;
    }

    /// Durée totale en secondes
    float GetDuration() const {
        float total = 0.0f;
        for (const auto& f : m_frames) total += f.delay / 100.0f;
        return total;
    }

    // O------------------------------------------------------------------------------O
    // | FRAME ACCESS                                                                 |
    // O------------------------------------------------------------------------------O

    inline Frame& GetFrame(size_t i) {
        if (i >= m_frames.size())
            throw std::out_of_range("Video::GetFrame — index hors limites.");
        return m_frames[i];
    }
    inline const Frame& GetFrame(size_t i) const {
        if (i >= m_frames.size())
            throw std::out_of_range("Video::GetFrame — index hors limites.");
        return m_frames[i];
    }

    inline Frame&       operator[](size_t i)       { return m_frames[i]; }
    inline const Frame& operator[](size_t i) const { return m_frames[i]; }

    inline Image&       GetImage(size_t i)       { return GetFrame(i).image; }
    inline const Image& GetImage(size_t i) const { return GetFrame(i).image; }

    // O------------------------------------------------------------------------------O
    // | FRAME MANAGEMENT                                                             |
    // O------------------------------------------------------------------------------O

    /// Ajoute une frame à la fin
    void AddFrame(Image img, uint16_t delayCs = 10) {
        if (m_frames.empty()) {
            m_width  = img.GetWidth();
            m_height = img.GetHeight();
        }
        m_frames.emplace_back(std::move(img), delayCs);
    }

    void AddFrame(Frame frame) {
        if (m_frames.empty()) {
            m_width  = frame.image.GetWidth();
            m_height = frame.image.GetHeight();
        }
        m_frames.push_back(std::move(frame));
    }

    /// Insère une frame à la position index
    void InsertFrame(size_t index, Image img, uint16_t delayCs = 10) {
        if (index > m_frames.size())
            throw std::out_of_range("Video::InsertFrame — index hors limites.");
        m_frames.insert(m_frames.begin() + (ptrdiff_t)index,
                        Frame(std::move(img), delayCs));
        syncDimensions();
    }

    /// Supprime la frame à l'index donné
    void RemoveFrame(size_t index) {
        if (index >= m_frames.size())
            throw std::out_of_range("Video::RemoveFrame — index hors limites.");
        m_frames.erase(m_frames.begin() + (ptrdiff_t)index);
        syncDimensions();
    }

    /// Vide toutes les frames
    void Clear() {
        m_frames.clear();
        m_width = m_height = 0;
    }

    // O------------------------------------------------------------------------------O
    // | DELAY / FPS                                                                  |
    // O------------------------------------------------------------------------------O

    /// Applique un délai uniforme à toutes les frames
    void SetDelay(uint16_t delayCs) {
        for (auto& f : m_frames) f.delay = delayCs;
    }

    void SetDelay(size_t index, uint16_t delayCs) {
        GetFrame(index).delay = delayCs;
    }

    /// Applique un FPS uniforme à toutes les frames
    void SetFPS(float fps) {
        SetDelay(Frame::fromFPS(fps));
    }

    void SetFPS(size_t index, float fps) {
        SetDelay(index, Frame::fromFPS(fps));
    }

    // O------------------------------------------------------------------------------O
    // | FILTERS                                                                      |
    // O------------------------------------------------------------------------------O

    /// Applique un filtre à toutes les frames (modifie en place)
    void ApplyFilter(const Filter& filter, bool useCache = true) {
        for (auto& f : m_frames) f.image.ApplyFilter(filter, useCache);
    }

    /// Applique un filtre à une frame spécifique uniquement
    void ApplyFilterToFrame(size_t index, const Filter& filter, bool useCache = true) {
        GetFrame(index).image.ApplyFilter(filter, useCache);
    }

    /// Applique un filtre à une plage de frames [start, end[
    void ApplyFilterToRange(size_t start, size_t end,
                            const Filter& filter, bool useCache = true) {
        end = std::min(end, m_frames.size());
        for (size_t i = start; i < end; ++i)
            m_frames[i].image.ApplyFilter(filter, useCache);
    }

    /// Renvoie une nouvelle Video avec le filtre appliqué (non-destructif)
    [[nodiscard]] Video WithFilter(const Filter& filter, bool useCache = true) const {
        Video result;
        result.m_width  = m_width;
        result.m_height = m_height;
        result.m_frames.reserve(m_frames.size());
        for (const auto& f : m_frames) {
            Frame copy = f;
            copy.image.ApplyFilter(filter, useCache);
            result.m_frames.push_back(std::move(copy));
        }
        return result;
    }

    // O------------------------------------------------------------------------------O
    // | MANIPULATION                                                                 |
    // O------------------------------------------------------------------------------O

    /// Renverse l'ordre des frames
    void Reverse() {
        std::reverse(m_frames.begin(), m_frames.end());
    }

    /// Ping-pong : A B C → A B C B A
    void PingPong() {
        if (m_frames.size() < 2) return;
        std::vector<Frame> rev(m_frames.rbegin() + 1, m_frames.rend() - 1);
        for (auto& f : rev) m_frames.push_back(f);
    }

    /// Garde 1 frame sur `step` (accélère la vidéo)
    void SkipFrames(size_t step) {
        if (step <= 1) return;
        std::vector<Frame> kept;
        kept.reserve(m_frames.size() / step + 1);
        for (size_t i = 0; i < m_frames.size(); i += step)
            kept.push_back(std::move(m_frames[i]));
        m_frames = std::move(kept);
    }

    /// Duplique chaque frame N fois (ralentit la vidéo)
    void SlowDown(size_t factor) {
        if (factor <= 1) return;
        std::vector<Frame> slow;
        slow.reserve(m_frames.size() * factor);
        for (const auto& f : m_frames)
            for (size_t i = 0; i < factor; ++i) slow.push_back(f);
        m_frames = std::move(slow);
    }

    /// Répète la vidéo N fois
    void Loop(size_t times) {
        if (times <= 1 || m_frames.empty()) return;
        std::vector<Frame> original = m_frames;
        m_frames.reserve(original.size() * times);
        for (size_t i = 1; i < times; ++i)
            m_frames.insert(m_frames.end(), original.begin(), original.end());
    }

    // O------------------------------------------------------------------------------O
    // | PIXEL UTILITIES (sur toutes les frames)                                     |
    // O------------------------------------------------------------------------------O

    /// Remplace une couleur dans toutes les frames
    void ReplaceColor(const Pixel& target, const Pixel& replacement) {
        for (auto& f : m_frames) f.image.ReplaceColor(target, replacement);
    }

    /// Vérifie si une couleur existe dans au moins une frame
    bool HasColor(const Pixel& color) const {
        for (const auto& f : m_frames)
            if (f.image.HasColor(color)) return true;
        return false;
    }

    /// Compte les occurrences d'une couleur sur toutes les frames
    size_t CountColor(const Pixel& color) const {
        size_t total = 0;
        for (const auto& f : m_frames) total += f.image.CountColor(color);
        return total;
    }

    /// Compte les couleurs uniques sur toutes les frames
    std::unordered_map<Pixel, uint32_t> GetAllColorCounts() const {
        std::unordered_map<Pixel, uint32_t> counts;
        for (const auto& f : m_frames) {
            auto frameCounts = f.image.GetAllColorCounts();
            for (const auto& [px, cnt] : frameCounts)
                counts[px] += cnt;
        }
        return counts;
    }

    /// Nombre de couleurs uniques dans toute la vidéo
    size_t GetUniqueColorCount() const {
        return GetAllColorCounts().size();
    }

    // O------------------------------------------------------------------------------O
    // | EXTRACTION                                                                   |
    // O------------------------------------------------------------------------------O

    /// Toutes les images sans leur délai
    std::vector<Image> GetImages() const {
        std::vector<Image> imgs;
        imgs.reserve(m_frames.size());
        for (const auto& f : m_frames) imgs.push_back(f.image);
        return imgs;
    }

    /// Première frame comme image statique (vignette)
    Image GetThumbnail() const {
        return m_frames.empty() ? Image() : m_frames[0].image;
    }

    /// Dernière frame
    Image GetLastFrame() const {
        return m_frames.empty() ? Image() : m_frames.back().image;
    }

    /// Sous-séquence [start, start+count[
    [[nodiscard]] Video SubRange(size_t start, size_t count) const {
        Video result;
        result.m_width  = m_width;
        result.m_height = m_height;
        size_t end = std::min(start + count, m_frames.size());
        for (size_t i = start; i < end; ++i)
            result.m_frames.push_back(m_frames[i]);
        return result;
    }

    // O------------------------------------------------------------------------------O
    // | STATIC FACTORIES                                                             |
    // O------------------------------------------------------------------------------O

    /// Construit une Video depuis un vecteur d'images avec un délai uniforme
    static Video FromImages(const std::vector<Image>& images, uint16_t delayCs = 10) {
        Video v;
        for (const auto& img : images) v.AddFrame(img, delayCs);
        return v;
    }

    /// Concatène deux vidéos
    static Video Concat(const Video& a, const Video& b) {
        Video result = a;
        for (const auto& f : b.m_frames) result.AddFrame(f);
        return result;
    }

    // O------------------------------------------------------------------------------O
    // | IMPORT / EXPORT                                                              |
    // O------------------------------------------------------------------------------O

    /// Charge un GIF animé ou une image statique (= video d'1 frame)
    static Video Load(const std::string& filepath) {
        std::string ext = std::filesystem::path(filepath).extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

        if (ext == ".gif") {
            return LoadGif(filepath);
        }

        // Image statique → vidéo d'une frame
        Image img = Image::Load(filepath);
        if (img.IsEmpty()) return Video();
        Video v;
        v.AddFrame(std::move(img));
        return v;
    }

    /// Sauvegarde — format déduit de l'extension (.gif, .png, .jpg…)
    bool Save(const std::string& filepath) const {
        if (IsEmpty()) return false;

        std::string ext = std::filesystem::path(filepath).extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

        if (ext == ".gif") return SaveGif(filepath);

        // Format statique : sauve la première frame uniquement
        return m_frames[0].image.Save(filepath);
    }

    /// Sauvegarde explicite en GIF animé
    bool SaveGif(const std::string& filepath) const {
        if (IsEmpty()) return false;
        std::vector<uint8_t> data = detail::encodeGif(m_frames);
        if (data.empty()) return false;
        std::ofstream file(filepath, std::ios::binary);
        if (!file.is_open()) return false;
        file.write(reinterpret_cast<const char*>(data.data()),
                   static_cast<std::streamsize>(data.size()));
        return file.good();
    }

    /// Exporte chaque frame en image séparée
    /// Ex : SaveFrames("./frames", "frame_", ".png")
    ///      → ./frames/frame_000.png, ./frames/frame_001.png, …
    bool SaveFrames(const std::string& baseDir,
                    const std::string& prefix = "frame_",
                    const std::string& ext    = ".png") const {
        std::filesystem::create_directories(baseDir);
        bool ok = true;
        for (size_t i = 0; i < m_frames.size(); ++i) {
            // Numérotation zéro-paddée sur 3 chiffres
            char buf[8];
            std::snprintf(buf, sizeof(buf), "%03zu", i);
            std::string path = baseDir + "/" + prefix + buf + ext;
            if (!m_frames[i].image.Save(path)) ok = false;
        }
        return ok;
    }

    // O------------------------------------------------------------------------------O
    // | ITERATORS                                                                    |
    // O------------------------------------------------------------------------------O

    auto begin()        { return m_frames.begin(); }
    auto end()          { return m_frames.end(); }
    auto begin()  const { return m_frames.begin(); }
    auto end()    const { return m_frames.end(); }
    auto cbegin() const { return m_frames.cbegin(); }
    auto cend()   const { return m_frames.cend(); }

    // O------------------------------------------------------------------------------O
    // | PRIVATE — LOADERS                                                            |
    // O------------------------------------------------------------------------------O

private:
    static Video LoadGif(const std::string& filepath) {
        // Lecture du fichier en mémoire
        std::ifstream file(filepath, std::ios::binary | std::ios::ate);
        if (!file.is_open()) return Video();

        std::streamsize sz = file.tellg();
        file.seekg(0, std::ios::beg);
        std::vector<uint8_t> buf(static_cast<size_t>(sz));
        if (!file.read(reinterpret_cast<char*>(buf.data()), sz)) return Video();

        // Décodage GIF multi-frames
        int* delays = nullptr;
        int  x = 0, y = 0, z = 0, comp = 0;

        stbi_uc* data = stbi_load_gif_from_memory(
            buf.data(), static_cast<int>(buf.size()),
            &delays, &x, &y, &z, &comp, 4);

        if (!data || z <= 0) {
            if (data)   stbi_image_free(data);
            if (delays) free(delays);
            return Video();
        }

        Video v;
        v.m_width  = static_cast<uint32_t>(x);
        v.m_height = static_cast<uint32_t>(y);
        v.m_frames.reserve(static_cast<size_t>(z));

        const size_t frameBytes = static_cast<size_t>(x) * y * 4;

        for (int i = 0; i < z; ++i) {
            Image img(static_cast<uint32_t>(x), static_cast<uint32_t>(y));
            std::memcpy(img.GetData(), data + i * frameBytes, frameBytes);

            // stb_image retourne les délais en millisecondes (GIF source = centisecondes)
            // On repasse en centisecondes pour notre stockage interne.
            uint16_t delayCs = 10; // défaut 100ms
            if (delays && delays[i] > 0)
                delayCs = static_cast<uint16_t>(delays[i] / 10);

            v.m_frames.emplace_back(std::move(img), delayCs);
        }

        stbi_image_free(data);
        free(delays);
        return v;
    }
};

// ════════════════════════════════════════════════════════════════════════════
//  Stream operator
// ════════════════════════════════════════════════════════════════════════════

inline std::ostream& operator<<(std::ostream& os, const Video& v) {
    os << "gd::Video["
       << v.GetWidth() << "x" << v.GetHeight()
       << " | " << v.GetFrameCount() << " frames"
       << " | " << v.GetDuration() << "s"
       << " @ " << v.GetFPS() << " fps"
       << (v.IsEmpty() ? " (vide)" : "")
       << "]";
    return os;
}

} // namespace gd
