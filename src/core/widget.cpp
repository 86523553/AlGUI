#include "core/widget.h"

#include "backend/backend.h"
#include "core/engine.h"
#include "core/style_names.h"
#include "core/window.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace alg {

namespace {
uint64_t next_widget_id() noexcept {
    static uint64_t counter = 0;
    return ++counter;
}

std::string_view trim_sv(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.remove_suffix(1);
    return s;
}

bool ieq_ascii(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

bool parse_color_token(std::string_view sv, Color& out) {
    sv = trim_sv(sv);
    if (sv.empty()) return false;
    if (ieq_ascii(sv, "transparent")) {
        out = Color{0, 0, 0, 0};
        return true;
    }
    if (sv[0] == '#') {
        const std::string_view d = sv.substr(1);
        auto hx = [](char c) -> int {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            if (c >= 'A' && c <= 'F') return c - 'A' + 10;
            return -1;
        };
        for (char c : d) {
            if (hx(c) < 0) return false;
        }
        if (d.size() == 3) {
            out = Color{static_cast<uint8_t>(hx(d[0]) * 17), static_cast<uint8_t>(hx(d[1]) * 17),
                        static_cast<uint8_t>(hx(d[2]) * 17), 255};
            return true;
        }
        if (d.size() == 6 || d.size() == 8) {
            const uint8_t r = static_cast<uint8_t>(hx(d[0]) * 16 + hx(d[1]));
            const uint8_t g = static_cast<uint8_t>(hx(d[2]) * 16 + hx(d[3]));
            const uint8_t b = static_cast<uint8_t>(hx(d[4]) * 16 + hx(d[5]));
            const uint8_t a = d.size() == 8 ? static_cast<uint8_t>(hx(d[6]) * 16 + hx(d[7])) : 255;
            out = Color{r, g, b, a};
            return true;
        }
        return false;
    }
    const size_t open = sv.find('(');
    const size_t close = sv.rfind(')');
    if (open != std::string_view::npos && close == sv.size() - 1 && close > open) {
        const std::string_view fn = trim_sv(sv.substr(0, open));
        if (!ieq_ascii(fn, "rgb") && !ieq_ascii(fn, "rgba")) return false;
        std::string_view body = sv.substr(open + 1, close - open - 1);
        std::vector<double> vals;
        size_t i = 0;
        while (i < body.size()) {
            while (i < body.size() &&
                   (std::isspace(static_cast<unsigned char>(body[i])) || body[i] == ',' || body[i] == '/')) {
                ++i;
            }
            if (i >= body.size()) break;
            const size_t start = i;
            while (i < body.size() && !std::isspace(static_cast<unsigned char>(body[i])) &&
                   body[i] != ',' && body[i] != '/') {
                ++i;
            }
            std::string tok(body.substr(start, i - start));
            const bool pct = !tok.empty() && tok.back() == '%';
            if (pct) tok.pop_back();
            char* end = nullptr;
            const double v = std::strtod(tok.c_str(), &end);
            if (end == tok.c_str() || *end != '\0') return false;
            vals.push_back(pct ? (vals.size() < 3 ? v * 2.55 : v * 0.01) : v);
        }
        if (vals.size() != 3 && vals.size() != 4) return false;
        auto c8 = [](double v) -> uint8_t {
            if (v <= 0.0) return 0;
            if (v >= 255.0) return 255;
            return static_cast<uint8_t>(v + 0.5);
        };
        uint8_t a = 255;
        if (vals.size() == 4) {
            if (vals[3] <= 0.0) a = 0;
            else if (vals[3] <= 1.0) a = static_cast<uint8_t>(vals[3] * 255.0 + 0.5);
            else a = c8(vals[3]);
        }
        out = Color{c8(vals[0]), c8(vals[1]), c8(vals[2]), a};
        return true;
    }
    return false;
}

bool parse_angle_token(std::string_view sv, float& out_deg) {
    sv = trim_sv(sv);
    if (sv.empty()) return false;
    std::string s(sv);
    if (s.size() >= 3 && ieq_ascii(std::string_view(s).substr(s.size() - 3), "deg")) {
        s.resize(s.size() - 3);
    } else if (s.size() >= 4 && ieq_ascii(std::string_view(s).substr(s.size() - 4), "turn")) {
        s.resize(s.size() - 4);
        char* end = nullptr;
        const double v = std::strtod(s.c_str(), &end);
        if (end == s.c_str() || *end != '\0') return false;
        out_deg = static_cast<float>(v * 360.0);
        return true;
    }
    char* end = nullptr;
    const double v = std::strtod(s.c_str(), &end);
    if (end == s.c_str() || *end != '\0') return false;
    out_deg = static_cast<float>(v);
    return true;
}

void parse_border_gradient_expr(std::string_view expr, Widget::BorderEffectSpec& out) {
    out.kind = Widget::BorderEffectSpec::Kind::None;
    out.base_angle = 90.0f;
    out.positions.clear();
    out.colors.clear();
    out.has_positions = false;

    expr = trim_sv(expr);
    if (expr.empty() || ieq_ascii(expr, "none")) return;
    const size_t open = expr.find('(');
    const size_t close = expr.rfind(')');
    if (open == std::string_view::npos || close != expr.size() - 1 || close <= open) return;

    const std::string_view fn = trim_sv(expr.substr(0, open));
    Widget::BorderEffectSpec::Kind kind = Widget::BorderEffectSpec::Kind::None;
    if (ieq_ascii(fn, "linear") || ieq_ascii(fn, "linear-gradient")) {
        kind = Widget::BorderEffectSpec::Kind::Linear;
        out.base_angle = 90.0f;
    } else if (ieq_ascii(fn, "sweep") || ieq_ascii(fn, "conic-gradient")) {
        kind = Widget::BorderEffectSpec::Kind::Sweep;
        out.base_angle = 0.0f;
    } else {
        return;
    }

    // 按顶层逗号拆分参数（忽略 rgba(...) 内部逗号）
    const std::string_view body = expr.substr(open + 1, close - open - 1);
    std::vector<std::string_view> args;
    int depth = 0;
    size_t start = 0;
    for (size_t i = 0; i <= body.size(); ++i) {
        if (i == body.size() || (body[i] == ',' && depth == 0)) {
            const std::string_view part = trim_sv(body.substr(start, i - start));
            if (!part.empty()) args.push_back(part);
            start = i + 1;
        } else if (body[i] == '(') {
            ++depth;
        } else if (body[i] == ')' && depth > 0) {
            --depth;
        }
    }
    if (args.size() < 2) return;

    size_t idx = 0;
    float parsed_angle = 0.0f;
    if (parse_angle_token(args[0], parsed_angle)) {
        out.base_angle = parsed_angle;
        idx = 1;
    }
    if (args.size() - idx < 2) return;

    std::vector<float> raw_pos;
    bool any_pos = false;
    for (size_t k = idx; k < args.size(); ++k) {
        std::string_view part = args[k];
        // 允许可选尾随百分比色标位（如 "#7160E8 25%" 或 "rgba(1,2,3,0.5) 50%"）
        float pos_val = -1.0f;
        int pdepth = 0;
        size_t split = std::string_view::npos;
        for (size_t i = part.size(); i > 0; --i) {
            const char c = part[i - 1];
            if (c == ')') ++pdepth;
            else if (c == '(' && pdepth > 0) --pdepth;
            else if (pdepth == 0 && std::isspace(static_cast<unsigned char>(c))) {
                split = i - 1;
                break;
            }
        }
        std::string_view color_sv = part;
        if (split != std::string_view::npos) {
            const std::string_view tail = trim_sv(part.substr(split + 1));
            if (!tail.empty() && tail.back() == '%') {
                std::string num_s(tail.substr(0, tail.size() - 1));
                char* end = nullptr;
                const double pv = std::strtod(num_s.c_str(), &end);
                if (end != num_s.c_str() && *end == '\0') {
                    pos_val = std::clamp(static_cast<float>(pv * 0.01), 0.0f, 1.0f);
                    color_sv = trim_sv(part.substr(0, split));
                    any_pos = true;
                }
            }
        }
        Color col{};
        if (!parse_color_token(color_sv, col)) return;
        out.colors.push_back(col);
        raw_pos.push_back(pos_val);
    }

    if (out.colors.size() < 2) return;
    out.kind = kind;
    if (any_pos) {
        const size_t n = raw_pos.size();
        if (raw_pos.front() < 0.0f) raw_pos.front() = 0.0f;
        if (raw_pos.back() < 0.0f) raw_pos.back() = 1.0f;
        // 线性补全未显式指定位置的中间色标
        for (size_t i = 0; i < n; ) {
            if (raw_pos[i] >= 0.0f) { ++i; continue; }
            size_t j = i;
            while (j < n && raw_pos[j] < 0.0f) ++j;
            const float lo = raw_pos[i - 1];
            const float hi = raw_pos[j];
            const size_t span = j - i + 1;
            for (size_t t = 0; t < j - i; ++t) {
                raw_pos[i + t] = lo + (hi - lo) * static_cast<float>(t + 1) / static_cast<float>(span);
            }
            i = j;
        }
        out.positions = std::move(raw_pos);
        out.has_positions = true;
    }
}
} // namespace

Widget::Widget(Engine& engine, WidgetKind kind)
    : engine_(engine), kind_(kind), id_(next_widget_id()) {
    // 句柄表登记：对外只给"编号"，不给地址
    handle_ = widget_handles().alloc(HandleTag::Widget, this);
}

Widget::~Widget() {
    widget_handles().free(handle_);      // 世代自增：旧句柄立即永久失效
    handle_ = kInvalidHandle;
}

WidgetState Widget::visual_state() const noexcept {
    if (!enabled_) return WidgetState::Disabled;
    if (pressed_ || touch_pressed_) return WidgetState::Pressed;
    // 选中且未悬停时才用"选中"配色；悬停时仍给悬停反馈
    if (checkable_ && checked_ && !hovered_) return WidgetState::Checked;
    if (hovered_) return WidgetState::Hover;
    if (focused_) return WidgetState::Focused;
    return WidgetState::Normal;
}

Widget* Widget::add_child(std::unique_ptr<Widget> child) {
    if (!child) return nullptr;
    child->parent_ = this;
    child->set_window(window_);
    Widget* raw = child.get();
    children_.push_back(std::move(child));
    return raw;
}

void Widget::set_visible(bool v) {
    if (visible_ == v) return;
    visible_ = v;
    if (window_ != nullptr && window_->has_native_hosts()) {
        window_->sync_native_hosts();
    }
}

void Widget::raise_to_front() {
    if (!parent_) return;
    auto& siblings = parent_->children_;
    const auto it = std::find_if(siblings.begin(), siblings.end(),
                                 [this](const auto& child) { return child.get() == this; });
    if (it == siblings.end() || it + 1 == siblings.end()) return;
    std::rotate(it, it + 1, siblings.end());
    if (window_ != nullptr) window_->sync_native_hosts();
    invalidate();
}

void Widget::set_window(Window* w) noexcept {
    Window* prev = window_;
    window_ = w;
    if (prev != w) on_window_changed(prev, w);
    for (auto& ch : children_) ch->set_window(w);
}

std::unique_ptr<Widget> Widget::detach_from_parent() {
    if (parent_ == nullptr) return nullptr;
    auto& siblings = parent_->children_;
    for (auto it = siblings.begin(); it != siblings.end(); ++it) {
        if (it->get() == this) {
            std::unique_ptr<Widget> owned = std::move(*it);
            siblings.erase(it);
            owned->parent_ = nullptr;
            return owned;
        }
    }
    return nullptr;
}

bool Widget::reparent_to(Widget& parent) {
    if (parent_ == &parent) return true;
    for (Widget* node = &parent; node != nullptr; node = node->parent_) {
        if (node == this) return false;
    }
    // Reserve before detaching so allocation failure leaves ownership intact.
    parent.children_.reserve(parent.children_.size() + 1);
    auto owned = detach_from_parent();
    return owned && parent.add_child(std::move(owned)) != nullptr;
}

void Widget::collect_focusable(std::vector<Widget*>& out) {
    if (!visible_ || !enabled_ || destroy_pending_) return;
    if (focusable_) out.push_back(this);
    for (auto& ch : children_) ch->collect_focusable(out);
}

/// 把"申请了延后销毁"的后代摘下来（深度优先，先摘子孙再摘自己）。
/// 只在安全点调用：这时没有任何地方正拿着 children_ 的迭代器。
int32_t Widget::take_destroy_pending(std::vector<std::unique_ptr<Widget>>& out) {
    int32_t taken = 0;
    for (size_t i = 0; i < children_.size();) {
        Widget* child = children_[i].get();
        taken += child->take_destroy_pending(out);      // 先把它的子孙摘掉
        if (children_[i]->destroy_pending_) {
            std::unique_ptr<Widget> owned = std::move(children_[i]);
            children_.erase(children_.begin() + static_cast<ptrdiff_t>(i));
            owned->parent_ = nullptr;
            out.push_back(std::move(owned));
            ++taken;
            continue;                                        // 位置 i 已经是下一个孩子
        }
        ++i;
    }
    return taken;
}

void Widget::refresh_border_effect(int32_t slot) {
    const uint32_t rev = style_values_.revision();
    if (border_effect_.cached_rev == rev && border_effect_.cached_slot == slot) return;
    border_effect_.cached_rev = rev;
    border_effect_.cached_slot = slot;
    const std::string_view expr = style_values_.string(style_names::kBorderGradient, {}, slot);
    parse_border_gradient_expr(expr, border_effect_);
}

void Widget::paint_border_effect(Canvas& c) {
    const int32_t slot = state_slot();
    refresh_border_effect(slot);
    if (border_effect_.kind == BorderEffectSpec::Kind::None || border_effect_.colors.size() < 2) {
        last_glow_pad_ = 0.0f;
        return;
    }
    const float raw_bw = style_values_.number(style_names::kBorderWidth, 0.0f, slot);
    const float bw = raw_bw > 0.0f ? raw_bw : 1.5f;
    const float radius = style_values_.number(style_names::kBorderRadius, 0.0f, slot);
    const float glow = std::max(0.0f, style_values_.number(style_names::kBorderGlow, 0.0f, slot));
    const float spin = style_values_.number(style_names::kBorderSpin, 0.0f, slot);
    last_glow_pad_ = glow > 0.0f ? (std::ceil(glow * 3.0f) + bw + 2.0f) : 0.0f;

    const float angle = border_effect_.base_angle + (spin != 0.0f ? border_spin_angle_ : 0.0f);
    const float* pos_ptr = border_effect_.has_positions ? border_effect_.positions.data() : nullptr;
    const int32_t n = static_cast<int32_t>(border_effect_.colors.size());
    if (border_effect_.kind == BorderEffectSpec::Kind::Sweep) {
        c.stroke_round_rect_sweep(bounds_, radius, bw, pos_ptr, border_effect_.colors.data(),
                                  n, angle, glow);
    } else {
        c.stroke_round_rect_gradient(bounds_, radius, bw, pos_ptr, border_effect_.colors.data(),
                                     n, angle, glow);
    }
    if (spin != 0.0f && !effect_ticking_) {
        effect_ticking_ = true;
        request_frame(16.0f);
    }
}

bool Widget::tick_border_effect(float dt_ms) {
    const int32_t slot = state_slot();
    refresh_border_effect(slot);
    if (border_effect_.kind == BorderEffectSpec::Kind::None) return false;
    const float spin = style_values_.number(style_names::kBorderSpin, 0.0f, slot);
    if (spin == 0.0f) return false;
    const float dt = std::clamp(dt_ms, 0.0f, 100.0f);
    border_spin_angle_ = std::fmod(border_spin_angle_ + spin * (dt * 0.001f), 360.0f);
    if (border_spin_angle_ < 0.0f) border_spin_angle_ += 360.0f;
    return true;
}

namespace {

Widget::FrameAnimMode parse_frame_anim_mode(std::string_view sv) {
    sv = trim_sv(sv);
    if (ieq_ascii(sv, "once")) return Widget::FrameAnimMode::Once;
    if (ieq_ascii(sv, "hover-pingpong") || ieq_ascii(sv, "pingpong")) {
        return Widget::FrameAnimMode::HoverPingPong;
    }
    return Widget::FrameAnimMode::Loop;
}

struct ActiveFrameAnim {
    enum class Source : uint8_t { None, ExplicitFrames, SpriteSheet };
    Source                source = Source::None;
    Handle                sprite_sheet = kInvalidHandle;
    int32_t               count = 0;
    float                 fps = 12.0f;
    Widget::FrameAnimMode mode = Widget::FrameAnimMode::Loop;
    bool                  playing = true;
};

ActiveFrameAnim resolve_frame_anim(const Widget::FrameAnimState& st, const StyleValues& sv, int32_t slot) {
    ActiveFrameAnim out{};
    if (!st.frames.empty()) {
        out.source = ActiveFrameAnim::Source::ExplicitFrames;
        out.count = static_cast<int32_t>(st.frames.size());
        out.mode = st.mode;
        out.playing = st.playing;
        return out;
    }
    if (st.sprite_sheet != kInvalidHandle && st.sprite_frames >= 2) {
        out.source = ActiveFrameAnim::Source::SpriteSheet;
        out.sprite_sheet = st.sprite_sheet;
        out.count = st.sprite_frames;
        out.fps = st.sprite_fps > 0.0f ? st.sprite_fps : 12.0f;
        out.mode = st.mode;
        out.playing = st.playing;
        return out;
    }
    const int32_t css_frames = static_cast<int32_t>(sv.number(style_names::kBgAnimFrames, 0.0f, slot) + 0.5f);
    const Handle css_img = sv.image(style_names::kBackgroundImage, kInvalidHandle, slot);
    if (css_frames >= 2 && css_img != kInvalidHandle) {
        out.source = ActiveFrameAnim::Source::SpriteSheet;
        out.sprite_sheet = css_img;
        out.count = css_frames;
        const float css_fps = sv.number(style_names::kBgAnimFps, 12.0f, slot);
        out.fps = css_fps > 0.0f ? css_fps : 12.0f;
        out.mode = st.has_api_mode ? st.mode
                                   : parse_frame_anim_mode(sv.string(style_names::kBgAnimMode, "loop", slot));
        out.playing = st.playing;
        return out;
    }
    return out;
}

} // namespace

int32_t Widget::add_anim_frame(Handle image, float duration_ms) {
    if (image == kInvalidHandle) return static_cast<int32_t>(frame_anim_.frames.size());
    frame_anim_.sprite_sheet = kInvalidHandle;
    frame_anim_.sprite_frames = 0;
    frame_anim_.frames.push_back(AnimFrame{image, duration_ms > 0.0f ? duration_ms : 100.0f});
    frame_anim_.finished = false;
    if (frame_anim_.frames.size() == 1) {
        frame_anim_.frame_index = 0;
        frame_anim_.elapsed_ms = 0.0f;
        invalidate();
    } else if (frame_anim_.playing &&
               (frame_anim_.mode != FrameAnimMode::HoverPingPong || hovered_ || pressed_)) {
        request_frame(16.0f);
    }
    return static_cast<int32_t>(frame_anim_.frames.size());
}

void Widget::set_sprite_anim(Handle sheet, int32_t frame_count, float fps, FrameAnimMode mode) {
    if (sheet == kInvalidHandle || frame_count < 2) return;
    frame_anim_.frames.clear();
    frame_anim_.sprite_sheet = sheet;
    frame_anim_.sprite_frames = frame_count;
    frame_anim_.sprite_fps = fps > 0.0f ? fps : 12.0f;
    frame_anim_.mode = mode;
    frame_anim_.has_api_mode = true;
    frame_anim_.playing = true;
    frame_anim_.finished = false;
    frame_anim_.frame_index = 0;
    frame_anim_.elapsed_ms = 0.0f;
    invalidate();
    if (mode != FrameAnimMode::HoverPingPong || hovered_ || pressed_) {
        request_frame(16.0f);
    }
}

void Widget::set_anim_mode(FrameAnimMode mode, bool playing) {
    frame_anim_.mode = mode;
    frame_anim_.has_api_mode = true;
    frame_anim_.playing = playing;
    if (mode == FrameAnimMode::Once && playing) {
        frame_anim_.frame_index = 0;
        frame_anim_.elapsed_ms = 0.0f;
        frame_anim_.finished = false;
    } else if (mode != FrameAnimMode::Once) {
        frame_anim_.finished = false;
    }
    invalidate();
    if (playing || mode == FrameAnimMode::HoverPingPong) {
        request_frame(16.0f);
    }
}

void Widget::clear_anim_frames() {
    frame_anim_.frames.clear();
    frame_anim_.sprite_sheet = kInvalidHandle;
    frame_anim_.sprite_frames = 0;
    frame_anim_.has_api_mode = false;
    frame_anim_.finished = false;
    frame_anim_.frame_index = 0;
    frame_anim_.elapsed_ms = 0.0f;
    anim_ticking_ = false;
    invalidate();
}

int32_t Widget::anim_frame_index() const noexcept {
    const ActiveFrameAnim active = resolve_frame_anim(frame_anim_, style_values_, state_slot());
    if (active.source == ActiveFrameAnim::Source::None || active.count <= 0) return -1;
    return std::clamp(frame_anim_.frame_index, 0, active.count - 1);
}

bool Widget::paint_frame_anim_bg(Canvas& c) {
    const int32_t slot = state_slot();
    const ActiveFrameAnim active = resolve_frame_anim(frame_anim_, style_values_, slot);
    if (active.source == ActiveFrameAnim::Source::None || active.count <= 0) return false;

    const int32_t idx = std::clamp(frame_anim_.frame_index, 0, active.count - 1);
    const float radius = style_values_.number(style_names::kBorderRadius, 0.0f, slot);

    bool drew = false;
    if (active.source == ActiveFrameAnim::Source::ExplicitFrames) {
        if (ImageResource* res = engine_.find_image(frame_anim_.frames[static_cast<size_t>(idx)].image);
            res != nullptr && res->backend_image() != nullptr) {
            if (radius > 0.0f) c.push_clip_round_rect(bounds_, radius);
            c.draw_image(*res->backend_image(), bounds_, 255);
            if (radius > 0.0f) c.pop_clip();
            drew = true;
        }
    } else if (active.source == ActiveFrameAnim::Source::SpriteSheet) {
        if (ImageResource* res = engine_.find_image(active.sprite_sheet);
            res != nullptr && res->backend_image() != nullptr) {
            const SizeF sz = res->size();
            if (sz.w > 0.0f && sz.h > 0.0f) {
                const float fw = sz.w / static_cast<float>(active.count);
                const RectF src{fw * static_cast<float>(idx), 0.0f, fw, sz.h};
                if (radius > 0.0f) c.push_clip_round_rect(bounds_, radius);
                c.draw_image_rect(*res->backend_image(), bounds_, src, 255);
                if (radius > 0.0f) c.pop_clip();
                drew = true;
            }
        }
    }

    if (active.count >= 2 && !anim_ticking_) {
        bool want_tick = false;
        if (active.mode == FrameAnimMode::HoverPingPong) {
            const int32_t target = (hovered_ || pressed_) ? (active.count - 1) : 0;
            want_tick = (idx != target);
        } else if (active.mode == FrameAnimMode::Loop) {
            want_tick = active.playing;
        } else if (active.mode == FrameAnimMode::Once) {
            want_tick = active.playing && !frame_anim_.finished && idx < active.count - 1;
        }
        if (want_tick) {
            anim_ticking_ = true;
            request_frame(16.0f);
        }
    }
    return drew;
}

bool Widget::tick_frame_anim(float dt_ms, bool& frame_changed) {
    frame_changed = false;
    const int32_t slot = state_slot();
    const ActiveFrameAnim active = resolve_frame_anim(frame_anim_, style_values_, slot);
    if (active.source == ActiveFrameAnim::Source::None || active.count <= 1) return false;

    const int32_t prev = std::clamp(frame_anim_.frame_index, 0, active.count - 1);
    frame_anim_.frame_index = prev;
    const float dt = std::clamp(dt_ms, 0.0f, 100.0f);

    auto frame_dur = [&](int32_t idx) -> float {
        if (active.source == ActiveFrameAnim::Source::ExplicitFrames) {
            const float d = frame_anim_.frames[static_cast<size_t>(idx)].duration_ms;
            return d > 1.0f ? d : 100.0f;
        }
        return 1000.0f / std::max(0.1f, active.fps);
    };

    if (active.mode == FrameAnimMode::Loop) {
        if (!active.playing) return false;
        frame_anim_.elapsed_ms += dt;
        for (int guard = 0; guard < 64; ++guard) {
            const float dur = frame_dur(frame_anim_.frame_index);
            if (frame_anim_.elapsed_ms < dur) break;
            frame_anim_.elapsed_ms -= dur;
            frame_anim_.frame_index = (frame_anim_.frame_index + 1) % active.count;
        }
        frame_changed = (frame_anim_.frame_index != prev);
        return true;
    }

    if (active.mode == FrameAnimMode::Once) {
        if (!active.playing || frame_anim_.finished) return false;
        frame_anim_.elapsed_ms += dt;
        for (int guard = 0; guard < 64 && frame_anim_.frame_index < active.count - 1; ++guard) {
            const float dur = frame_dur(frame_anim_.frame_index);
            if (frame_anim_.elapsed_ms < dur) break;
            frame_anim_.elapsed_ms -= dur;
            ++frame_anim_.frame_index;
        }
        frame_changed = (frame_anim_.frame_index != prev);
        if (frame_anim_.frame_index >= active.count - 1) {
            frame_anim_.frame_index = active.count - 1;
            frame_anim_.elapsed_ms = 0.0f;
            frame_anim_.finished = true;
            return false;
        }
        return true;
    }

    // HoverPingPong: 悬停/按下正向走到末帧，离开反向退回 0 帧，到端自动停帧（0 CPU）
    const int32_t target = (hovered_ || pressed_) ? (active.count - 1) : 0;
    if (frame_anim_.frame_index == target) {
        frame_anim_.elapsed_ms = 0.0f;
        return false;
    }
    const int32_t step = (target > frame_anim_.frame_index) ? 1 : -1;
    frame_anim_.elapsed_ms += dt;
    for (int guard = 0; guard < 64 && frame_anim_.frame_index != target; ++guard) {
        const float dur = frame_dur(frame_anim_.frame_index);
        if (frame_anim_.elapsed_ms < dur) break;
        frame_anim_.elapsed_ms -= dur;
        frame_anim_.frame_index += step;
    }
    frame_changed = (frame_anim_.frame_index != prev);
    if (frame_anim_.frame_index == target) {
        frame_anim_.elapsed_ms = 0.0f;
        return false;
    }
    return true;
}

void Widget::paint_tree(Canvas& c, const RectF* clip) {
    if (!visible_ || destroy_pending_) return;
    const RectF hit_rect = last_glow_pad_ > 0.0f
                               ? RectF{bounds_.x - last_glow_pad_, bounds_.y - last_glow_pad_,
                                       bounds_.w + last_glow_pad_ * 2.0f,
                                       bounds_.h + last_glow_pad_ * 2.0f}
                               : bounds_;
    const bool hit_self = clip == nullptr || intersects(hit_rect, *clip);
    if (clip_children_ && !hit_self) return;   // 裁剪孩子时整棵子树可安全剔除
    static const bool kPaintProf = std::getenv("ALGUI_PAINT_PROF") != nullptr;
    if (hit_self) {
        sync_typography();                     // 样式里的排版 → TextStyle
        if (kind_ != WidgetKind::Button) paint_frame_anim_bg(c);
        if (kPaintProf) {
            const auto t0 = std::chrono::steady_clock::now();
            paint(c);
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            if (ms > 2.0) {
                std::fprintf(stderr, "[paintprof] %.2f ms kind=%d bounds=(%.0f,%.0f,%.0fx%.0f) children=%zu text=%.40s\n",
                             ms, static_cast<int>(kind_), bounds_.x, bounds_.y, bounds_.w, bounds_.h,
                             children_.size(), text().utf8().c_str());
            }
        } else {
            paint(c);
        }
    }
    // 裁剪孩子：滚动区（内容比视口高）与圆角卡片都要它。默认关闭 ——
    // 子控件画到父矩形外面是常见且有用的（label 溢出、阴影），所以是 opt-in。
    if (clip_children_) c.push_clip_rect(bounds_);
    // 按索引遍历（与 tick_tree 一致）：绘制回调中追加子控件可能触发 children_ 扩容，
    // 避免范围 for 迭代器失效。
    for (size_t i = 0; i < children_.size(); ++i) {
        children_[i]->paint_tree(c, clip);
    }
    if (clip_children_) c.pop_clip();
    if (hit_self) paint_border_effect(c);
}

void Widget::notify_resize_tree() {
    // 仅跳过待销毁节点，不跳过 !visible_：
    // 隐藏的选项卡页在窗口 Resize / algui_layout_apply 时同样需要先落定内部几何，
    // 否则切页显示瞬间子控件会停留在旧尺寸并发生跳变（tab_test 已锁定此契约）；
    // 而 Flex/Grid 布局排布兄弟时本身仍会跳过不可见孩子，互不干扰。
    if (destroy_pending_) return;
    WidgetEventInfo info;
    info.kind = WidgetEventKind::Resize;
    info.x = bounds_.w;
    info.y = bounds_.h;
    (void)on_widget_event(info);
    // 按索引遍历：Resize 内布局容器可能调整或创建子控件，避免范围 for 迭代器失效
    for (size_t i = 0; i < children_.size(); ++i) {
        children_[i]->notify_resize_tree();
    }
}

/// 滚轮事件从命中控件向父级传递，直到某个控件处理事件。
/// 使用 hit_test 跳过透明装饰层，确保覆盖层下的滚动容器仍能收到滚轮事件。
bool Widget::deliver_wheel(float x, float y, float notches) {
    if (!visible_ || !enabled_) return false;
    Widget* target = hit_test(x, y);
    for (Widget* w = target; w != nullptr; w = w->parent_) {
        WidgetEventInfo info;
        info.kind = WidgetEventKind::Wheel;
        info.x = x - w->bounds_.x;          // 局部坐标：每个控件的 proc 只认自己的坐标系
        info.y = y - w->bounds_.y;
        info.delta = notches;
        if (w->on_widget_event(info)) return true;
    }
    return false;
}

/// 绘制和测量前将样式属性同步到后端使用的 TextStyle。
/// CSS 和程序设置的字体属性共用同一组样式值。
void Widget::sync_typography() {
    style_.size = style_values_.number(style_names::kFontSize, style_.size);
    const float weight = style_values_.number(style_names::kFontWeight,
                                              static_cast<float>(style_.weight));
    style_.weight = static_cast<int>(weight + 0.5f);
    style_.italic = style_values_.number(style_names::kFontItalic, style_.italic ? 1.0f : 0.0f) != 0.0f;
    style_.ellipsis = style_values_.number(style_names::kTextEllipsis,
                                           style_.ellipsis ? 1.0f : 0.0f) != 0.0f;
    // 字体族只在真写过的时候覆盖：默认族来自引擎配置，写成空串会让后端去找空字体名
    const std::string_view family = style_values_.string(style_names::kFontFamily, {});
    if (!family.empty()) style_.font_family_utf8.assign(family.data(), family.size());
}

bool Widget::tick_tree(float dt_ms, RectF* dirty) {
    if (!visible_ || destroy_pending_) {
        ticking_ = false;
        effect_ticking_ = false;
        anim_ticking_ = false;
        return false;
    }
    const bool self_tick = tick(dt_ms);
    const bool spin_tick = tick_border_effect(dt_ms);
    bool anim_changed = false;
    const bool anim_tick = tick_frame_anim(dt_ms, anim_changed);
    const bool more = self_tick || spin_tick || anim_tick;
    // 收尾那一帧也必须重绘：tick 返回 false 只表示"不用再推帧了"，
    // 但这一帧刚把动画走到了终态（比如开关滑块落到最右、离开流光悬停或帧动画到达末帧）。
    const bool needs_paint = self_tick || ticking_ || spin_tick || effect_ticking_ || anim_changed;
    if (needs_paint && dirty != nullptr) {
        const float glow = std::max(0.0f, style_values_.number(style_names::kBorderGlow, 0.0f, state_slot()));
        const float bw = style_values_.number(style_names::kBorderWidth, 1.5f, state_slot());
        const float pad = std::max(last_glow_pad_, glow > 0.0f ? (std::ceil(glow * 3.0f) + bw + 2.0f) : 0.0f);
        const RectF area = pad > 0.0f
                               ? RectF{bounds_.x - pad, bounds_.y - pad,
                                       bounds_.w + pad * 2.0f, bounds_.h + pad * 2.0f}
                               : bounds_;
        *dirty = unite(*dirty, area);
    }
    ticking_ = self_tick;
    effect_ticking_ = spin_tick;
    anim_ticking_ = anim_tick;
    bool any = more;
    // Tick 回调可以追加弹层，销毁则延到派发结束。索引在追加导致扩容时仍有效。
    const size_t count = children_.size();
    for (size_t i = 0; i < count; ++i) {
        if (children_[i]->tick_tree(dt_ms, dirty)) any = true;
    }
    return any;
}

void Widget::request_frame(float delay_ms) {
    if (window_ != nullptr) window_->request_frame(delay_ms);
}

void Widget::invalidate() {
    if (invalidate_parent_ && parent_) parent_->invalidate();
    else if (window_ != nullptr) {
        const float glow = std::max(0.0f, style_values_.number(style_names::kBorderGlow, 0.0f, state_slot()));
        const float bw = style_values_.number(style_names::kBorderWidth, 1.5f, state_slot());
        const float pad = std::max(last_glow_pad_, glow > 0.0f ? (std::ceil(glow * 3.0f) + bw + 2.0f) : 0.0f);
        const RectF area = pad > 0.0f
                               ? RectF{bounds_.x - pad, bounds_.y - pad,
                                       bounds_.w + pad * 2.0f, bounds_.h + pad * 2.0f}
                               : bounds_;
        window_->invalidate_rect(area);
    }
}

void Widget::invalidate_local_rect(const RectF& local) {
    if (window_ == nullptr) return;
    // bounds_ 是窗口坐标；local 是控件内坐标 → 先平移到窗口坐标再交给窗口合并脏区
    const RectF area{bounds_.x + local.x, bounds_.y + local.y, local.w, local.h};
    window_->invalidate_rect(area);
}

Widget* Widget::hit_test(float x, float y) {
    if (!visible_ || !enabled_ || destroy_pending_ || (clip_children_ && !contains(bounds_, x, y))) {
        return nullptr;
    }
    // 反向遍历 = 后添加的（画在上层的）优先
    for (auto it = children_.rbegin(); it != children_.rend(); ++it) {
        if (Widget* hit = (*it)->hit_test(x, y)) return hit;
    }
    if (interactive() && contains(bounds_, x, y)) return this;
    return nullptr;
}

Widget* Widget::hit_test_any(float x, float y) {
    if (!visible_ || destroy_pending_ || (clip_children_ && !contains(bounds_, x, y))) {
        return nullptr;
    }
    for (auto it = children_.rbegin(); it != children_.rend(); ++it) {
        if (Widget* hit = (*it)->hit_test_any(x, y)) return hit;
    }
    return contains(bounds_, x, y) ? this : nullptr;
}

void Widget::invoke_click() {
    if (!enabled_) return;
    if (on_click_) on_click_(*this);
}

bool Widget::activate() {
    if (!enabled_) return false;
    if (checkable_) checked_ = !checked_;
    invoke_click();
    return true;
}

} // namespace alg
