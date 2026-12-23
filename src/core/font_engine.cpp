/// @file font_engine.cpp
/// @brief Fontconfig-backed font scanner, installer (~/.local/share/fonts), and safe uninstaller.

#include "core/font_engine.hpp"
#include "core/i18n.hpp"

#include <fontconfig/fontconfig.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <unordered_set>

namespace vfonts {

namespace fs = std::filesystem;

namespace {

std::string toLowerCopy(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

std::string getHomePrefix() {
    const char* h = std::getenv("HOME");
    if (!h || h[0] == '\0') return "";
    std::string p(h);
    if (p.back() != '/') p.push_back('/');
    return p;
}

void refreshFontCache() {
    (void)std::system("fc-cache -f >/dev/null 2>&1");
    FcInitReinitialize();
}

} // namespace

std::string FontEngine::userFontsDir() {
    std::string home = getHomePrefix();
    if (home.empty()) return "/tmp/vaxp-fonts";
    return home + ".local/share/fonts/vaxp-fonts";
}

bool FontEngine::isSupportedFontFile(const std::string& path) {
    fs::path p(path);
    std::string ext = toLowerCopy(p.extension().string());
    return ext == ".ttf" || ext == ".otf" || ext == ".ttc" ||
           ext == ".otc" || ext == ".woff" || ext == ".woff2";
}

std::string FontEngine::formatFileSize(uint64_t bytes) {
    char buf[48];
    if (bytes >= 1024ULL * 1024ULL) {
        std::snprintf(buf, sizeof(buf), "%.2f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
    } else if (bytes >= 1024ULL) {
        std::snprintf(buf, sizeof(buf), "%.1f KB", static_cast<double>(bytes) / 1024.0);
    } else {
        std::snprintf(buf, sizeof(buf), "%llu B", static_cast<unsigned long long>(bytes));
    }
    return buf;
}

std::string FontEngine::weightLabel(int w) {
    if (w <= 20)  return i18n::tr("Thin");
    if (w <= 45)  return i18n::tr("ExtraLight");
    if (w <= 60)  return i18n::tr("Light");
    if (w <= 90)  return i18n::tr("Regular");
    if (w <= 120) return i18n::tr("Medium");
    if (w <= 190) return i18n::tr("SemiBold");
    if (w <= 205) return i18n::tr("Bold");
    return i18n::tr("Black");
}

std::vector<FontFamilyGroup> FontEngine::listInstalledFonts() {
    std::vector<FontFamilyGroup> result;
    FcConfig* cfg = FcInitLoadConfigAndFonts();
    if (!cfg) return result;

    FcPattern* pat = FcPatternCreate();
    FcObjectSet* os = FcObjectSetBuild(
        FC_FAMILY, FC_STYLE, FC_FILE, FC_FONTFORMAT,
        FC_WEIGHT, FC_SLANT, FC_SPACING, FC_LANG, nullptr);

    FcFontSet* fs_list = FcFontList(cfg, pat, os);
    const std::string home = getHomePrefix();

    struct FamilyAccum {
        FontFamilyGroup group;
        std::unordered_set<std::string> seen_files;
    };
    std::map<std::string, FamilyAccum> by_family;

    if (fs_list) {
        for (int i = 0; i < fs_list->nfont; ++i) {
            FcPattern* font = fs_list->fonts[i];
            FcChar8* fam_s = nullptr;
            FcChar8* sty_s = nullptr;
            FcChar8* file_s = nullptr;
            FcChar8* fmt_s = nullptr;

            if (FcPatternGetString(font, FC_FAMILY, 0, &fam_s) != FcResultMatch || !fam_s) continue;
            if (FcPatternGetString(font, FC_FILE, 0, &file_s) != FcResultMatch || !file_s) continue;

            std::string family(reinterpret_cast<const char*>(fam_s));
            std::string file_path(reinterpret_cast<const char*>(file_s));
            if (family.empty() || file_path.empty()) continue;

            std::string style = "Regular";
            if (FcPatternGetString(font, FC_STYLE, 0, &sty_s) == FcResultMatch && sty_s) {
                style = reinterpret_cast<const char*>(sty_s);
            }

            std::string fmt = "Font";
            if (FcPatternGetString(font, FC_FONTFORMAT, 0, &fmt_s) == FcResultMatch && fmt_s) {
                fmt = reinterpret_cast<const char*>(fmt_s);
            }

            int weight = FC_WEIGHT_REGULAR;
            FcPatternGetInteger(font, FC_WEIGHT, 0, &weight);

            int slant = FC_SLANT_ROMAN;
            FcPatternGetInteger(font, FC_SLANT, 0, &slant);

            int spacing = FC_PROPORTIONAL;
            FcPatternGetInteger(font, FC_SPACING, 0, &spacing);
            bool mono = (spacing == FC_MONO || spacing == FC_CHARCELL);

            bool arabic = false;
            FcLangSet* ls = nullptr;
            if (FcPatternGetLangSet(font, FC_LANG, 0, &ls) == FcResultMatch && ls) {
                arabic = (FcLangSetHasLang(ls, reinterpret_cast<const FcChar8*>("ar")) != FcLangDifferentLang);
            }

            bool is_user = (!home.empty() && file_path.rfind(home, 0) == 0);

            auto& acc = by_family[family];
            if (acc.group.family.empty()) {
                acc.group.family = family;
            }
            if (arabic)  acc.group.has_arabic    = true;
            if (mono)    acc.group.is_monospace  = true;
            if (is_user) acc.group.has_user_face = true;

            std::string dedup_key = file_path + "|" + style;
            if (acc.seen_files.insert(dedup_key).second) {
                FontStyleFace face;
                face.style             = std::move(style);
                face.file_path         = file_path;
                face.format            = std::move(fmt);
                face.weight            = weight;
                face.slant             = slant;
                face.is_monospace      = mono;
                face.is_user_installed = is_user;
                std::error_code ec;
                auto sz = fs::file_size(file_path, ec);
                face.file_size_bytes = ec ? 0 : static_cast<uint64_t>(sz);
                acc.group.faces.push_back(std::move(face));
            }
        }
        FcFontSetDestroy(fs_list);
    }

    FcObjectSetDestroy(os);
    FcPatternDestroy(pat);
    FcConfigDestroy(cfg);

    result.reserve(by_family.size());
    for (auto& [name, acc] : by_family) {
        std::sort(acc.group.faces.begin(), acc.group.faces.end(),
                  [](const FontStyleFace& a, const FontStyleFace& b) {
                      if (a.weight != b.weight) return a.weight < b.weight;
                      if (a.slant != b.slant)   return a.slant < b.slant;
                      return a.style < b.style;
                  });
        result.push_back(std::move(acc.group));
    }

    std::sort(result.begin(), result.end(), [](const FontFamilyGroup& a, const FontFamilyGroup& b) {
        return toLowerCopy(a.family) < toLowerCopy(b.family);
    });

    return result;
}

FontOpResult FontEngine::installFontFiles(const std::vector<std::string>& paths) {
    FontOpResult res;
    if (paths.empty()) {
        res.message = i18n::tr("No font files selected.");
        return res;
    }

    std::error_code ec;
    fs::path dest_dir(userFontsDir());
    fs::create_directories(dest_dir, ec);
    if (ec) {
        res.message = i18n::tr("Failed to create user fonts directory.");
        return res;
    }

    std::vector<std::string> installed_paths;
    for (const auto& src_str : paths) {
        fs::path src(src_str);
        if (!fs::is_regular_file(src, ec) || !isSupportedFontFile(src_str)) continue;

        fs::path dst = dest_dir / src.filename();
        fs::copy_file(src, dst, fs::copy_options::overwrite_existing, ec);
        if (!ec) {
            installed_paths.push_back(dst.string());
            res.affected_count++;
        }
    }

    if (res.affected_count == 0) {
        res.message = i18n::tr("No supported font files (.ttf, .otf, .ttc, .woff2) were installed.");
        return res;
    }

    refreshFontCache();

    // Find the family name of the first installed file so the UI can jump right to it
    if (!installed_paths.empty()) {
        FcConfig* cfg = FcInitLoadConfigAndFonts();
        if (cfg) {
            FcPattern* pat = FcPatternCreate();
            FcObjectSet* os = FcObjectSetBuild(FC_FAMILY, FC_FILE, nullptr);
            if (FcFontSet* fs_list = FcFontList(cfg, pat, os)) {
                for (int i = 0; i < fs_list->nfont; ++i) {
                    FcChar8* f_s = nullptr;
                    FcChar8* fam_s = nullptr;
                    if (FcPatternGetString(fs_list->fonts[i], FC_FILE, 0, &f_s) == FcResultMatch &&
                        FcPatternGetString(fs_list->fonts[i], FC_FAMILY, 0, &fam_s) == FcResultMatch &&
                        f_s && fam_s) {
                        if (installed_paths.front() == reinterpret_cast<const char*>(f_s)) {
                            res.primary_family = reinterpret_cast<const char*>(fam_s);
                            break;
                        }
                    }
                }
                FcFontSetDestroy(fs_list);
            }
            FcObjectSetDestroy(os);
            FcPatternDestroy(pat);
            FcConfigDestroy(cfg);
        }
    }

    res.ok = true;
    res.message = res.affected_count == 1
        ? i18n::tr("Installed {count} font file.", {{"count", std::to_string(res.affected_count)}})
        : i18n::tr("Installed {count} font files.", {{"count", std::to_string(res.affected_count)}});
    return res;
}

FontOpResult FontEngine::deleteFontFile(const std::string& file_path) {
    FontOpResult res;
    const std::string home = getHomePrefix();
    if (home.empty() || file_path.rfind(home, 0) != 0) {
        res.message = i18n::tr("System fonts are read-only and cannot be deleted.");
        return res;
    }

    std::error_code ec;
    if (!fs::exists(file_path, ec)) {
        res.message = i18n::tr("Font file no longer exists.");
        return res;
    }

    if (!fs::remove(file_path, ec) || ec) {
        res.message = i18n::tr("Could not remove font file (permission denied).");
        return res;
    }

    refreshFontCache();
    res.ok = true;
    res.affected_count = 1;
    res.message = i18n::tr("Font removed and cache updated.");
    return res;
}

} // namespace vfonts

