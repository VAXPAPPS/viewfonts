#pragma once
/// @file font_canvas.hpp
/// @brief 60fps Skia GPU typographic backdrop, metric specimen, multi-size waterfall,
///        glyph matrix, and vector toolbar icons for VAXP ViewFonts.

#include "enki/app/theme.hpp"
#include "enki/rendering/canvas.hpp"
#include "enki/rendering/color.hpp"
#include "enki/rendering/paint.hpp"
#include "enki/rendering/path.hpp"
#include "enki/widgets/detail/canvas_painter.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace vfonts::gfx {

using namespace enki;

inline Paint makeFill(Color c) {
    Paint p;
    p.setAntiAlias(true);
    p.setStyle(PaintStyle::Fill);
    p.setColor(c);
    return p;
}

inline Paint makeStroke(Color c, float w = 1.4f) {
    Paint p;
    p.setAntiAlias(true);
    p.setStyle(PaintStyle::Stroke);
    p.setStrokeWidth(w);
    p.setStrokeCap(StrokeCap::Round);
    p.setStrokeJoin(StrokeJoin::Round);
    p.setColor(c);
    return p;
}

// ── 1. Full-Window 60fps Ambient Typographic Backdrop ──

inline WidgetPtr liveTypographyBackdrop(const std::string& family, double t, const ThemeData& theme) {
    return detail::canvasPainter({
        .painter = [family, t, theme](Canvas& c, Size sz) {
            if (sz.width <= 4.0f || sz.height <= 4.0f) return;
            const bool dark = theme.is_dark;
            const Rect full{0.0f, 0.0f, sz.width, sz.height};

            // Vertical ambient tint fading cleanly to transparent at top for seamless CSD
            {
                Paint bg;
                bg.setAntiAlias(true);
                bg.setShader(Gradient::linear(
                    Point{sz.width * 0.5f, 0.0f}, Point{sz.width * 0.5f, sz.height},
                    {Colors::Transparent,
                     theme_colors::withAlpha(theme.accent, dark ? 0.14f : 0.08f),
                     theme_colors::withAlpha(theme.accent, dark ? 0.05f : 0.03f)},
                    {0.0f, 0.42f, 1.0f}));
                c.drawRect(full, bg);
            }

            // Breathing accent orb
            {
                float pulse = 1.0f + 0.07f * std::sin(static_cast<float>(t) * 1.1f);
                Point orb{sz.width * 0.82f + std::cos(static_cast<float>(t) * 0.4f) * 18.0f,
                          sz.height * 0.24f + std::sin(static_cast<float>(t) * 0.5f) * 12.0f};
                Paint glow;
                glow.setAntiAlias(true);
                glow.setShader(Gradient::radial(
                    orb, 190.0f * pulse,
                    {theme_colors::withAlpha(theme.accent, dark ? 0.16f : 0.11f), Colors::Transparent},
                    {0.0f, 1.0f}));
                c.drawCircle(orb, 190.0f * pulse, glow);
            }

            // Ultra-subtle floating typographic watermark in the active font
            const char* fam_ptr = family.empty() ? nullptr : family.c_str();
            const float drift_y = std::sin(static_cast<float>(t) * 0.75f) * 8.0f;
            const float drift_x = std::cos(static_cast<float>(t) * 0.55f) * 6.0f;
            const Color wm_col  = theme_colors::withAlpha(dark ? 0xFFFFFFFF : 0xFF0F172A, dark ? 0.035f : 0.04f);
            c.drawText("Aa", Point{sz.width - 230.0f + drift_x, 195.0f + drift_y},
                       makeFill(wm_col), 156.0f, fam_ptr, false);
        },
        .width  = StyleValue::percent(100.0f),
        .height = StyleValue::percent(100.0f),
    });
}

// ── 2. Hero Typographic Metric Specimen ("Aa" + Baseline / Cap-Height Guides) ──

inline WidgetPtr heroSpecimenBadge(const std::string& family, bool bold, double t, const ThemeData& theme) {
    return detail::canvasPainter({
        .painter = [family, bold, t, theme](Canvas& c, Size sz) {
            const bool dark = theme.is_dark;
            const char* fam = family.empty() ? nullptr : family.c_str();

            const float pad = 10.0f;
            const float base_y = sz.height * 0.74f;
            const float cap_y  = sz.height * 0.24f;
            const float x_y    = sz.height * 0.44f;

            // Typographic metric guide hairlines
            const Color guide = dark ? 0x1EFFFFFF : 0x18000000;
            c.drawLine(Point{pad, cap_y}, Point{sz.width - pad, cap_y}, makeStroke(guide, 1.0f));
            c.drawLine(Point{pad, x_y}, Point{sz.width - pad, x_y}, makeStroke(guide, 0.9f));

            // Animated accent baseline
            float glow_a = 0.45f + 0.25f * (0.5f + 0.5f * std::sin(static_cast<float>(t) * 2.0f));
            c.drawLine(Point{pad, base_y}, Point{sz.width - pad, base_y},
                       makeStroke(theme_colors::withAlpha(theme.accent, glow_a), 1.6f));

            // Giant "Aa" specimen centered on baseline
            const float fsize = std::min(sz.width * 0.58f, sz.height * 0.62f);
            float tw = c.measureText("Aa", fsize, fam, bold);
            float tx = (sz.width - tw) * 0.5f;
            c.drawText("Aa", Point{tx, base_y}, makeFill(theme.text), fsize, fam, bold);
        },
        .width  = StyleValue::point(108.0f),
        .height = StyleValue::point(92.0f),
    });
}

