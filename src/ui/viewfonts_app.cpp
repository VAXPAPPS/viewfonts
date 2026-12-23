/// @file viewfonts_app.cpp
/// @brief VAXP ViewFonts — 60fps Skia Typography Engine, Spring-Physics Floating Island Sidebar,
///        Live Specimen Waterfall, Glyph Matrix, Font Installer & Safe Uninstaller.

#include "ui/viewfonts_app.hpp"
#include "ui/font_canvas.hpp"
#include "core/font_engine.hpp"
#include "core/global_menu_exporter.hpp"
#include "core/i18n.hpp"
#include "core/native_file_dialog.hpp"

#include "enki/animation/ticker.hpp"
#include "enki/app/app.hpp"
#include "enki/app/theme.hpp"
#include "enki/platform/platform.hpp"
#include "enki/rendering/canvas.hpp"
#include "enki/rendering/color.hpp"
#include "enki/rendering/paint.hpp"
#include "enki/widgets/container.hpp"
#include "enki/widgets/flexbox.hpp"
#include "enki/widgets/gesture_detector.hpp"
#include "enki/widgets/scroll_view.hpp"
#include "enki/widgets/stack.hpp"
#include "enki/widgets/text.hpp"
#include "enki/widgets/tooltip.hpp"
#include "enki/widgets/window_frame.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace vfonts {

using namespace enki;

