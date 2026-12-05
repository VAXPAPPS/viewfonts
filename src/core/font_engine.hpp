#pragma once
/// @file font_engine.hpp
/// @brief Fontconfig-backed system & user font discovery, installation, and removal engine.

#include <cstdint>
#include <string>
#include <vector>

namespace vfonts {

struct FontStyleFace {
    std::string style;
    std::string file_path;
    std::string format;
    int         weight            = 80;
    int         slant             = 0;
    bool        is_monospace      = false;
    bool        is_user_installed = false;
    uint64_t    file_size_bytes   = 0;
};

struct FontFamilyGroup {
    std::string family;
    bool        has_arabic    = false;
    bool        is_monospace  = false;
    bool        has_user_face = false;
    std::vector<FontStyleFace> faces;
};

struct FontOpResult {
    bool        ok = false;
    int         affected_count = 0;
    std::string primary_family;
    std::string message;
};

class FontEngine {
public:
    [[nodiscard]] static std::vector<FontFamilyGroup> listInstalledFonts();
    [[nodiscard]] static FontOpResult installFontFiles(const std::vector<std::string>& paths);
    [[nodiscard]] static FontOpResult deleteFontFile(const std::string& file_path);

    [[nodiscard]] static bool isSupportedFontFile(const std::string& path);
    [[nodiscard]] static std::string formatFileSize(uint64_t bytes);
    [[nodiscard]] static std::string weightLabel(int fc_weight);
    [[nodiscard]] static std::string userFontsDir();
};

} // namespace vfonts