// ── 3. Multi-Size Specimen Waterfall Renderer ──

inline WidgetPtr fontWaterfallCanvas(const std::string& family, bool bold,
                                     const std::string& sample_text, float focus_size,
                                     const ThemeData& theme, bool rtl = false) {
    return detail::canvasPainter({
        .painter = [family, bold, sample_text, focus_size, theme, rtl](Canvas& c, Size sz) {
            if (sz.width <= 40.0f) return;
            const bool dark = theme.is_dark;
            const char* fam = family.empty() ? nullptr : family.c_str();
            const std::string text_str = sample_text.empty()
                                             ? "The quick brown fox jumps over the lazy dog 0123456789"
                                             : sample_text;

            const float sizes[5] = {13.0f, 17.0f, 22.0f, std::clamp(focus_size, 14.0f, 52.0f), 38.0f};
            const Color label_col = theme.disabled_text;
            const Color line_col  = dark ? 0x12FFFFFF : 0x10000000;

            float y = 18.0f;
            for (int i = 0; i < 5; ++i) {
                float fs = sizes[i];
                float row_h = fs * 1.45f + 10.0f;
                float baseline = y + fs;

                // Point size badge (right side in RTL, left side in LTR)
                char sz_buf[16];
                std::snprintf(sz_buf, sizeof(sz_buf), "%.0fpx", fs);
                Color badge_c = (i == 3) ? theme.accent : label_col;
                const float badge_x = rtl ? std::max(0.0f, sz.width - 38.0f) : 0.0f;
                c.drawText(sz_buf, Point{badge_x, baseline - 2.0f}, makeFill(badge_c), 11.0f, nullptr, i == 3);

                // Clip specimen text horizontally so long lines never overflow
                const float clip_x = rtl ? 0.0f : 46.0f;
                const float clip_w = std::max(10.0f, sz.width - 48.0f);
                c.save();
                c.clipRect(Rect{clip_x, y - 6.0f, clip_w, row_h + 6.0f}, true);
                if (rtl) {
                    const float tw = c.measureText(text_str, fs, fam, bold);
                    const float draw_x = (tw < clip_w - 4.0f) ? (clip_w - 2.0f - tw) : 0.0f;
                    c.drawText(text_str, Point{draw_x, baseline}, makeFill(theme.text), fs, fam, bold);
                } else {
                    c.drawText(text_str, Point{48.0f, baseline}, makeFill(theme.text), fs, fam, bold);
                }
                c.restore();

                if (i < 4) {
                    c.drawLine(Point{0.0f, y + row_h - 2.0f}, Point{sz.width, y + row_h - 2.0f},
                               makeStroke(line_col, 1.0f));
                }
                y += row_h + 6.0f;
            }
        },
        .width  = StyleValue::percent(100.0f),
        .height = StyleValue::point(250.0f),
    });
}

// ── 4. Character Set / Glyph Grid Matrix ──

inline WidgetPtr glyphMatrixCanvas(const std::string& family, bool bold, const ThemeData& theme) {
    return detail::canvasPainter({
        .painter = [family, bold, theme](Canvas& c, Size sz) {
            if (sz.width <= 60.0f) return;
            const bool dark = theme.is_dark;
            const char* fam = family.empty() ? nullptr : family.c_str();

            static const char* kGlyphs =
                "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
                "abcdefghijklmnopqrstuvwxyz"
                "0123456789&%$#@!?+-=*/";

            const int cols = std::max(8, static_cast<int>(sz.width / 42.0f));
            const float cell_w = sz.width / static_cast<float>(cols);
            const float cell_h = 40.0f;
            const Color cell_bg = dark ? 0x10FFFFFF : 0x0A000000;
            const Color cell_bd = dark ? 0x18FFFFFF : 0x12000000;

            const size_t total = std::char_traits<char>::length(kGlyphs);
            const int max_rows = std::max(1, static_cast<int>(sz.height / cell_h));

            for (size_t i = 0; i < total; ++i) {
                int r = static_cast<int>(i) / cols;
                int col = static_cast<int>(i) % cols;
                if (r >= max_rows) break;

                Rect box{col * cell_w + 3.0f, r * cell_h + 3.0f, cell_w - 6.0f, cell_h - 6.0f};
                c.drawRRect(box, BorderRadius::circular(8.0f), makeFill(cell_bg));
                c.drawRRect(box, BorderRadius::circular(8.0f), makeStroke(cell_bd, 0.8f));

                std::string g(1, kGlyphs[i]);
                Rect tb = c.measureTextBounds(g, 18.0f, fam, bold);
                float gx = box.x + box.width * 0.5f - (tb.x + tb.width * 0.5f);
                float gy = box.y + box.height * 0.5f - (tb.y + tb.height * 0.5f);
                c.drawText(g, Point{gx, gy}, makeFill(theme.text), 18.0f, fam, bold);
            }
        },
        .width  = StyleValue::percent(100.0f),
        .height = StyleValue::point(210.0f),
    });
}