namespace {

std::string toLowerCopy(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

WidgetPtr makeDirText(std::string s, TextStyle st, TextDirection dir) {
    auto w = text(std::move(s), std::move(st));
    w->text_direction = dir;
    return w;
}

std::vector<WidgetPtr> maybeMirror(std::vector<WidgetPtr> items, bool rtl) {
    if (rtl) std::reverse(items.begin(), items.end());
    return items;
}

WidgetPtr makeEllipsisText(std::string str, TextStyle style,
                           TextAlign align = TextAlign::Start,
                           TextDirection dir = TextDirection::LTR) {
    auto t = std::make_shared<Text>(std::move(str), std::move(style));
    t->max_lines      = 1;
    t->overflow       = TextOverflow::Ellipsis;
    t->soft_wrap      = false;
    t->text_align     = align;
    t->text_direction = dir;
    return t;
}

TooltipOptions transparentTooltipStyle(const ThemeData& theme) {
    TooltipOptions opts;
    opts.background_color = Colors::Transparent;
    opts.border_color     = Colors::Transparent;
    opts.border_width     = 0.0f;
    opts.elevation        = 0.0f;
    opts.shadow_color     = Colors::Transparent;
    opts.arrow_size       = 0.0f;
    opts.text_color       = theme.text;
    opts.font_size        = 11.5f;
    return opts;
}

// ── 4-Axis GPU Spring Reveal RenderBox for Floating Island Font Sidebar ──

class RenderSidebarSpring : public RenderBox {
public:
    float progress_   = 1.0f;
    float full_width_ = 272.0f;
    bool  rtl_        = false;

    RenderSidebarSpring(float p, float fw, bool rtl) : progress_(p), full_width_(fw), rtl_(rtl) {
        applyWidth();
    }

    void update(float p, float fw, bool rtl) {
        if (std::abs(progress_ - p) > 1e-4f || std::abs(full_width_ - fw) > 0.1f || rtl_ != rtl) {
            progress_   = p;
            full_width_ = fw;
            rtl_        = rtl;
            applyWidth();
            markNeedsLayout();
            markNeedsPaint();
        }
    }

    bool hitTest(HitTestResult& result, Point localPoint) override {
        if (progress_ < 0.05f) return false;
        return RenderBox::hitTest(result, localPoint);
    }

    bool hitTestChildren(HitTestResult& result, Point localPoint) override {
        if (progress_ < 0.05f) return false;
        return RenderBox::hitTestChildren(result, localPoint);
    }

    void paint(PaintContext& ctx) override {
        if (progress_ <= 0.002f || size_.width <= 0.5f || size_.height <= 0.5f) return;

        const float p     = std::clamp(progress_, 0.0f, 1.08f);
        const float alpha = std::clamp(p * 1.15f, 0.0f, 1.0f);
        const float dx    = (rtl_ ? (1.0f - p) : (p - 1.0f)) * 32.0f;
        const float sc    = 0.93f + 0.07f * p;

        const Rect clip_rect{ctx.offset.x, ctx.offset.y, size_.width + 4.0f, size_.height};
        const float px = ctx.offset.x + full_width_ * 0.5f;
        const float py = ctx.offset.y + size_.height * 0.5f;

        auto& c = ctx.canvas;
        c.save();
        c.clipRect(clip_rect, true);
        if (alpha < 0.995f) c.saveLayerAlpha(alpha, &clip_rect);
        if (std::abs(dx) > 0.05f || std::abs(sc - 1.0f) > 0.001f) {
            c.translate(px + dx, py);
            c.scale(sc, sc);
            c.translate(-px, -py);
        }
        for (auto* child : children_) {
            if (child) {
                auto child_ctx = ctx.withOffset(child->offset());
                child->paint(child_ctx);
            }
        }
        if (alpha < 0.995f) c.restore();
        c.restore();
    }

private:
    void applyWidth() {
        FlexboxStyle st;
        st.width  = StyleValue::point(std::max(0.0f, full_width_ * std::clamp(progress_, 0.0f, 1.0f)));
        st.height = StyleValue::percent(100.0f);
        applyFlexboxStyle(anuNode(), st);
    }
};

class SidebarSpringWidget : public SingleChildRenderObjectWidget {
public:
    float progress;
    float full_width;
    bool  rtl;

    SidebarSpringWidget(float p, float fw, bool is_rtl, WidgetPtr child)
        : SingleChildRenderObjectWidget(Key::string("vfonts_sidebar_spring"), std::move(child)),
          progress(p), full_width(fw), rtl(is_rtl) {}

    [[nodiscard]] std::string_view typeName() const override { return "SidebarSpringWidget"; }
    [[nodiscard]] std::unique_ptr<RenderObject> createRenderObject(BuildContext&) override {
        return std::make_unique<RenderSidebarSpring>(progress, full_width, rtl);
    }
    void updateRenderObject(BuildContext&, RenderObject& ro) override {
        static_cast<RenderSidebarSpring&>(ro).update(progress, full_width, rtl);
    }
};

// ── Directional GPU Slide + Depth Scale + Fade Transition on Font Switch ──

class RenderFontTransition : public RenderBox {
public:
    float progress_  = 1.0f;
    float direction_ = 1.0f;

    RenderFontTransition(float p, float dir) : progress_(p), direction_(dir) {
        FlexboxStyle st;
        st.width  = StyleValue::percent(100.0f);
        st.height = StyleValue::percent(100.0f);
        applyFlexboxStyle(anuNode(), st);
    }

    void update(float p, float dir) {
        if (std::abs(progress_ - p) > 1e-4f || std::abs(direction_ - dir) > 0.01f) {
            progress_  = p;
            direction_ = dir;
            markNeedsPaint();
        }
    }

    void paint(PaintContext& ctx) override {
        if (size_.width <= 0.5f || size_.height <= 0.5f) return;
        const float p     = std::clamp(progress_, 0.0f, 1.0f);
        const float eased = 1.0f - std::pow(1.0f - p, 3.0f);
        const float alpha = std::clamp(0.18f + 0.82f * eased, 0.0f, 1.0f);
        const float dy    = (1.0f - eased) * 16.0f * direction_;
        const float sc    = 0.980f + 0.020f * eased;

        const Rect bounds{ctx.offset.x, ctx.offset.y, size_.width, size_.height};
        const float px = ctx.offset.x + size_.width * 0.5f;
        const float py = ctx.offset.y + size_.height * 0.35f;

        auto& c = ctx.canvas;
        c.save();
        if (alpha < 0.995f) c.saveLayerAlpha(alpha, &bounds);
        if (std::abs(dy) > 0.05f || std::abs(sc - 1.0f) > 0.0005f) {
            c.translate(px, py + dy);
            c.scale(sc, sc);
            c.translate(-px, -py);
        }
        for (auto* child : children_) {
            if (child) {
                auto child_ctx = ctx.withOffset(child->offset());
                child->paint(child_ctx);
            }
        }
        if (alpha < 0.995f) c.restore();
        c.restore();
    }
};

class FontTransitionWidget : public SingleChildRenderObjectWidget {
public:
    float progress;
    float direction;

    FontTransitionWidget(float p, float dir, WidgetPtr child)
        : SingleChildRenderObjectWidget(Key::string("vfonts_font_transition"), std::move(child)),
          progress(p), direction(dir) {}

    [[nodiscard]] std::string_view typeName() const override { return "FontTransitionWidget"; }
    [[nodiscard]] std::unique_ptr<RenderObject> createRenderObject(BuildContext&) override {
        return std::make_unique<RenderFontTransition>(progress, direction);
    }
    void updateRenderObject(BuildContext&, RenderObject& ro) override {
        static_cast<RenderFontTransition&>(ro).update(progress, direction);
    }
};

enum class InputFocus : uint8_t {
    None = 0,
    Search,
    PreviewText,
};

// ── Main ViewFonts Application State ──

class ViewFontsAppState : public State {
public:
    void initState() override {
        State::initState();
        last_tick_ = std::chrono::steady_clock::now();

        menu_exporter_.start(currentMenuState());

        locale_slot_ = I18n::onLocaleChanged().connect([this](const Locale&) {
            if (mounted()) {
                menu_exporter_.sync_state(currentMenuState());
                setState([] {});
            }
        });

        if (auto* plat = Platform::instance()) {
            text_slot_ = plat->onTextInput().connect([this](std::string_view utf8) {
                if (!mounted() || utf8.empty()) return;
                if (static_cast<unsigned char>(utf8[0]) < 0x20) return;

                if (input_focus_ == InputFocus::Search) {
                    setState([this, s = std::string(utf8)]() {
                        if (search_query_.size() < 48) {
                            search_query_ += s;
                            rebuildFilteredList();
                        }
                    });
                } else if (input_focus_ == InputFocus::PreviewText) {
                    setState([this, s = std::string(utf8)]() {
                        if (preview_text_.size() < 120) {
                            preview_text_ += s;
                        }
                    });
                }
            });

            key_slot_ = plat->onKeyDown().connect([this](int key, int mods) {
                if (!mounted()) return;
                const bool ctrl = (mods & 2) != 0 || (mods & 4) != 0;
                if (ctrl) {
                    char ch = static_cast<char>(std::tolower(static_cast<unsigned char>(key & 0xFF)));
                    if (ch == 'i') { triggerInstallDialog(); return; }
                    if (ch == 'r') { reloadFontsAsync(); return; }
                    if (ch == 'b') { toggleSidebar(); return; }
                    if (ch == 'f') { toggleSearch(); return; }
                    if (ch == 'q') {
                        if (App::instance()) App::instance()->quit();
                        return;
                    }
                }

                if (key == 0xff1b || key == 256) { // Escape
                    setState([this]() {
                        input_focus_    = InputFocus::None;
                        confirm_delete_ = false;
                        if (search_open_ && search_query_.empty()) search_open_ = false;
                    });
                    return;
                }

                if (key == 0xff08 || key == 0x08 || key == 259) { // Backspace
                    auto popUtf8 = [](std::string& str) {
                        while (!str.empty() && (static_cast<unsigned char>(str.back()) & 0xC0) == 0x80) {
                            str.pop_back();
                        }
                        if (!str.empty()) str.pop_back();
                    };
                    if (input_focus_ == InputFocus::Search && !search_query_.empty()) {
                        setState([this, &popUtf8]() {
                            popUtf8(search_query_);
                            rebuildFilteredList();
                        });
                    } else if (input_focus_ == InputFocus::PreviewText && !preview_text_.empty()) {
                        setState([this, &popUtf8]() { popUtf8(preview_text_); });
                    }
                }
            });
        }

        // If launched with font files on CLI, install them immediately, otherwise scan
        const auto* w = static_cast<const ViewFontsApp*>(widget());
        if (w && !w->initial_files.empty()) {
            installFilesAsync(w->initial_files);
        } else {
            reloadFontsAsync();
        }

        // 60fps Master Animation & Async Queue Heartbeat
        frame_cb_ = SchedulerBinding::instance().addFrameCallback([this]() {
            if (!mounted()) return;

            auto now = std::chrono::steady_clock::now();
            float dt = std::chrono::duration<float>(now - last_tick_).count();
            last_tick_ = now;
            dt = std::clamp(dt, 0.001f, 0.05f);

            // 1. 4-axis Floating Island Sidebar Spring (stiffness=340, damping=26.5)
            const float target = show_sidebar_ ? 1.0f : 0.0f;
            const float force  = (target - sidebar_pos_) * 340.0f - sidebar_vel_ * 26.5f;
            sidebar_vel_ += force * dt;
            sidebar_pos_ += sidebar_vel_ * dt;
            if (std::abs(target - sidebar_pos_) < 0.0008f && std::abs(sidebar_vel_) < 0.002f) {
                sidebar_pos_ = target;
                sidebar_vel_ = 0.0f;
            }

            // 2. Directional Font Switch Transition
            if (font_anim_p_ < 1.0f) {
                font_anim_p_ = std::min(1.0f, font_anim_p_ + dt * 4.2f);
            }

            // 3. Status Toast Countdown
            if (toast_timer_ > 0.0f) {
                toast_timer_ = std::max(0.0f, toast_timer_ - dt);
                if (toast_timer_ <= 0.0f) toast_msg_.clear();
            }

            // 4. Drain Async Font Engine Results
            bool got_fonts = false;
            std::vector<FontFamilyGroup> incoming_fonts;
            std::string jump_family;
            std::string incoming_toast;
            bool incoming_toast_err = false;
            {
                std::lock_guard<std::mutex> lk(async_mu_);
                if (pending_fonts_ready_) {
                    incoming_fonts.swap(pending_fonts_);
                    jump_family.swap(pending_jump_family_);
                    pending_fonts_ready_ = false;
                    got_fonts = true;
                }
                if (!pending_toast_.empty()) {
                    incoming_toast.swap(pending_toast_);
                    incoming_toast_err = pending_toast_err_;
                }
            }

            processMenuActions();

            setState([this, dt, got_fonts, &incoming_fonts, &jump_family, &incoming_toast, incoming_toast_err]() {
                anim_time_ += static_cast<double>(dt);
                if (!incoming_toast.empty()) {
                    toast_msg_   = std::move(incoming_toast);
                    toast_err_   = incoming_toast_err;
                    toast_timer_ = 4.5f;
                }
                if (got_fonts) {
                    is_busy_   = false;
                    all_fonts_ = std::move(incoming_fonts);
                    if (!jump_family.empty()) {
                        selected_family_name_ = jump_family;
                        selected_face_idx_    = 0;
                        font_anim_p_          = 0.0f;
                    }
                    rebuildFilteredList();
                }
            });
        });
    }

    void dispose() override {
        if (locale_slot_ != 0) {
            I18n::onLocaleChanged().disconnect(locale_slot_);
            locale_slot_ = 0;
        }
        if (frame_cb_ != 0) {
            SchedulerBinding::instance().removeFrameCallback(frame_cb_);
            frame_cb_ = 0;
        }
        if (auto* plat = Platform::instance()) {
            if (key_slot_ != 0)  plat->onKeyDown().disconnect(key_slot_);
            if (text_slot_ != 0) plat->onTextInput().disconnect(text_slot_);
        }
        menu_exporter_.stop();
        State::dispose();
    }

    WidgetPtr build(BuildContext&) override {
        return themeBuilder([this](BuildContext&, const ThemeData& theme) -> WidgetPtr {
            const bool dark = theme.is_dark;
            const bool rtl  = i18n::is_rtl();
            const TextDirection dir = i18n::text_direction();
            const FontFamilyGroup* active_fam = currentFamily();
            const std::string active_name = active_fam ? active_fam->family : "";

            // ── Transparent Sovereign CSD Header ──
            WidgetPtr nav_group = row({
                .align_items = Align::Center,
                .gap = 10.0f,
                .children = maybeMirror({
                    // Sidebar toggle button — intentionally NO tooltip
                    gestureDetector({
                        .child = container({
                            .color = show_sidebar_
                                         ? theme_colors::withAlpha(theme.accent, dark ? 0.22f : 0.14f)
                                         : (dark ? 0x16FFFFFF : 0x0E000000),
                            .border_radius = BorderRadius::circular(8.0f),
                            .align = Alignment::Center,
                            .width = 30_px,
                            .height = 28_px,
                            .child = gfx::sidebarGlyph(show_sidebar_ ? theme.accent : theme.text, 15.0f),
                        }),
                        .on_tap = [this]() { toggleSidebar(); },
                    }),
                    makeDirText(i18n::tr("ViewFonts"), {
                        .color = theme.text,
                        .font_size = 14.0f,
                        .font_weight = FontWeight::Bold,
                    }, dir),
                }, rtl),
            });

            WidgetPtr search_btn = gestureDetector({
                .child = tooltip(
                    container({
                        .color = search_open_
                                     ? theme_colors::withAlpha(theme.accent, 0.24f)
                                     : (dark ? 0x1AFFFFFF : 0x10000000),
                        .border_radius = BorderRadius::circular(14.0f),
                        .border = Border(search_open_
                                             ? theme_colors::withAlpha(theme.accent, 0.48f)
                                             : (dark ? 0x1FFFFFFF : 0x16000000),
                                         1.0f),
                        .align = Alignment::Center,
                        .width = 28_px,
                        .height = 28_px,
                        .child = gfx::searchGlyph(search_open_ ? theme.accent : theme.text, 13.5f),
                    }),
                    i18n::tr("Search Fonts (Ctrl+F)"),
                    transparentTooltipStyle(theme)),
                .on_tap = [this]() { toggleSearch(); },
            });

            WidgetPtr refresh_btn = gestureDetector({
                .child = tooltip(
                    container({
                        .color = dark ? 0x1AFFFFFF : 0x10000000,
                        .border_radius = BorderRadius::circular(14.0f),
                        .border = Border(dark ? 0x1FFFFFFF : 0x16000000, 1.0f),
                        .align = Alignment::Center,
                        .width = 28_px,
                        .height = 28_px,
                        .child = gfx::refreshGlyph(is_busy_ ? theme.accent : theme.text, 14.0f),
                    }),
                    i18n::tr("Refresh Fonts (Ctrl+R)"),
                    transparentTooltipStyle(theme)),
                .on_tap = [this]() { reloadFontsAsync(); },
            });

            WidgetPtr install_btn = gestureDetector({
                .child = tooltip(
                    container({
                        .color = theme.accent,
                        .border_radius = BorderRadius::circular(14.0f),
                        .align = Alignment::Center,
                        .height = 28_px,
                        .padding = StyleInsets::symmetric(0.0f, 12.0f),
                        .child = row({
                            .align_items = Align::Center,
                            .gap = 6.0f,
                            .children = maybeMirror({
                                gfx::plusGlyph(0xFFFFFFFF, 11.5f),
                                makeDirText(i18n::tr("Add Font"), {
                                    .color = 0xFFFFFFFF,
                                    .font_size = 12.0f,
                                    .font_weight = FontWeight::Bold,
                                }, dir),
                            }, rtl),
                        }),
                    }),
                    i18n::tr("Add Font Files (Ctrl+I)"),
                    transparentTooltipStyle(theme)),
                .on_tap = [this]() { triggerInstallDialog(); },
            });

            WidgetPtr actions_group = row({
                .align_items = Align::Center,
                .gap = 8.0f,
                .children = maybeMirror({search_btn, refresh_btn, install_btn}, rtl),
            });

            WidgetPtr leading  = rtl ? actions_group : nav_group;
            WidgetPtr trailing = rtl ? nav_group : actions_group;

            // ── Full-Window Ambient Typography Backdrop + Floating Island Split Body ──
            WidgetPtr sidebar_w = std::make_shared<SidebarSpringWidget>(
                sidebar_pos_, 272.0f, rtl, buildFontSidebar(theme, rtl, dir));

            WidgetPtr detail_scroll = scrollView({
                .child = container({
                    .width = StyleValue::percent(100.0f),
                    .padding = StyleInsets::only(8.0f, rtl ? 18.0f : 22.0f, 26.0f, rtl ? 22.0f : 18.0f),
                    .child = buildFontDetail(active_fam, theme, rtl, dir),
                }),
            });

            WidgetPtr detail_w = expanded({
                .child = std::make_shared<FontTransitionWidget>(font_anim_p_, font_anim_dir_, std::move(detail_scroll)),
            });

            WidgetPtr foreground = row({
                .width = StyleValue::percent(100.0f),
                .height = StyleValue::percent(100.0f),
                .children = maybeMirror({sidebar_w, detail_w}, rtl),
            });

            WidgetPtr body = Stack{
                .fit = StackFit::Expand,
                .width = StyleValue::percent(100.0f),
                .height = StyleValue::percent(100.0f),
                .children = {
                    gfx::liveTypographyBackdrop(active_name, anim_time_, theme),
                    positioned({
                        .child = foreground,
                        .top = 0_px,
                        .right = 0_px,
                        .bottom = 0_px,
                        .left = 0_px,
                    }),
                },
            };

            return windowFrame({
                .window = App::instance() ? &App::instance()->window() : nullptr,
                .content = body,
                .titlebar_leading = leading,
                .titlebar_trailing = trailing,
                .title = i18n::tr("ViewFonts"),
                .border_color = dark ? 0x26FFFFFFu : 0x20000000u,
                .background_color = theme.background,
                .titlebar_background_color = Colors::Transparent,
                .titlebar_inactive_background_color = Colors::Transparent,
                .titlebar_height = 46.0f,
                .titlebar_style = TitleBarStyle::Sovereign,
            });
        });
    }

private:
    // ── Floating Island Font Library Sidebar ──

    WidgetPtr buildFontSidebar(const ThemeData& theme, bool rtl, TextDirection dir) {
        const bool dark = theme.is_dark;
        const Color island_bg = dark ? 0x56101520 : 0xBCFFFFFF;
        const Color island_bd = dark ? 0x1EFFFFFF : 0x1A000000;

        auto makeFilterPill = [&](std::string label, int mode) -> WidgetPtr {
            const bool active = (filter_mode_ == mode);
            return gestureDetector({
                .child = container({
                    .color = active
                                 ? theme_colors::withAlpha(theme.accent, dark ? 0.28f : 0.16f)
                                 : (dark ? 0x12FFFFFF : 0x0A000000),
                    .border_radius = BorderRadius::circular(8.0f),
                    .border = Border(active ? theme_colors::withAlpha(theme.accent, 0.45f) : Colors::Transparent, 1.0f),
                    .padding = StyleInsets::symmetric(4.0f, 8.0f),
                    .child = makeDirText(std::move(label), {
                        .color = active ? theme.accent : theme.disabled_text,
                        .font_size = 11.0f,
                        .font_weight = active ? FontWeight::Bold : FontWeight::Medium,
                    }, dir),
                }),
                .on_tap = [this, mode]() { setFilterMode(mode); },
            });
        };

        WidgetPtr filters_row = row({
            .gap = 5.0f,
            .width = StyleValue::percent(100.0f),
            .children = maybeMirror({
                makeFilterPill(i18n::tr("All"), 0),
                makeFilterPill(i18n::tr("User"), 1),
                makeFilterPill(i18n::tr("Mono"), 2),
                makeFilterPill(i18n::tr("AR"), 3),
            }, rtl),
        });

        std::vector<WidgetPtr> top_block;
        top_block.push_back(row({
            .justify_content = Justify::SpaceBetween,
            .align_items = Align::Center,
            .width = StyleValue::percent(100.0f),
            .children = maybeMirror({
                makeDirText(i18n::tr("FONTS"), {
                    .color = theme.disabled_text,
                    .font_size = 10.5f,
                    .font_weight = FontWeight::Bold,
                }, dir),
                text(std::to_string(filtered_indices_.size()) + " / " + std::to_string(all_fonts_.size()), {
                    .color = theme.disabled_text,
                    .font_size = 10.5f,
                    .font_weight = FontWeight::Bold,
                }),
            }, rtl),
        }));
        top_block.push_back(filters_row);

        if (search_open_) {
            const bool focused = (input_focus_ == InputFocus::Search);
            const bool blink   = focused && (std::fmod(anim_time_, 1.0) < 0.55);
            std::string q_disp = search_query_.empty()
                                     ? (focused ? "|" : i18n::tr("Filter families..."))
                                     : (search_query_ + (blink ? "|" : ""));
            top_block.push_back(gestureDetector({
                .child = container({
                    .color = dark ? 0x26000000 : 0x0E000000,
                    .border_radius = BorderRadius::circular(9.0f),
                    .border = Border(focused ? theme.accent : (dark ? 0x1EFFFFFF : 0x18000000), 1.0f),
                    .width = StyleValue::percent(100.0f),
                    .padding = StyleInsets::symmetric(6.0f, 10.0f),
                    .child = makeEllipsisText(q_disp, {
                        .color = search_query_.empty() ? theme.disabled_text : theme.text,
                        .font_size = 12.0f,
                    }, rtl ? TextAlign::End : TextAlign::Start, dir),
                }),
                .on_tap = [this]() {
                    setState([this]() { input_focus_ = InputFocus::Search; });
                },
            }));
        }

        // Build visible list items (capped nicely at 300 for smooth 60fps scrolling)
        std::vector<WidgetPtr> list_items;
        const size_t max_show = std::min<size_t>(filtered_indices_.size(), 300);
        list_items.reserve(max_show);

        for (size_t pos = 0; pos < max_show; ++pos) {
            const size_t fam_idx = filtered_indices_[pos];
            const auto& fam = all_fonts_[fam_idx];
            const bool active = (fam.family == selected_family_name_);

            const Color row_bg = active
                                     ? theme_colors::withAlpha(theme.accent, dark ? 0.22f : 0.14f)
                                     : Colors::Transparent;
            const Color row_bd = active
                                     ? theme_colors::withAlpha(theme.accent, dark ? 0.42f : 0.28f)
                                     : Colors::Transparent;

            std::string sub = fam.faces.size() == 1
                ? i18n::tr("{count} style", {{"count", std::to_string(fam.faces.size())}})
                : i18n::tr("{count} styles", {{"count", std::to_string(fam.faces.size())}});
            if (fam.has_user_face) sub += " • " + i18n::tr("User");

            list_items.push_back(gestureDetector({
                .child = container({
                    .color = row_bg,
                    .border_radius = BorderRadius::circular(10.0f),
                    .border = Border(row_bd, 1.0f),
                    .width = StyleValue::percent(100.0f),
                    .padding = StyleInsets::only(7.0f, rtl ? 6.0f : 10.0f, 7.0f, rtl ? 10.0f : 6.0f),
                    .child = row({
                        .align_items = Align::Center,
                        .gap = 8.0f,
                        .children = maybeMirror({
                            container({
                                .color = active ? theme.accent : Colors::Transparent,
                                .border_radius = BorderRadius::circular(2.0f),
                                .width = 3_px,
                                .height = 26_px,
                            }),
                            expanded({
                                .child = column({
                                    .gap = 1.0f,
                                    .children = {
                                        makeEllipsisText(fam.family, {
                                            .color = theme.text,
                                            .font_size = 13.5f,
                                            .font_weight = active ? FontWeight::Bold : FontWeight::Normal,
                                            .font_family = fam.family,
                                        }, rtl ? TextAlign::End : TextAlign::Start, TextDirection::LTR),
                                        makeEllipsisText(sub, {
                                            .color = fam.has_user_face ? theme.accent : theme.disabled_text,
                                            .font_size = 10.5f,
                                        }, rtl ? TextAlign::End : TextAlign::Start, dir),
                                    },
                                }),
                            }),
                        }, rtl),
                    }),
                }),
                .on_tap = [this, pos, fam_idx]() { selectFontAt(pos, fam_idx); },
            }));
        }

        if (list_items.empty()) {
            list_items.push_back(container({
                .align = Alignment::Center,
                .width = StyleValue::percent(100.0f),
                .padding = StyleInsets::symmetric(28.0f, 10.0f),
                .child = makeDirText(is_busy_ ? i18n::tr("Scanning fonts...") : i18n::tr("No matching fonts"), {
                    .color = theme.disabled_text,
                    .font_size = 12.5f,
                }, dir),
            }));
        }

        WidgetPtr list_scroll = expanded({
            .child = scrollView({
                .child = column({
                    .gap = 3.0f,
                    .width = StyleValue::percent(100.0f),
                    .children = std::move(list_items),
                }),
            }),
        });

        top_block.push_back(list_scroll);

        return container({
            .width = StyleValue::point(272.0f),
            .height = StyleValue::percent(100.0f),
            .padding = StyleInsets::only(4.0f, rtl ? 10.0f : 4.0f, 12.0f, rtl ? 4.0f : 10.0f),
            .child = container({
                .color = island_bg,
                .border_radius = BorderRadius::circular(16.0f),
                .border = Border(island_bd, 1.0f),
                .clip_content = true,
                .width = StyleValue::percent(100.0f),
                .height = StyleValue::percent(100.0f),
                .padding = StyleInsets::only(12.0f, 10.0f, 10.0f, 10.0f),
                .child = column({
                    .gap = 9.0f,
                    .width = StyleValue::percent(100.0f),
                    .height = StyleValue::percent(100.0f),
                    .children = std::move(top_block),
                }),
            }),
        });
    }

    // ── Detail Typography Inspector ──

    WidgetPtr buildFontDetail(const FontFamilyGroup* fam, const ThemeData& theme, bool rtl, TextDirection dir) {
        const bool dark = theme.is_dark;
        const Color card_bg = dark ? 0x56101520 : 0xBEFFFFFF;
        const Color card_bd = dark ? 0x1EFFFFFF : 0x18000000;

        std::vector<WidgetPtr> sections;

        // 0. Toast notification banner (install / delete feedback)
        if (!toast_msg_.empty()) {
            const Color banner_c = toast_err_ ? 0xFFEF4444u : theme.accent;
            sections.push_back(container({
                .color = theme_colors::withAlpha(banner_c, dark ? 0.24f : 0.14f),
                .border_radius = BorderRadius::circular(12.0f),
                .border = Border(theme_colors::withAlpha(banner_c, 0.50f), 1.0f),
                .width = StyleValue::percent(100.0f),
                .padding = StyleInsets::symmetric(10.0f, 14.0f),
                .child = makeDirText(toast_msg_, {
                    .color = theme.text,
                    .font_size = 12.5f,
                    .font_weight = FontWeight::Medium,
                }, dir),
            }));
        }

        if (!fam || fam->faces.empty()) {
            sections.push_back(container({
                .color = card_bg,
                .border_radius = BorderRadius::circular(18.0f),
                .border = Border(card_bd, 1.0f),
                .align = Alignment::Center,
                .width = StyleValue::percent(100.0f),
                .height = 240_px,
                .child = column({
                    .align_items = Align::Center,
                    .gap = 8.0f,
                    .children = {
                        makeDirText(is_busy_ ? i18n::tr("Scanning System Fonts...") : i18n::tr("Select a Font Family"), {
                            .color = theme.text,
                            .font_size = 18.0f,
                            .font_weight = FontWeight::Bold,
                        }, dir),
                        makeDirText(i18n::tr("Click Add Font in the top-right to install new .ttf, .otf, or .woff2 fonts."), {
                            .color = theme.disabled_text,
                            .font_size = 12.5f,
                        }, dir),
                    },
                }),
            }));
            return column({
                .gap = 14.0f,
                .width = StyleValue::percent(100.0f),
                .children = std::move(sections),
            });
        }

        const size_t fidx = std::min(selected_face_idx_, fam->faces.size() - 1);
        const FontStyleFace& face = fam->faces[fidx];
        const bool is_bold = (face.weight >= 180);

        // 1. Hero Card (Family title, badges, style switcher, Delete button, and Aa metric badge)
        std::vector<WidgetPtr> badges;
        auto makeBadge = [&](std::string lbl, Color col) -> WidgetPtr {
            return container({
                .color = theme_colors::withAlpha(col, dark ? 0.22f : 0.14f),
                .border_radius = BorderRadius::circular(8.0f),
                .padding = StyleInsets::symmetric(3.0f, 8.0f),
                .child = makeDirText(std::move(lbl), {
                    .color = col,
                    .font_size = 10.5f,
                    .font_weight = FontWeight::Bold,
                }, dir),
            });
        };
        badges.push_back(makeBadge(face.is_user_installed ? i18n::tr("User Installed") : i18n::tr("System Font"),
                                   face.is_user_installed ? theme.accent : theme.disabled_text));
        badges.push_back(makeBadge(face.format, theme.disabled_text));
        if (fam->is_monospace) badges.push_back(makeBadge(i18n::tr("Monospace"), 0xFF38BDF8));
        if (fam->has_arabic)   badges.push_back(makeBadge(i18n::tr("Arabic"), 0xFF22C55E));

        // Style face selector pills
        std::vector<WidgetPtr> style_pills;
        for (size_t i = 0; i < fam->faces.size(); ++i) {
            const bool active = (i == fidx);
            style_pills.push_back(gestureDetector({
                .child = container({
                    .color = active
                                 ? theme_colors::withAlpha(theme.accent, dark ? 0.28f : 0.16f)
                                 : (dark ? 0x14FFFFFF : 0x0C000000),
                    .border_radius = BorderRadius::circular(9.0f),
                    .border = Border(active ? theme_colors::withAlpha(theme.accent, 0.50f) : Colors::Transparent, 1.0f),
                    .padding = StyleInsets::symmetric(5.0f, 10.0f),
                    .child = text(fam->faces[i].style, {
                        .color = active ? theme.accent : theme.text,
                        .font_size = 11.5f,
                        .font_weight = active ? FontWeight::Bold : FontWeight::Normal,
                    }),
                }),
                .on_tap = [this, i]() {
                    setState([this, i]() {
                        selected_face_idx_ = i;
                        confirm_delete_    = false;
                    });
                },
            }));
        }

        // Delete action row for user fonts
        WidgetPtr action_bar;
        if (face.is_user_installed) {
            if (confirm_delete_) {
                action_bar = row({
                    .align_items = Align::Center,
                    .gap = 8.0f,
                    .children = maybeMirror({
                        makeDirText(i18n::tr("Remove this font file permanently?"), {
                            .color = 0xFFEF4444,
                            .font_size = 12.0f,
                            .font_weight = FontWeight::Medium,
                        }, dir),
                        gestureDetector({
                            .child = container({
                                .color = 0xFFEF4444,
                                .border_radius = BorderRadius::circular(8.0f),
                                .padding = StyleInsets::symmetric(5.0f, 11.0f),
                                .child = makeDirText(i18n::tr("Confirm Delete"), {
                                    .color = 0xFFFFFFFF,
                                    .font_size = 11.5f,
                                    .font_weight = FontWeight::Bold,
                                }, dir),
                            }),
                            .on_tap = [this, path = face.file_path]() { deleteFontAsync(path); },
                        }),
                        gestureDetector({
                            .child = container({
                                .color = dark ? 0x1AFFFFFF : 0x10000000,
                                .border_radius = BorderRadius::circular(8.0f),
                                .padding = StyleInsets::symmetric(5.0f, 10.0f),
                                .child = makeDirText(i18n::tr("Cancel"), {
                                    .color = theme.text,
                                    .font_size = 11.5f,
                                }, dir),
                            }),
                            .on_tap = [this]() { setState([this]() { confirm_delete_ = false; }); },
                        }),
                    }, rtl),
                });
            } else {
                action_bar = row({
                    .align_items = Align::Center,
                    .gap = 8.0f,
                    .children = maybeMirror({
                        gestureDetector({
                            .child = container({
                                .color = theme_colors::withAlpha(0xFFEF4444, dark ? 0.20f : 0.12f),
                                .border_radius = BorderRadius::circular(9.0f),
                                .border = Border(theme_colors::withAlpha(0xFFEF4444, 0.40f), 1.0f),
                                .padding = StyleInsets::symmetric(5.0f, 11.0f),
                                .child = row({
                                    .align_items = Align::Center,
                                    .gap = 6.0f,
                                    .children = maybeMirror({
                                        gfx::trashGlyph(0xFFEF4444, 13.0f),
                                        makeDirText(i18n::tr("Delete Font"), {
                                            .color = 0xFFEF4444,
                                            .font_size = 11.5f,
                                            .font_weight = FontWeight::Bold,
                                        }, dir),
                                    }, rtl),
                                }),
                            }),
                            .on_tap = [this]() { setState([this]() { confirm_delete_ = true; }); },
                        }),
                    }, rtl),
                });
            }
        } else {
            action_bar = makeDirText(i18n::tr("Protected system font (read-only)"), {
                .color = theme.disabled_text,
                .font_size = 11.5f,
            }, dir);
        }

        sections.push_back(container({
            .color = card_bg,
            .border_radius = BorderRadius::circular(18.0f),
            .border = Border(card_bd, 1.0f),
            .width = StyleValue::percent(100.0f),
            .padding = StyleInsets::symmetric(18.0f, 22.0f),
            .child = column({
                .gap = 12.0f,
                .width = StyleValue::percent(100.0f),
                .children = {
                    row({
                        .justify_content = Justify::SpaceBetween,
                        .align_items = Align::Center,
                        .width = StyleValue::percent(100.0f),
                        .children = maybeMirror({
                            expanded({
                                .child = column({
                                    .gap = 6.0f,
                                    .children = {
                                        makeEllipsisText(fam->family, {
                                            .color = theme.text,
                                            .font_size = 28.0f,
                                            .font_weight = is_bold ? FontWeight::Bold : FontWeight::Normal,
                                            .font_family = fam->family,
                                        }, rtl ? TextAlign::End : TextAlign::Start, TextDirection::LTR),
                                        wrap({
                                            .gap = 6.0f,
                                            .width = StyleValue::percent(100.0f),
                                            .children = maybeMirror(std::move(badges), rtl),
                                        }),
                                    },
                                }),
                            }),
                            gfx::heroSpecimenBadge(fam->family, is_bold, anim_time_, theme),
                        }, rtl),
                    }),
                    wrap({
                        .gap = 6.0f,
                        .width = StyleValue::percent(100.0f),
                        .children = maybeMirror(std::move(style_pills), rtl),
                    }),
                    action_bar,
                },
            }),
        }));

        // 2. Live Custom Specimen & Multi-Size Waterfall Card
        auto makePresetBtn = [&](std::string lbl, const char* sample) -> WidgetPtr {
            return gestureDetector({
                .child = container({
                    .color = dark ? 0x16FFFFFF : 0x0C000000,
                    .border_radius = BorderRadius::circular(8.0f),
                    .padding = StyleInsets::symmetric(4.0f, 9.0f),
                    .child = makeDirText(std::move(lbl), {
                        .color = theme.text,
                        .font_size = 11.0f,
                        .font_weight = FontWeight::Medium,
                    }, dir),
                }),
                .on_tap = [this, s = std::string(sample)]() {
                    setState([this, s]() { preview_text_ = s; });
                },
            });
        };

        const bool editing_prev = (input_focus_ == InputFocus::PreviewText);
        const bool blink_prev   = editing_prev && (std::fmod(anim_time_, 1.0) < 0.55);
        std::string prev_disp   = preview_text_.empty()
                                      ? (editing_prev ? "|" : i18n::tr("Click here to type custom preview text..."))
                                      : (preview_text_ + (blink_prev ? "|" : ""));

        char sz_lbl[16];
        std::snprintf(sz_lbl, sizeof(sz_lbl), "%.0fpx", preview_size_);

        sections.push_back(container({
            .color = card_bg,
            .border_radius = BorderRadius::circular(16.0f),
            .border = Border(card_bd, 1.0f),
            .width = StyleValue::percent(100.0f),
            .padding = StyleInsets::symmetric(16.0f, 20.0f),
            .child = column({
                .gap = 12.0f,
                .width = StyleValue::percent(100.0f),
                .children = {
                    row({
                        .justify_content = Justify::SpaceBetween,
                        .align_items = Align::Center,
                        .width = StyleValue::percent(100.0f),
                        .children = maybeMirror({
                            makeDirText(i18n::tr("LIVE SPECIMEN WATERFALL"), {
                                .color = theme.disabled_text,
                                .font_size = 10.5f,
                                .font_weight = FontWeight::Bold,
                            }, dir),
                            row({
                                .align_items = Align::Center,
                                .gap = 6.0f,
                                .children = maybeMirror({
                                    makePresetBtn(i18n::tr("Pangram"), "The quick brown fox jumps over the lazy dog 0123456789"),
                                    makePresetBtn(i18n::tr("Arabic"), "أبجد هوز حطي كلمن سعفص قرشت ثخذ ضظغ ٠١٢٣٤٥٦٧٨٩"),
                                    makePresetBtn(i18n::tr("Code"), "const auto fn = [&](int x) -> bool { return x != 0; };"),
                                    gestureDetector({
                                        .child = container({
                                            .color = dark ? 0x1AFFFFFF : 0x10000000,
                                            .border_radius = BorderRadius::circular(7.0f),
                                            .align = Alignment::Center,
                                            .width = 24_px,
                                            .height = 22_px,
                                            .child = text("−", {.color = theme.text, .font_size = 13.0f, .font_weight = FontWeight::Bold}),
                                        }),
                                        .on_tap = [this]() {
                                            setState([this]() { preview_size_ = std::max(14.0f, preview_size_ - 2.0f); });
                                        },
                                    }),
                                    text(sz_lbl, {.color = theme.accent, .font_size = 11.5f, .font_weight = FontWeight::Bold}),
                                    gestureDetector({
                                        .child = container({
                                            .color = dark ? 0x1AFFFFFF : 0x10000000,
                                            .border_radius = BorderRadius::circular(7.0f),
                                            .align = Alignment::Center,
                                            .width = 24_px,
                                            .height = 22_px,
                                            .child = text("+", {.color = theme.text, .font_size = 13.0f, .font_weight = FontWeight::Bold}),
                                        }),
                                        .on_tap = [this]() {
                                            setState([this]() { preview_size_ = std::min(52.0f, preview_size_ + 2.0f); });
                                        },
                                    }),
                                }, rtl),
                            }),
                        }, rtl),
                    }),
                    gestureDetector({
                        .child = container({
                            .color = dark ? 0x24000000 : 0x0C000000,
                            .border_radius = BorderRadius::circular(10.0f),
                            .border = Border(editing_prev ? theme.accent : (dark ? 0x1AFFFFFF : 0x14000000), 1.0f),
                            .width = StyleValue::percent(100.0f),
                            .padding = StyleInsets::symmetric(8.0f, 12.0f),
                            .child = makeEllipsisText(prev_disp, {
                                .color = preview_text_.empty() ? theme.disabled_text : theme.text,
                                .font_size = 13.0f,
                            }, rtl ? TextAlign::End : TextAlign::Start, dir),
                        }),
                        .on_tap = [this]() {
                            setState([this]() { input_focus_ = InputFocus::PreviewText; });
                        },
                    }),
                    gfx::fontWaterfallCanvas(fam->family, is_bold, preview_text_, preview_size_, theme, rtl),
                },
            }),
        }));

        // 3. Glyph Character Matrix Card
        sections.push_back(container({
            .color = card_bg,
            .border_radius = BorderRadius::circular(16.0f),
            .border = Border(card_bd, 1.0f),
            .width = StyleValue::percent(100.0f),
            .padding = StyleInsets::symmetric(16.0f, 20.0f),
            .child = column({
                .gap = 10.0f,
                .width = StyleValue::percent(100.0f),
                .children = {
                    makeDirText(i18n::tr("GLYPH MATRIX"), {
                        .color = theme.disabled_text,
                        .font_size = 10.5f,
                        .font_weight = FontWeight::Bold,
                    }, dir),
                    gfx::glyphMatrixCanvas(fam->family, is_bold, theme),
                },
            }),
        }));

        // 4. Metadata Bento Card
        auto metaRow = [&](std::string k, const std::string& v, TextDirection val_dir = TextDirection::LTR) -> WidgetPtr {
            return row({
                .justify_content = Justify::SpaceBetween,
                .align_items = Align::Center,
                .gap = 16.0f,
                .width = StyleValue::percent(100.0f),
                .children = maybeMirror({
                    makeDirText(std::move(k), {.color = theme.disabled_text, .font_size = 12.0f}, dir),
                    expanded({
                        .child = makeEllipsisText(v, {
                            .color = theme.text,
                            .font_size = 12.0f,
                            .font_weight = FontWeight::Medium,
                        }, rtl ? TextAlign::Start : TextAlign::End, val_dir),
                    }),
                }, rtl),
            });
        };

        sections.push_back(container({
            .color = card_bg,
            .border_radius = BorderRadius::circular(16.0f),
            .border = Border(card_bd, 1.0f),
            .width = StyleValue::percent(100.0f),
            .padding = StyleInsets::symmetric(16.0f, 20.0f),
            .child = column({
                .gap = 8.0f,
                .width = StyleValue::percent(100.0f),
                .children = {
                    makeDirText(i18n::tr("FONT DETAILS"), {
                        .color = theme.disabled_text,
                        .font_size = 10.5f,
                        .font_weight = FontWeight::Bold,
                    }, dir),
                    metaRow(i18n::tr("Style & Weight"), face.style + " (" + FontEngine::weightLabel(face.weight) + ")", dir),
                    metaRow(i18n::tr("Format"), face.format, TextDirection::LTR),
                    metaRow(i18n::tr("File Size"), FontEngine::formatFileSize(face.file_size_bytes), TextDirection::LTR),
                    metaRow(i18n::tr("Location"), face.file_path, TextDirection::LTR),
                },
            }),
        }));

        return column({
            .gap = 14.0f,
            .width = StyleValue::percent(100.0f),
            .children = std::move(sections),
        });
    }

    // ── State & Async Operations ──

    const FontFamilyGroup* currentFamily() const {
        if (selected_family_name_.empty()) return nullptr;
        for (const auto& f : all_fonts_) {
            if (f.family == selected_family_name_) return &f;
        }
        return nullptr;
    }

    GlobalMenuState currentMenuState() const {
        GlobalMenuState s;
        s.show_sidebar = show_sidebar_;
        s.filter_mode  = filter_mode_;
        s.theme_mode   = theme_mode_;
        s.locale_tag   = i18n::current_tag();
        return s;
    }

    void rebuildFilteredList() {
        filtered_indices_.clear();
        const std::string q = toLowerCopy(search_query_);
        for (size_t i = 0; i < all_fonts_.size(); ++i) {
            const auto& f = all_fonts_[i];
            if (filter_mode_ == 1 && !f.has_user_face) continue;
            if (filter_mode_ == 2 && !f.is_monospace)  continue;
            if (filter_mode_ == 3 && !f.has_arabic)    continue;
            if (!q.empty() && toLowerCopy(f.family).find(q) == std::string::npos) continue;
            filtered_indices_.push_back(i);
        }

        // Ensure valid selection
        bool found = false;
        for (size_t idx : filtered_indices_) {
            if (all_fonts_[idx].family == selected_family_name_) {
                found = true;
                break;
            }
        }
        if (!found) {
            if (!filtered_indices_.empty()) {
                selected_family_name_ = all_fonts_[filtered_indices_.front()].family;
                selected_face_idx_    = 0;
            } else {
                selected_family_name_.clear();
                selected_face_idx_ = 0;
            }
        }
    }

    void toggleSidebar() {
        setState([this]() { show_sidebar_ = !show_sidebar_; });
        menu_exporter_.sync_state(currentMenuState());
    }

    void toggleSearch() {
        setState([this]() {
            search_open_ = !search_open_;
            if (search_open_) {
                show_sidebar_ = true;
                input_focus_  = InputFocus::Search;
            } else {
                search_query_.clear();
                if (input_focus_ == InputFocus::Search) input_focus_ = InputFocus::None;
                rebuildFilteredList();
            }
        });
    }

    void setFilterMode(int mode) {
        setState([this, mode]() {
            filter_mode_    = mode;
            confirm_delete_ = false;
            rebuildFilteredList();
        });
        menu_exporter_.sync_state(currentMenuState());
    }

    void selectFontAt(size_t filtered_pos, size_t fam_idx) {
        if (fam_idx >= all_fonts_.size()) return;
        const std::string& name = all_fonts_[fam_idx].family;
        if (name == selected_family_name_) return;
        setState([this, filtered_pos, name]() {
            font_anim_dir_        = (filtered_pos >= last_filtered_pos_) ? 1.0f : -1.0f;
            last_filtered_pos_    = filtered_pos;
            selected_family_name_ = name;
            selected_face_idx_    = 0;
            confirm_delete_       = false;
            font_anim_p_          = 0.0f;
        });
    }

    void reloadFontsAsync(std::string jump_family = "") {
        setState([this]() { is_busy_ = true; });
        std::thread([this, jf = std::move(jump_family)]() {
            auto list = FontEngine::listInstalledFonts();
            std::lock_guard<std::mutex> lk(async_mu_);
            pending_fonts_       = std::move(list);
            pending_jump_family_ = jf;
            pending_fonts_ready_ = true;
        }).detach();
    }

    void triggerInstallDialog() {
        openFontFilesDialog([this](std::vector<std::string> files) {
            if (!files.empty()) {
                installFilesAsync(std::move(files));
            }
        });
    }

    void installFilesAsync(std::vector<std::string> files) {
        setState([this]() { is_busy_ = true; });
        std::thread([this, files = std::move(files)]() {
            FontOpResult op = FontEngine::installFontFiles(files);
            auto list = FontEngine::listInstalledFonts();
            std::lock_guard<std::mutex> lk(async_mu_);
            pending_toast_       = op.message;
            pending_toast_err_   = !op.ok;
            pending_fonts_       = std::move(list);
            pending_jump_family_ = op.primary_family;
            pending_fonts_ready_ = true;
        }).detach();
    }

    void deleteFontAsync(const std::string& file_path) {
        setState([this]() {
            is_busy_        = true;
            confirm_delete_ = false;
        });
        std::thread([this, file_path]() {
            FontOpResult op = FontEngine::deleteFontFile(file_path);
            auto list = FontEngine::listInstalledFonts();
            std::lock_guard<std::mutex> lk(async_mu_);
            pending_toast_       = op.message;
            pending_toast_err_   = !op.ok;
            pending_fonts_       = std::move(list);
            pending_jump_family_.clear();
            pending_fonts_ready_ = true;
        }).detach();
    }

    void processMenuActions() {
        auto actions = menu_exporter_.take_pending_actions();
        for (auto act : actions) {
            switch (act) {
                case GlobalMenuAction::InstallFont:   triggerInstallDialog(); break;
                case GlobalMenuAction::RefreshFonts:  reloadFontsAsync(); break;
                case GlobalMenuAction::QuitApp:
                    if (App::instance()) App::instance()->quit();
                    break;
                case GlobalMenuAction::ToggleSidebar: toggleSidebar(); break;
                case GlobalMenuAction::FilterAll:     setFilterMode(0); break;
                case GlobalMenuAction::FilterUser:    setFilterMode(1); break;
                case GlobalMenuAction::FilterMono:    setFilterMode(2); break;
                case GlobalMenuAction::FilterArabic:  setFilterMode(3); break;
                case GlobalMenuAction::ThemeSystem:
                    theme_mode_ = 0;
                    ThemeManager::setMode(ThemeMode::System);
                    menu_exporter_.sync_state(currentMenuState());
                    break;
                case GlobalMenuAction::ThemeLight:
                    theme_mode_ = 1;
                    ThemeManager::setMode(ThemeMode::Light);
                    menu_exporter_.sync_state(currentMenuState());
                    break;
                case GlobalMenuAction::ThemeDark:
                    theme_mode_ = 2;
                    ThemeManager::setMode(ThemeMode::Dark);
                    menu_exporter_.sync_state(currentMenuState());
                    break;
                case GlobalMenuAction::ThemeLive:
                    theme_mode_ = 3;
                    ThemeManager::setMode(ThemeMode::Live);
                    menu_exporter_.sync_state(currentMenuState());
                    break;
                default: break;
            }
        }
    }

    // ── State Members ──
    std::chrono::steady_clock::time_point last_tick_{};
    double anim_time_ = 0.0;
    SlotId key_slot_    = 0;
    SlotId text_slot_   = 0;
    SlotId locale_slot_ = 0;
    size_t frame_cb_    = 0;

    // Sidebar spring
    bool  show_sidebar_ = true;
    float sidebar_pos_  = 1.0f;
    float sidebar_vel_  = 0.0f;

    // Font switch animation
    float  font_anim_p_       = 1.0f;
    float  font_anim_dir_     = 1.0f;
    size_t last_filtered_pos_ = 0;

    // Font data & filters
    std::vector<FontFamilyGroup> all_fonts_;
    std::vector<size_t> filtered_indices_;
    std::string selected_family_name_;
    size_t selected_face_idx_ = 0;
    int    filter_mode_       = 0;
    int    theme_mode_        = 0;
    bool   is_busy_           = true;
    bool   confirm_delete_    = false;

    // Search & live custom preview text
    bool        search_open_  = false;
    InputFocus  input_focus_  = InputFocus::None;
    std::string search_query_;
    std::string preview_text_ = "The quick brown fox jumps over the lazy dog 0123456789";
    float       preview_size_ = 28.0f;

    // Status toast
    std::string toast_msg_;
    bool        toast_err_   = false;
    float       toast_timer_ = 0.0f;

    // Async marshaling
    std::mutex async_mu_;
    std::vector<FontFamilyGroup> pending_fonts_;
    std::string pending_jump_family_;
    bool        pending_fonts_ready_ = false;
    std::string pending_toast_;
    bool        pending_toast_err_   = false;

    GlobalMenuExporter menu_exporter_;
};

} // namespace

std::unique_ptr<State> ViewFontsApp::createState() {
    return std::make_unique<ViewFontsAppState>();
}

} // namespace vfonts