// ── Vector Toolbar Glyphs ──

inline WidgetPtr sidebarGlyph(Color color, float size = 15.0f) {
    return detail::canvasPainter({
        .painter = [color](Canvas& c, Size sz) {
            Rect r{1.5f, 2.5f, sz.width - 3.0f, sz.height - 5.0f};
            c.drawRRect(r, BorderRadius::circular(2.5f), makeStroke(color, 1.35f));
            float sx = r.x + r.width * 0.36f;
            c.drawLine(Point{sx, r.y}, Point{sx, r.bottom()}, makeStroke(color, 1.35f));
        },
        .width = StyleValue::point(size), .height = StyleValue::point(size),
    });
}

inline WidgetPtr plusGlyph(Color color, float size = 13.0f) {
    return detail::canvasPainter({
        .painter = [color](Canvas& c, Size sz) {
            const float cx = sz.width * 0.5f, cy = sz.height * 0.5f, r = sz.width * 0.34f;
            Path p;
            p.moveTo(cx - r, cy); p.lineTo(cx + r, cy);
            p.moveTo(cx, cy - r); p.lineTo(cx, cy + r);
            c.drawPath(p, makeStroke(color, 1.5f));
        },
        .width = StyleValue::point(size), .height = StyleValue::point(size),
    });
}

inline WidgetPtr refreshGlyph(Color color, float size = 14.0f) {
    return detail::canvasPainter({
        .painter = [color](Canvas& c, Size sz) {
            Rect r{2.5f, 2.5f, sz.width - 5.0f, sz.height - 5.0f};
            c.drawArc(r, -60.0f, 285.0f, false, makeStroke(color, 1.35f));
            Path ah;
            ah.moveTo(sz.width * 0.72f, sz.height * 0.14f);
            ah.lineTo(sz.width * 0.76f, sz.height * 0.38f);
            ah.lineTo(sz.width * 0.52f, sz.height * 0.34f);
            c.drawPath(ah, makeStroke(color, 1.35f));
        },
        .width = StyleValue::point(size), .height = StyleValue::point(size),
    });
}

inline WidgetPtr trashGlyph(Color color, float size = 14.0f) {
    return detail::canvasPainter({
        .painter = [color](Canvas& c, Size sz) {
            Paint p = makeStroke(color, 1.3f);
            c.drawLine(Point{sz.width * 0.20f, sz.height * 0.28f}, Point{sz.width * 0.80f, sz.height * 0.28f}, p);
            c.drawLine(Point{sz.width * 0.38f, sz.height * 0.16f}, Point{sz.width * 0.62f, sz.height * 0.16f}, p);
            c.drawRRect(Rect{sz.width * 0.26f, sz.height * 0.28f, sz.width * 0.48f, sz.height * 0.56f},
                        BorderRadius::circular(2.0f), p);
            c.drawLine(Point{sz.width * 0.42f, sz.height * 0.42f}, Point{sz.width * 0.42f, sz.height * 0.72f}, p);
            c.drawLine(Point{sz.width * 0.58f, sz.height * 0.42f}, Point{sz.width * 0.58f, sz.height * 0.72f}, p);
        },
        .width = StyleValue::point(size), .height = StyleValue::point(size),
    });
}

inline WidgetPtr searchGlyph(Color color, float size = 14.0f) {
    return detail::canvasPainter({
        .painter = [color](Canvas& c, Size sz) {
            Paint p = makeStroke(color, 1.4f);
            c.drawCircle(Point{sz.width * 0.44f, sz.height * 0.44f}, sz.width * 0.28f, p);
            c.drawLine(Point{sz.width * 0.65f, sz.height * 0.65f}, Point{sz.width * 0.86f, sz.height * 0.86f}, p);
        },
        .width = StyleValue::point(size), .height = StyleValue::point(size),
    });
}

} // namespace vfonts::gfx

