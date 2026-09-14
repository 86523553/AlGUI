// ============================================================================
//  Linux 后端：Xlib（窗口/消息/光标/帧调度）+ Cairo（绘制）+ Pango（文本）
//
//  存在的意义不是"支持 Linux"，而是**验证后端抽象是否真的成立**：
//  这个文件之外的 core / widgets / ABI 一行都没改（除了归一化事件那一层）。
//
//  与 Windows 后端的差异（都在后端内部，上层不可见）：
//    * 文本：Pango 直接吃 UTF-8，所以这里连边界转换都不需要
//    * 窗口：没有 HWND，用 Xlib Window；**延迟 realize**，DISPLAY 未设置也能离屏渲染
//    * 帧调度：没有 SetTimer，用 select() 监听 X 连接 + 超时来驱动动画帧
//    * 双缓冲：先把帧画到 image surface，present 时一次性贴到 X 窗口（避免闪烁）
//
//  注意：X11 的头文件定义了一批与 C++ 撞名的宏/类型（X.h 的 `None`、XID 的
//  `Window`/`Cursor`）。所以这里写 `::Window` / `::Cursor`，core 的枚举也刻意
//  避开 `None` 这个名字。
// ============================================================================
#include "backend/backend.h"

#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/cursorfont.h>
#include <X11/keysym.h>
#include <cairo/cairo.h>
#include <cairo/cairo-xlib.h>
#include <pango/pangocairo.h>

#include <sys/select.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace alg {
namespace {

constexpr double kPi = 3.14159265358979323846;

/// 图像：包一层 cairo image surface。
/// 说明：cairo 只自带 PNG 解码（cairo_surface_create_from_png），
/// 想让 Linux 支持 JPEG 得引入 libjpeg/gdk-pixbuf —— 这是**能力差异**，
/// 通过 Capabilities 在运行期上报，而不是在核心里写 #ifdef。
class CairoImage final : public Image {
public:
    explicit CairoImage(cairo_surface_t* surface) : surface_(surface) {
        if (surface_ != nullptr) {
            size_ = SizeF{static_cast<float>(cairo_image_surface_get_width(surface_)),
                          static_cast<float>(cairo_image_surface_get_height(surface_))};
        }
    }
    ~CairoImage() override {
        if (surface_ != nullptr) cairo_surface_destroy(surface_);
    }

    SizeF size() const noexcept override { return size_; }
    cairo_surface_t* surface() const noexcept { return surface_; }

private:
    cairo_surface_t* surface_ = nullptr;
    SizeF            size_{};
};

/// PNG 内存流读取回调
cairo_status_t png_read_cb(void* closure, unsigned char* data, unsigned int length) {
    auto* ctx = static_cast<std::pair<const uint8_t*, size_t>*>(closure);
    if (length > ctx->second) return CAIRO_STATUS_READ_ERROR;
    std::memcpy(data, ctx->first, length);
    ctx->first += length;
    ctx->second -= length;
    return CAIRO_STATUS_SUCCESS;
}

double now_ms() {
    using clock = std::chrono::steady_clock;
    return std::chrono::duration<double, std::milli>(clock::now().time_since_epoch()).count();
}

/// 平台层与渲染层共享的窗口句柄（就是给 core 的那个 void* native 所指之物）
struct X11Window {
    Display*          display = nullptr;
    ::Window          id = 0;
    Visual*           visual = nullptr;
    WindowCallbacks*  cb = nullptr;
    ::Cursor          x_cursor = 0;      ///< 当前 X 光标（XID，与 alg::Cursor 无关）
    int               width = 800;
    int               height = 600;
    bool              realized = false;
    bool              alive = true;

    // 帧调度（一次一帧：触发后由 core 决定是否续帧）
    bool   frame_pending = false;
    float  frame_delay_ms = 16.0f;
    double frame_at_ms = 0.0;
    double frame_requested_ms = 0.0;     ///< 用于实测帧间隔
    // Expose 累积：X11 一次失效可能拆成多个 Expose，count==0 时才算齐
    RectF  pending_expose{};
    bool   has_expose = false;

    // 无边框窗口（自绘标题栏）
    bool   frameless = false;
    bool   has_drag_band = false;
    RectF  drag_band{};              ///< 客户区坐标
    int    resize_border = 8;
    bool   dragging = false;         ///< 无窗口管理器时的手动拖动（Xvfb 里就靠它）
    int    drag_start_x = 0;         ///< 拖动起点（根窗口坐标）
    int    drag_start_y = 0;
    int    drag_win_x = 0;           ///< 拖动开始时窗口的位置
    int    drag_win_y = 0;
};

/// Cairo 的 rgb 是 0..1 非预乘；AlGUI 的 Color 是 0..255 RGBA
void apply_color(cairo_t* cr, Color c) {
    cairo_set_source_rgba(cr, static_cast<double>(c.r) / 255.0,
                          static_cast<double>(c.g) / 255.0,
                          static_cast<double>(c.b) / 255.0,
                          static_cast<double>(c.a) / 255.0);
}

void round_rect_path(cairo_t* cr, double x, double y, double w, double h, double r) {
    const double radius = std::min(r, std::min(w, h) * 0.5);
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - radius, y + radius, radius, -kPi / 2.0, 0.0);
    cairo_arc(cr, x + w - radius, y + h - radius, radius, 0.0, kPi / 2.0);
    cairo_arc(cr, x + radius, y + h - radius, radius, kPi / 2.0, kPi);
    cairo_arc(cr, x + radius, y + radius, radius, kPi, 3.0 * kPi / 2.0);
    cairo_close_path(cr);
}

uint64_t hash_bytes(std::string_view s) {
    uint64_t h = 1469598103934665603ull;   // FNV-1a
    for (const char c : s) {
        h ^= static_cast<uint64_t>(static_cast<unsigned char>(c));
        h *= 1099511628211ull;
    }
    return h;
}

uint64_t style_key(const TextStyle& style) {
    uint64_t h = 1469598103934665603ull;
    auto mix = [&h](uint64_t v) { h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2); };
    for (const char ch : style.font_family_utf8) mix(static_cast<unsigned char>(ch));
    mix(static_cast<uint64_t>(style.size * 4.0f));
    mix(static_cast<uint64_t>(style.weight));
    mix(style.italic ? 1u : 0u);
    mix(style.wrap ? 1u : 0u);
    mix(style.ellipsis ? 1u : 0u);
    return h;
}

/// 排版缓存键：**必须含内容哈希**。
/// 踩过的坑：只用 TextStore::revision 当键会跨控件撞号 ——
/// revision 是每个 TextStore 各自从 1 开始计数的，不同控件之间并不唯一，
/// 结果按钮复用了标签的 PangoLayout（Linux 首次出图就是这个问题）。
uint64_t text_key(const TextRun& run, uint64_t style_hash, float width) {
    uint64_t h = hash_bytes(run.text->utf8());
    h ^= style_hash + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
    h ^= static_cast<uint64_t>(width * 4.0f) + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
    return h;
}

} // namespace

// ===========================================================================
//  渲染后端：Cairo + Pango
// ===========================================================================
class CairoSurface final : public Surface, public Canvas {
public:
    CairoSurface(void* native_window, int w, int h);
    ~CairoSurface() override;

    CairoSurface(const CairoSurface&) = delete;
    CairoSurface& operator=(const CairoSurface&) = delete;

    // ---- Surface ----
    bool  resize(int w, int h) override;
    SizeF size() const override { return SizeF{static_cast<float>(width_), static_cast<float>(height_)}; }
    void  begin() override;
    Canvas& canvas() override { return *this; }
    void  end() override;
    void  present() override;
    void  present_region(const RectF& region) override;
    bool  save_png(const std::string& path_utf8) override;

    // ---- Canvas ----
    void  clear(Color c) override;
    void  fill_rect(const RectF& r, Color c) override;
    void  fill_round_rect(const RectF& r, float radius, Color c) override;
    void  stroke_rect(const RectF& r, Color c, float width) override;
    void  stroke_round_rect(const RectF& r, float radius, Color c, float width) override;
    void  fill_round_rect_gradient(const RectF& r, float radius, Color begin, Color end,
                                   bool horizontal) override;
    void  fill_ellipse(const RectF& r, Color c) override;
    void  fill_ellipse_gradient(const RectF& r, Color inner, Color outer) override;
    void  fill_polygon(const PointF* points, int count, Color c) override;
    void  push_clip_rect(const RectF& r) override;
    void  push_clip_round_rect(const RectF& r, float radius) override;
    void  pop_clip() override;
    SizeF measure_text(const TextRun& run, float max_width) override;
    void  draw_text(const TextRun& run, const RectF& rect, Color c, HAlign h, VAlign v) override;
    void  draw_image(const Image& image, const RectF& dst, uint8_t opacity) override;
    void  draw_image_rect(const Image& image, const RectF& dst, const RectF& src,
                          uint8_t opacity) override;

private:
    bool rebuild();
    /// 文本只在 (内容, 样式, 可用宽度) 变化时重新交给 Pango 排版
    void sync_text(const TextRun& run, float max_width);

    X11Window*       window_ = nullptr;
    bool             offscreen_ = true;
    cairo_surface_t* back_ = nullptr;      // 帧缓冲（离屏就是最终结果）
    cairo_surface_t* xlib_ = nullptr;      // 窗口呈现目标
    cairo_t*         cr_ = nullptr;
    PangoContext*    pango_ctx_ = nullptr;
    PangoLayout*     layout_ = nullptr;
    int              clip_depth_ = 0;      // 裁剪栈深度（cairo 用 save/restore）
    uint64_t         text_key_ = ~0ull;    // 内容 + 样式 + 可用宽度
    uint64_t         text_rev_ = ~0ull;    // TextStore 版本（内容变化的快速判断）
    int              width_ = 1;
    int              height_ = 1;
    bool             frame_ok_ = false;
};

CairoSurface::CairoSurface(void* native_window, int w, int h)
    : window_(static_cast<X11Window*>(native_window)),
      offscreen_(native_window == nullptr),
      width_(w > 0 ? w : 1), height_(h > 0 ? h : 1) {
    rebuild();
}

CairoSurface::~CairoSurface() {
    while (clip_depth_ > 0) { cairo_restore(cr_); --clip_depth_; }
    if (layout_ != nullptr) g_object_unref(layout_);
    if (pango_ctx_ != nullptr) g_object_unref(pango_ctx_);
    if (cr_ != nullptr) cairo_destroy(cr_);
    if (xlib_ != nullptr) cairo_surface_destroy(xlib_);
    if (back_ != nullptr) cairo_surface_destroy(back_);
}

bool CairoSurface::rebuild() {
    if (layout_ != nullptr) { g_object_unref(layout_); layout_ = nullptr; }
    if (pango_ctx_ != nullptr) { g_object_unref(pango_ctx_); pango_ctx_ = nullptr; }
    if (cr_ != nullptr) { cairo_destroy(cr_); cr_ = nullptr; }
    if (xlib_ != nullptr) { cairo_surface_destroy(xlib_); xlib_ = nullptr; }
    if (back_ != nullptr) { cairo_surface_destroy(back_); back_ = nullptr; }
    clip_depth_ = 0;

    text_rev_ = ~0ull;
    text_key_ = ~0ull;

    back_ = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width_, height_);
    if (cairo_surface_status(back_) != CAIRO_STATUS_SUCCESS) return false;

    if (!offscreen_ && window_ != nullptr && window_->display != nullptr && window_->id != 0) {
        xlib_ = cairo_xlib_surface_create(window_->display, window_->id, window_->visual,
                                         width_, height_);
    }

    cr_ = cairo_create(back_);
    pango_ctx_ = pango_cairo_create_context(cr_);
    layout_ = pango_layout_new(pango_ctx_);
    return cr_ != nullptr && layout_ != nullptr;
}

bool CairoSurface::resize(int w, int h) {
    if (w <= 0 || h <= 0) return false;
    if (w == width_ && h == height_) return true;
    width_ = w;
    height_ = h;
    if (!offscreen_ && window_ != nullptr) {
        window_->width = w;
        window_->height = h;
    }
    return rebuild();
}

void CairoSurface::begin() {
    if (cr_ == nullptr) { frame_ok_ = false; return; }
    cairo_set_operator(cr_, CAIRO_OPERATOR_SOURCE);
    cairo_set_source_rgba(cr_, 0, 0, 0, 0);
    cairo_paint(cr_);
    cairo_set_operator(cr_, CAIRO_OPERATOR_OVER);
    frame_ok_ = true;
}

void CairoSurface::end() {
    if (cr_ == nullptr) return;
    cairo_surface_flush(back_);
}

void CairoSurface::present() {
    present_region(RectF{0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_)});
}

void CairoSurface::present_region(const RectF& region) {
    if (offscreen_ || xlib_ == nullptr || cr_ == nullptr) return;
    const RectF full{0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_)};
    const RectF area = clip_to(region, full);
    if (empty(area)) return;

    cairo_surface_flush(back_);
    cairo_t* wcr = cairo_create(xlib_);
    cairo_set_source_surface(wcr, back_, 0, 0);
    cairo_set_operator(wcr, CAIRO_OPERATOR_SOURCE);
    cairo_rectangle(wcr, area.x, area.y, area.w, area.h);   // 只贴脏区
    cairo_clip(wcr);
    cairo_paint(wcr);
    cairo_destroy(wcr);
    cairo_surface_flush(xlib_);
    if (window_ != nullptr && window_->display != nullptr) XFlush(window_->display);
}

bool CairoSurface::save_png(const std::string& path_utf8) {
    if (back_ == nullptr || !frame_ok_) return false;
    return cairo_surface_write_to_png(back_, path_utf8.c_str()) == CAIRO_STATUS_SUCCESS;
}

void CairoSurface::clear(Color c) {
    if (cr_ == nullptr) return;
    cairo_save(cr_);
    cairo_set_operator(cr_, CAIRO_OPERATOR_SOURCE);
    apply_color(cr_, c);
    cairo_paint(cr_);
    cairo_restore(cr_);
}

void CairoSurface::fill_rect(const RectF& r, Color c) {
    if (cr_ == nullptr) return;
    apply_color(cr_, c);
    cairo_rectangle(cr_, r.x, r.y, r.w, r.h);
    cairo_fill(cr_);
}

void CairoSurface::fill_round_rect(const RectF& r, float radius, Color c) {
    if (cr_ == nullptr) return;
    apply_color(cr_, c);
    round_rect_path(cr_, r.x, r.y, r.w, r.h, radius);
    cairo_fill(cr_);
}

void CairoSurface::stroke_rect(const RectF& r, Color c, float width) {
    if (cr_ == nullptr) return;
    apply_color(cr_, c);
    cairo_set_line_width(cr_, width > 0.0f ? width : 1.0);
    cairo_rectangle(cr_, r.x + 0.5, r.y + 0.5, r.w - 1.0, r.h - 1.0);
    cairo_stroke(cr_);
}

void CairoSurface::stroke_round_rect(const RectF& r, float radius, Color c, float width) {
    if (cr_ == nullptr) return;
    const double w = width > 0.0f ? width : 1.0;
    apply_color(cr_, c);
    cairo_set_line_width(cr_, w);
    // 线宽向内收半个像素，让描边落在矩形内（与 D2D 行为一致）
    round_rect_path(cr_, r.x + w * 0.5, r.y + w * 0.5, r.w - w, r.h - w, radius);
    cairo_stroke(cr_);
}

void CairoSurface::fill_round_rect_gradient(const RectF& r, float radius, Color begin, Color end,
                                           bool horizontal) {
    if (cr_ == nullptr) return;
    cairo_pattern_t* pattern =
        horizontal ? cairo_pattern_create_linear(r.x, r.y, r.x + r.w, r.y)
                   : cairo_pattern_create_linear(r.x, r.y, r.x, r.y + r.h);
    if (pattern == nullptr) return;

    cairo_pattern_add_color_stop_rgba(pattern, 0.0, begin.r / 255.0, begin.g / 255.0,
                                      begin.b / 255.0, begin.a / 255.0);
    cairo_pattern_add_color_stop_rgba(pattern, 1.0, end.r / 255.0, end.g / 255.0,
                                      end.b / 255.0, end.a / 255.0);

    round_rect_path(cr_, r.x, r.y, r.w, r.h, radius);
    cairo_set_source(cr_, pattern);
    cairo_fill(cr_);
    cairo_pattern_destroy(pattern);
}

void CairoSurface::fill_ellipse(const RectF& r, Color c) {
    if (cr_ == nullptr) return;
    apply_color(cr_, c);
    // 非等比椭圆：临时变换里构造单位圆路径，还原后在设备空间填充
    cairo_save(cr_);
    cairo_translate(cr_, r.x + r.w * 0.5, r.y + r.h * 0.5);
    cairo_scale(cr_, r.w * 0.5 > 0.0 ? r.w * 0.5 : 0.0001, r.h * 0.5 > 0.0 ? r.h * 0.5 : 0.0001);
    cairo_arc(cr_, 0.0, 0.0, 1.0, 0.0, 2.0 * kPi);
    cairo_restore(cr_);
    cairo_fill(cr_);
}

/// 径向渐变椭圆：软边涟漪 / 发光
void CairoSurface::fill_ellipse_gradient(const RectF& r, Color inner, Color outer) {
    if (cr_ == nullptr) return;
    const double cx = r.x + r.w * 0.5;
    const double cy = r.y + r.h * 0.5;
    const double radius = (r.w > r.h ? r.w : r.h) * 0.5;
    if (radius <= 0.0) return;

    cairo_pattern_t* pattern = cairo_pattern_create_radial(cx, cy, 0.0, cx, cy, radius);
    if (pattern == nullptr) return;
    cairo_pattern_add_color_stop_rgba(pattern, 0.0, inner.r / 255.0, inner.g / 255.0,
                                      inner.b / 255.0, inner.a / 255.0);
    cairo_pattern_add_color_stop_rgba(pattern, 1.0, outer.r / 255.0, outer.g / 255.0,
                                      outer.b / 255.0, outer.a / 255.0);

    cairo_save(cr_);
    cairo_translate(cr_, cx, cy);
    cairo_scale(cr_, r.w * 0.5 > 0.0 ? r.w * 0.5 : 0.0001, r.h * 0.5 > 0.0 ? r.h * 0.5 : 0.0001);
    cairo_arc(cr_, 0.0, 0.0, 1.0, 0.0, 2.0 * kPi);
    cairo_restore(cr_);
    cairo_set_source(cr_, pattern);
    cairo_fill(cr_);
    cairo_pattern_destroy(pattern);
}

/// 填充多边形（勾号 / 箭头 / 刻度这类形状）：cairo 直接连点成路径再 fill
void CairoSurface::fill_polygon(const PointF* points, int count, Color c) {
    if (cr_ == nullptr || points == nullptr || count < 3) return;
    apply_color(cr_, c);
    cairo_new_path(cr_);
    cairo_move_to(cr_, points[0].x, points[0].y);
    for (int i = 1; i < count; ++i) {
        cairo_line_to(cr_, points[i].x, points[i].y);
    }
    cairo_close_path(cr_);
    cairo_fill(cr_);
}

void CairoSurface::push_clip_rect(const RectF& r) {
    if (cr_ == nullptr) return;
    cairo_save(cr_);
    cairo_rectangle(cr_, r.x, r.y, r.w, r.h);
    cairo_clip(cr_);
    ++clip_depth_;
}

void CairoSurface::push_clip_round_rect(const RectF& r, float radius) {
    if (cr_ == nullptr) return;
    cairo_save(cr_);
    round_rect_path(cr_, r.x, r.y, r.w, r.h, radius);
    cairo_clip(cr_);
    ++clip_depth_;
}

void CairoSurface::pop_clip() {
    if (cr_ == nullptr || clip_depth_ <= 0) return;
    cairo_restore(cr_);
    --clip_depth_;
}

void CairoSurface::sync_text(const TextRun& run, float max_width) {
    if (layout_ == nullptr || run.text == nullptr || run.style == nullptr) return;

    const TextStyle& style = *run.style;
    const uint64_t style_hash = style_key(style);
    // 省略号也要有宽度才裁得动 —— pango 的 ellipsize 只在设了 width 时生效
    const float width = (style.wrap || style.ellipsis) ? (max_width > 1.0f ? max_width : 1.0f) : -1.0f;
    const uint64_t key = text_key(run, style_hash, width);

    if (key == text_key_ && run.text->revision() == text_rev_) {
        return;                                  // 内容和样式都没变，跳过重新排版
    }

    PangoFontDescription* desc = pango_font_description_new();
    pango_font_description_set_family(desc, style.font_family_utf8.c_str());
    pango_font_description_set_absolute_size(desc, static_cast<double>(style.size) * PANGO_SCALE);
    pango_font_description_set_weight(desc, style.weight >= 600 ? PANGO_WEIGHT_BOLD : PANGO_WEIGHT_NORMAL);
    pango_font_description_set_style(desc, style.italic ? PANGO_STYLE_ITALIC : PANGO_STYLE_NORMAL);
    pango_layout_set_font_description(layout_, desc);
    pango_font_description_free(desc);

    pango_layout_set_text(layout_, run.text->utf8().c_str(), -1);
    if (style.wrap) {
        pango_layout_set_width(layout_, static_cast<int>(width * PANGO_SCALE));
        pango_layout_set_wrap(layout_, PANGO_WRAP_WORD_CHAR);
        pango_layout_set_ellipsize(layout_, PANGO_ELLIPSIZE_NONE);
    } else if (style.ellipsis) {
        // 单行：给宽度 + 末尾省略号（与 DWrite 的 trimming 对应）
        pango_layout_set_width(layout_, static_cast<int>(width * PANGO_SCALE));
        pango_layout_set_ellipsize(layout_, PANGO_ELLIPSIZE_END);
    } else {
        pango_layout_set_width(layout_, -1);
        pango_layout_set_ellipsize(layout_, PANGO_ELLIPSIZE_NONE);
    }

    text_rev_ = run.text->revision();
    text_key_ = key;
}

SizeF CairoSurface::measure_text(const TextRun& run, float max_width) {    sync_text(run, max_width);
    if (layout_ == nullptr) return SizeF{};
    int w = 0;
    int h = 0;
    pango_layout_get_pixel_size(layout_, &w, &h);
    return SizeF{static_cast<float>(w), static_cast<float>(h)};
}

void CairoSurface::draw_text(const TextRun& run, const RectF& rect, Color c, HAlign h, VAlign v) {
    if (cr_ == nullptr) return;
    sync_text(run, rect.w);
    if (layout_ == nullptr) return;

    int tw = 0;
    int th = 0;
    pango_layout_get_pixel_size(layout_, &tw, &th);

    double x = rect.x;
    double y = rect.y;
    switch (h) {
        case HAlign::Center: x += (rect.w - static_cast<double>(tw)) * 0.5; break;
        case HAlign::Right:  x += rect.w - static_cast<double>(tw); break;
        case HAlign::Left:   break;
    }
    switch (v) {
        case VAlign::Middle: y += (rect.h - static_cast<double>(th)) * 0.5; break;
        case VAlign::Bottom: y += rect.h - static_cast<double>(th); break;
        case VAlign::Top:    break;
    }

    apply_color(cr_, c);
    cairo_move_to(cr_, x, y);
    pango_cairo_show_layout(cr_, layout_);
}

void CairoSurface::draw_image(const Image& image, const RectF& dst, uint8_t opacity) {
    const SizeF size = image.size();
    draw_image_rect(image, dst, RectF{0.0f, 0.0f, size.w, size.h}, opacity);
}

void CairoSurface::draw_image_rect(const Image& image, const RectF& dst, const RectF& src,
                                   uint8_t opacity) {
    if (cr_ == nullptr) return;
    const auto* cairo_image = dynamic_cast<const CairoImage*>(&image);
    if (cairo_image == nullptr || cairo_image->surface() == nullptr) return;
    if (empty(dst) || empty(src)) return;

    cairo_save(cr_);
    cairo_translate(cr_, dst.x, dst.y);
    cairo_scale(cr_, dst.w / src.w, dst.h / src.h);
    cairo_set_source_surface(cr_, cairo_image->surface(), -src.x, -src.y);
    cairo_rectangle(cr_, 0.0, 0.0, src.w, src.h);
    cairo_clip(cr_);
    cairo_paint_with_alpha(cr_, static_cast<double>(opacity) / 255.0);
    cairo_restore(cr_);
}

class CairoBackend final : public RenderBackend {
public:
    bool init(std::string& err) override {
        err.clear();
        return true;                     // Cairo/Pango 不需要全局设备初始化
    }
    void shutdown() override {}

    Surface* create_window_surface(void* native_window, int w, int h) override {
        return new CairoSurface(native_window, w, h);
    }
    Surface* create_offscreen_surface(int w, int h) override {
        return new CairoSurface(nullptr, w, h);
    }
    void destroy_surface(Surface* s) override { delete s; }

    Image* load_image_from_file(const std::string& utf8_path, std::string& err) override {
        cairo_surface_t* surface = cairo_image_surface_create_from_png(utf8_path.c_str());
        if (surface == nullptr) {
            err = "创建 surface 失败";
            return nullptr;
        }
        if (cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
            err = "只能解码 PNG（cairo 自带解码器），或文件不存在";
            cairo_surface_destroy(surface);
            return nullptr;
        }
        return new CairoImage(surface);
    }

    Image* load_image_from_memory(const void* data, size_t size, std::string& err) override {
        if (data == nullptr || size == 0) {
            err = "参数无效";
            return nullptr;
        }
        std::pair<const uint8_t*, size_t> ctx{static_cast<const uint8_t*>(data), size};
        cairo_surface_t* surface = cairo_image_surface_create_from_png_stream(png_read_cb, &ctx);
        if (surface == nullptr || cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
            err = "只能解码 PNG 内存数据";
            if (surface != nullptr) cairo_surface_destroy(surface);
            return nullptr;
        }
        return new CairoImage(surface);
    }

    void destroy_image(Image* image) override { delete image; }

    Capabilities capabilities() const override {
        // cairo 1.16 不合成 COLR/CPAL 彩色字体；软件光栅（无 GPU）；自带解码器只有 PNG
        return Capabilities{"cairo + pango", /*gpu*/ false, /*color_emoji*/ false,
                            /*frame_scheduling*/ true, /*dpi_awareness*/ false,
                            /*image_png*/ true, /*image_jpeg*/ false};
    }
};

// ===========================================================================
//  平台后端：Xlib
// ===========================================================================

// ---- 字符输入：keysym → Unicode 码点 → UTF-8 -------------------------------
//
// 为什么不直接用 XLookupString 写满的那个 buffer：
//   XLookupString 按**当前 locale 的编码**填字节（C locale 下是 Latin-1，zh_CN.UTF-8 下是
//   UTF-8，别的 locale 又是别的），同一份代码在不同环境下产出不同字节 —— 这正是
//   "外层统一 UTF-8"这条规则要消灭的东西。keysym → 码点的映射是确定性的：
//     * 0x20..0x7E：可打印 ASCII，keysym 值就是码点
//     * 0x01000000 起：X11 的 Unicode 键区，低 21 位就是码点（拉丁扩展、希腊、CJK 都在这里）
//   其余（功能键、0x80..0xFF 的 Latin-1 区）本项目不当作可输入字符 —— 记成限制而不是猜。
//
// 限制（明确写下，不假装支持）：没有 XIC/输入法，所以中文/日文等需要 IME 的输入在这个后端
// 拿不到候选窗与 preedit。要真正支持得 XOpenIM/XCreateIC + XFilterEvent + XNSpotLocation，
// 那是独立一步；Windows 侧靠 WM_CHAR，输入法文本是自带的（已经能用）。
uint32_t keysym_to_codepoint(KeySym keysym) {
    const uint32_t value = static_cast<uint32_t>(keysym);
    if (value >= 0x20u && value <= 0x7Eu) return value;
    if (value >= 0x01000000u) {
        const uint32_t codepoint = value & 0x1FFFFFu;
        // 代理区与超范围直接拒绝：宁可丢一个字符，也不产出非法 UTF-8 让渲染层去猜
        if (codepoint >= 0xD800u && codepoint <= 0xDFFFu) return 0;
        if (codepoint > 0x10FFFFu) return 0;
        return codepoint;
    }
    return 0;
}

std::string codepoint_to_utf8(uint32_t cp) {
    std::string out;
    if (cp < 0x80u) {
        out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800u) {
        out.push_back(static_cast<char>(0xC0u | (cp >> 6)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else if (cp < 0x10000u) {
        out.push_back(static_cast<char>(0xE0u | (cp >> 12)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else {
        out.push_back(static_cast<char>(0xF0u | (cp >> 18)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    }
    return out;
}

/// 字符输入的暂存区：Event::text_utf8 要活到 on_event 返回，而 X 事件是逐条处理的，
/// 所以放一个线程局部的 string 复用，不为每个字符去分配堆内存。
std::string& text_input_buffer() {
    static thread_local std::string buffer;
    return buffer;
}

class X11Platform final : public Platform {
public:
    bool init(std::string& err) override;
    void shutdown() override;

    void* create_window(const std::string& title_utf8, int w, int h,
                        const WindowStyle& style, WindowCallbacks& cb, std::string& err) override;
    void destroy_window(void* native) override;
    void show_window(void* native) override;
    void invalidate(void* native) override;
    void invalidate_rect(void* native, const RectF& region) override;
    void set_cursor(void* native, int cursor) override;
    SizeF client_size(void* native) override;
    void request_frame(void* native, float delay_ms) override;
    void cancel_frame(void* native) override;
    void set_drag_band(void* native, const RectF& band) override;
    void set_resize_border(void* native, int pixels) override;
    int  window_action(void* native, WindowAction action) override;
    bool is_maximized(void* native) override;

    int  run() override;
    void quit() override;
    uint32_t thread_id() const override;

    Capabilities capabilities() const override;

private:
    bool realize(X11Window& w, std::string& err);
    void dispatch(XEvent& ev);
    /// 有没有窗口管理器？有就用 _NET_WM_MOVERESIZE 交给它，没有就自己 XMoveWindow
    bool has_window_manager() const;
    /// 给根窗口发一条 _NET_WM_STATE / _NET_WM_MOVERESIZE 请求（WM 负责执行）
    void send_wm_message(X11Window& w, Atom message_type, long a0, long a1) const;
    /// 窗口是否置顶（_NET_WM_STATE_ABOVE）
    bool is_topmost_impl(X11Window* w) const;

    Display* display_ = nullptr;
    int      screen_ = 0;
    Atom     wm_delete_ = 0;
    Atom     utf8_string_ = 0;
    Atom     net_wm_name_ = 0;
    Atom     net_wm_state_ = 0;
    Atom     net_wm_state_above_ = 0;
    Atom     net_wm_state_max_h_ = 0;
    Atom     net_wm_state_max_v_ = 0;
    Atom     net_wm_moveresize_ = 0;
    Atom     motif_wm_hints_ = 0;
    Atom     supporting_wm_check_ = 0;
    ::Cursor cursors_[3]{};          ///< Arrow / Hand / Text
    std::vector<std::unique_ptr<X11Window>> windows_;
    bool     quit_ = false;
};

bool X11Platform::init(std::string& err) {
    // 延迟语义：没有 DISPLAY 也能建引擎（无头离屏渲染/自检需要）
    display_ = XOpenDisplay(nullptr);
    if (display_ != nullptr) {
        screen_ = DefaultScreen(display_);
        wm_delete_ = XInternAtom(display_, "WM_DELETE_WINDOW", False);
        utf8_string_ = XInternAtom(display_, "UTF8_STRING", False);
        net_wm_name_ = XInternAtom(display_, "_NET_WM_NAME", False);
        // 无边框窗口这一套：装饰由窗口管理器去掉，拖动/最大化/置顶都靠 EWMH 消息请它代劳
        net_wm_state_ = XInternAtom(display_, "_NET_WM_STATE", False);
        net_wm_state_above_ = XInternAtom(display_, "_NET_WM_STATE_ABOVE", False);
        net_wm_state_max_h_ = XInternAtom(display_, "_NET_WM_STATE_MAXIMIZED_HORZ", False);
        net_wm_state_max_v_ = XInternAtom(display_, "_NET_WM_STATE_MAXIMIZED_VERT", False);
        net_wm_moveresize_ = XInternAtom(display_, "_NET_WM_MOVERESIZE", False);
        motif_wm_hints_ = XInternAtom(display_, "_MOTIF_WM_HINTS", False);
        supporting_wm_check_ = XInternAtom(display_, "_NET_SUPPORTING_WM_CHECK", False);
        // 光标表：与 alg::Cursor 的顺序一致（Arrow / Hand / Text）
        cursors_[0] = XCreateFontCursor(display_, XC_left_ptr);
        cursors_[1] = XCreateFontCursor(display_, XC_hand2);
        cursors_[2] = XCreateFontCursor(display_, XC_xterm);
    } else {
        err = "无 X display（DISPLAY 未设置）：仅离屏渲染可用";
    }
    return true;
}

void X11Platform::shutdown() {
    windows_.clear();
    if (display_ != nullptr) {
        XCloseDisplay(display_);
        display_ = nullptr;
    }
}

void* X11Platform::create_window(const std::string& title_utf8, int w, int h,
                                 const WindowStyle& style, WindowCallbacks& cb, std::string& err) {
    (void)title_utf8;
    (void)err;
    auto win = std::make_unique<X11Window>();
    win->cb = &cb;
    win->width = w > 0 ? w : 800;
    win->height = h > 0 ? h : 600;
    win->frameless = style.frameless;
    X11Window* raw = win.get();
    windows_.push_back(std::move(win));
    return raw;
}

/// 有没有窗口管理器：EWMH 规定 WM 会在根窗口上设 _NET_SUPPORTING_WM_CHECK。
/// 没有 WM（Xvfb 默认就是这样）时，拖动只能自己 XMoveWindow —— 这一条让无头验证也能测拖动。
bool X11Platform::has_window_manager() const {
    if (display_ == nullptr) return false;
    return XGetSelectionOwner(display_, supporting_wm_check_) != None;
}

/// 给根窗口发一条 EWMH 请求（客户消息），由窗口管理器执行
void X11Platform::send_wm_message(X11Window& w, Atom message_type, long a0, long a1) const {
    if (display_ == nullptr || w.id == 0) return;
    XEvent ev{};
    ev.xclient.type = ClientMessage;
    ev.xclient.window = w.id;
    ev.xclient.message_type = message_type;
    ev.xclient.format = 32;
    ev.xclient.data.l[0] = a0;                                    // 动作 / 方向
    ev.xclient.data.l[1] = a1;                                    // 属性 / 保留
    ev.xclient.data.l[2] = 0;
    ev.xclient.data.l[3] = 1;                                     // source indication: 普通应用
    XSendEvent(display_, DefaultRootWindow(display_), False,
               SubstructureNotifyMask | SubstructureRedirectMask, &ev);
    XFlush(display_);
}

/// 无边框：告诉窗口管理器"不要装饰"。Win32 那边靠 WM_NCCALCSIZE 自己撑满客户区，
/// X11 这边是两件事：去掉装饰（`_MOTIF_WM_HINTS` 的 decorations=0）+ 窗口边框宽度归零。
void apply_frameless_hints(Display* display, ::Window id, Atom motif_hints) {
    if (display == nullptr || id == 0) return;
    struct MotifHints {
        unsigned long flags;
        unsigned long functions;
        unsigned long decorations;
        long          input_mode;
        unsigned long status;
    } hints{};
    hints.flags = 2;          // MWM_HINTS_DECORATIONS
    hints.decorations = 0;    // 无装饰
    XChangeProperty(display, id, motif_hints, motif_hints, 32, PropModeReplace,
                    reinterpret_cast<const unsigned char*>(&hints), 5);
    XSetWindowBorderWidth(display, id, 0);
    XFlush(display);
}

bool X11Platform::realize(X11Window& w, std::string& err) {
    if (display_ == nullptr) {
        err = "无 X display，无法创建可见窗口";
        return false;
    }
    w.display = display_;
    w.visual = DefaultVisual(display_, screen_);
    w.id = XCreateSimpleWindow(display_, RootWindow(display_, screen_), 0, 0,
                               static_cast<unsigned>(w.width), static_cast<unsigned>(w.height),
                               0, BlackPixel(display_, screen_), BlackPixel(display_, screen_));
    if (w.id == 0) {
        err = "XCreateSimpleWindow 失败";
        return false;
    }
    XSelectInput(display_, w.id,
                 ExposureMask | StructureNotifyMask | FocusChangeMask | ButtonPressMask |
                 ButtonReleaseMask | PointerMotionMask | EnterWindowMask | LeaveWindowMask |
                 KeyPressMask | KeyReleaseMask);
    XSetWMProtocols(display_, w.id, &wm_delete_, 1);
    if (cursors_[0] != 0) XDefineCursor(display_, w.id, cursors_[0]);
    if (w.frameless) apply_frameless_hints(display_, w.id, motif_wm_hints_);
    w.realized = true;
    return true;
}

void X11Platform::set_drag_band(void* native, const RectF& band) {
    auto* w = static_cast<X11Window*>(native);
    if (w == nullptr) return;
    if (empty(band)) {
        w->has_drag_band = false;
        return;
    }
    w->has_drag_band = true;
    w->drag_band = band;
}

void X11Platform::set_resize_border(void* native, int pixels) {
    auto* w = static_cast<X11Window*>(native);
    if (w == nullptr) return;
    w->resize_border = pixels > 0 ? pixels : 0;
}

/// 窗口动作：有窗口管理器就请它代劳（EWMH），没有就只做"自己能做的"。
/// Xvfb 里没有 WM，所以最小化/最大化/置顶都是空操作 —— 这是**环境限制**，不是没实现。
int X11Platform::window_action(void* native, WindowAction action) {
    auto* w = static_cast<X11Window*>(native);
    if (w == nullptr || display_ == nullptr || !w->realized) return 0;
    const bool wm = has_window_manager();
    switch (action) {
        case WindowAction::Minimize:
            if (wm) XIconifyWindow(display_, w->id, screen_);
            return 0;
        case WindowAction::ToggleMaximize:
            if (wm) {
                // _NET_WM_STATE 的 data[0] = 0 移除 / 1 添加 / 2 切换；data[1]/[2] 是两个属性
                send_wm_message(*w, net_wm_state_, 2, static_cast<long>(net_wm_state_max_h_));
                send_wm_message(*w, net_wm_state_, 2, static_cast<long>(net_wm_state_max_v_));
            }
            return is_maximized(native) ? 1 : 0;
        case WindowAction::RequestClose:
            // 给自己发 WM_DELETE_WINDOW：走的是与"用户点关闭按钮"完全相同的路径
            send_wm_message(*w, wm_delete_, static_cast<long>(CurrentTime), 0);
            return 0;
        case WindowAction::ToggleTopmost: {
            const bool on = is_topmost_impl(w);
            if (wm) {
                send_wm_message(*w, net_wm_state_, on ? 0 : 1,
                                static_cast<long>(net_wm_state_above_));
            }
            return on ? 0 : 1;
        }
    }
    return 0;
}

bool X11Platform::is_maximized(void* native) {
    auto* w = static_cast<X11Window*>(native);
    if (w == nullptr || display_ == nullptr || !w->realized) return false;
    Atom type = 0;
    int format = 0;
    unsigned long count = 0, after = 0;
    Atom* states = nullptr;
    bool maximized = false;
    if (XGetWindowProperty(display_, w->id, net_wm_state_, 0, 16, False, XA_ATOM, &type, &format,
                           &count, &after, reinterpret_cast<unsigned char**>(&states)) == Success) {
        for (unsigned long i = 0; i < count; ++i) {
            if (states[i] == net_wm_state_max_v_) maximized = true;
        }
        if (states != nullptr) XFree(states);
    }
    return maximized;
}

/// 窗口当前是否置顶（_NET_WM_STATE_ABOVE）—— 也用来把 ToggleTopmost 的返回值算对
bool X11Platform::is_topmost_impl(X11Window* w) const {
    if (w == nullptr || display_ == nullptr || !w->realized) return false;
    Atom type = 0;
    int format = 0;
    unsigned long count = 0, after = 0;
    Atom* states = nullptr;
    bool above = false;
    if (XGetWindowProperty(display_, w->id, net_wm_state_, 0, 16, False, XA_ATOM, &type, &format,
                           &count, &after, reinterpret_cast<unsigned char**>(&states)) == Success) {
        for (unsigned long i = 0; i < count; ++i) {
            if (states[i] == net_wm_state_above_) above = true;
        }
        if (states != nullptr) XFree(states);
    }
    return above;
}

void X11Platform::destroy_window(void* native) {
    auto* w = static_cast<X11Window*>(native);
    if (w == nullptr) return;
    if (w->display != nullptr && w->id != 0 && w->realized) {
        XDestroyWindow(w->display, w->id);
        XFlush(w->display);
    }
    w->alive = false;
    for (auto it = windows_.begin(); it != windows_.end(); ++it) {
        if (it->get() == w) { windows_.erase(it); break; }
    }
}

void X11Platform::show_window(void* native) {
    auto* w = static_cast<X11Window*>(native);
    if (w == nullptr) return;
    if (!w->realized) {
        std::string err;
        if (!realize(*w, err)) return;      // 无 display：静默降级为"逻辑窗口"
    }
    if (utf8_string_ != 0 && net_wm_name_ != 0) {
        const char* title = "AlGUI";
        XChangeProperty(w->display, w->id, net_wm_name_, utf8_string_, 8, PropModeReplace,
                        reinterpret_cast<const unsigned char*>(title), 5);
    }
    XMapWindow(w->display, w->id);
    XFlush(w->display);
}

void X11Platform::invalidate(void* native) {
    auto* w = static_cast<X11Window*>(native);
    if (w == nullptr || !w->realized) return;
    XClearArea(w->display, w->id, 0, 0, 0, 0, True);   // exposures=True -> Expose -> 重绘
}
void X11Platform::set_cursor(void* native, int cursor) {
    auto* w = static_cast<X11Window*>(native);
    if (w == nullptr || !w->realized || w->display == nullptr) return;
    const int index = (cursor >= 0 && cursor <= 2) ? cursor : 0;
    if (cursors_[index] == 0) return;
    w->x_cursor = cursors_[index];
    XDefineCursor(w->display, w->id, w->x_cursor);
    XFlush(w->display);
}

SizeF X11Platform::client_size(void* native) {
    auto* w = static_cast<X11Window*>(native);
    if (w == nullptr) return SizeF{};
    return SizeF{static_cast<float>(w->width), static_cast<float>(w->height)};
}

void X11Platform::invalidate_rect(void* native, const RectF& region) {
    auto* w = static_cast<X11Window*>(native);
    if (w == nullptr || !w->realized) return;
    XClearArea(w->display, w->id, static_cast<int>(region.x), static_cast<int>(region.y),
               static_cast<unsigned>(region.w), static_cast<unsigned>(region.h), True);
}

void X11Platform::request_frame(void* native, float delay_ms) {
    auto* w = static_cast<X11Window*>(native);
    if (w == nullptr) return;
    w->frame_delay_ms = delay_ms > 0.0f ? delay_ms : 1.0f;
    w->frame_pending = true;
    w->frame_requested_ms = now_ms();
    w->frame_at_ms = w->frame_requested_ms + w->frame_delay_ms;
}

void X11Platform::cancel_frame(void* native) {
    auto* w = static_cast<X11Window*>(native);
    if (w == nullptr) return;
    w->frame_pending = false;
}

void X11Platform::dispatch(XEvent& ev) {
    for (auto& up : windows_) {
        X11Window& w = *up;
        if (!w.realized || w.id != ev.xany.window) continue;

        Event out;
        out.shift = (ev.xkey.state & ShiftMask) != 0;
        switch (ev.type) {
            case Expose: {
                const RectF r{static_cast<float>(ev.xexpose.x), static_cast<float>(ev.xexpose.y),
                              static_cast<float>(ev.xexpose.width),
                              static_cast<float>(ev.xexpose.height)};
                if (ev.xexpose.count != 0) {
                    w.pending_expose = unite(w.pending_expose, r);   // 还有后续，先累积
                    w.has_expose = true;
                    return;
                }
                const RectF area = w.has_expose ? unite(w.pending_expose, r) : r;
                w.pending_expose = RectF{};
                w.has_expose = false;
                out.kind = EventKind::Paint;
                out.x = area.x;
                out.y = area.y;
                out.width = static_cast<int>(area.w);
                out.height = static_cast<int>(area.h);
                break;
            }
            case ConfigureNotify:
                if (ev.xconfigure.width == w.width && ev.xconfigure.height == w.height) return;
                w.width = ev.xconfigure.width;
                w.height = ev.xconfigure.height;
                out.kind = EventKind::Resize;
                out.width = w.width;
                out.height = w.height;
                break;
            case MotionNotify:
                if (w.dragging) {
                    // 手动拖动（没有窗口管理器时）：窗口位置 = 起点 + 指针位移
                    const int nx = w.drag_win_x + (ev.xmotion.x_root - w.drag_start_x);
                    const int ny = w.drag_win_y + (ev.xmotion.y_root - w.drag_start_y);
                    XMoveWindow(display_, w.id, nx, ny);
                    XFlush(display_);
                    return;
                }
                out.kind = EventKind::PointerMove;
                out.x = static_cast<float>(ev.xmotion.x);
                out.y = static_cast<float>(ev.xmotion.y);
                break;
            case LeaveNotify:
                out.kind = EventKind::PointerLeave;
                break;
            case EnterNotify:
                out.kind = EventKind::PointerMove;
                out.x = static_cast<float>(ev.xcrossing.x);
                out.y = static_cast<float>(ev.xcrossing.y);
                break;
            case ButtonPress:
                // 4/5 号按钮就是滚轮的上下（6/7 是横向滚轮，本项目先不接）：
                // X11 把滚轮当按钮发，所以必须**在**"只认 Button1"那道判断之前处理
                if (ev.xbutton.button == 4 || ev.xbutton.button == 5) {
                    out.kind = EventKind::Wheel;
                    out.x = static_cast<float>(ev.xbutton.x);
                    out.y = static_cast<float>(ev.xbutton.y);
                    out.delta = (ev.xbutton.button == 4) ? 1.0f : -1.0f;   // 正 = 向上/向前
                    break;
                }
                if (ev.xbutton.button != Button1) return;
                // 无边框窗口的拖拽带：有 WM 就发 _NET_WM_MOVERESIZE 请它拖（平稳、带吸附），
                // 没有 WM（Xvfb）就自己记下起点，靠 MotionNotify 手动 XMoveWindow。
                if (w.frameless && w.has_drag_band && !w.dragging &&
                    ev.xbutton.x >= static_cast<int>(w.drag_band.x) &&
                    ev.xbutton.x < static_cast<int>(w.drag_band.x + w.drag_band.w) &&
                    ev.xbutton.y >= static_cast<int>(w.drag_band.y) &&
                    ev.xbutton.y < static_cast<int>(w.drag_band.y + w.drag_band.h)) {
                    if (has_window_manager()) {
                        send_wm_message(w, net_wm_moveresize_, 8 /* _NET_WM_MOVERESIZE_MOVE */,
                                        static_cast<long>(ev.xbutton.x_root) |
                                            (static_cast<long>(ev.xbutton.y_root) << 16));
                    } else {
                        w.dragging = true;
                        w.drag_start_x = ev.xbutton.x_root;
                        w.drag_start_y = ev.xbutton.y_root;
                        ::Window child = None;
                        int wx = 0, wy = 0;
                        XTranslateCoordinates(display_, w.id, DefaultRootWindow(display_),
                                              0, 0, &wx, &wy, &child);
                        w.drag_win_x = wx;
                        w.drag_win_y = wy;
                    }
                    return;                    // 拖动不传给 core（否则会点到底下的按钮）
                }
                out.kind = EventKind::PointerDown;
                out.x = static_cast<float>(ev.xbutton.x);
                out.y = static_cast<float>(ev.xbutton.y);
                break;
            case ButtonRelease:
                if (ev.xbutton.button != Button1) return;
                if (w.dragging) {
                    w.dragging = false;
                    return;
                }
                out.kind = EventKind::PointerUp;
                out.x = static_cast<float>(ev.xbutton.x);
                out.y = static_cast<float>(ev.xbutton.y);
                break;
            case KeyPress: {
                // XLookupString 一次给出"归一化键"和"字符"，并且**已经算进 Shift/CapsLock**
                // （XLookupKeysym(ev,0) 给的是无修饰的键，Shift+2 会变成 '2' 而不是 '@'）。
                char buffer[32] = {};
                KeySym keysym = NoSymbol;
                XLookupString(&ev.xkey, buffer, sizeof(buffer) - 1, &keysym, nullptr);
                // 兜底：XKB 没起来时 XLookupString 可能给不出 keysym，那就退到"按 Shift 选层级"
                if (keysym == NoSymbol) {
                    keysym = XLookupKeysym(&ev.xkey, (ev.xkey.state & ShiftMask) ? 1 : 0);
                }

                const bool ctrl = (ev.xkey.state & ControlMask) != 0;
                const bool alt = (ev.xkey.state & Mod1Mask) != 0;

                Key key = Key::Unknown;
                switch (keysym) {
                    case XK_Tab:      key = Key::Tab; break;
                    case XK_space:    key = Key::Space; break;
                    case XK_Return:
                    case XK_KP_Enter: key = Key::Enter; break;
                    case XK_Escape:   key = Key::Escape; break;
                    case XK_Left:     key = Key::Left; break;
                    case XK_Right:    key = Key::Right; break;
                    case XK_Up:       key = Key::Up; break;
                    case XK_Down:     key = Key::Down; break;
                    case XK_BackSpace: key = Key::Backspace; break;
                    case XK_Delete:
                    case XK_KP_Delete: key = Key::Delete; break;
                    case XK_Home:
                    case XK_KP_Home:  key = Key::Home; break;
                    case XK_End:
                    case XK_KP_End:   key = Key::End; break;
                    default: break;
                }

                const uint32_t codepoint = keysym_to_codepoint(keysym);

                if (key != Key::Unknown) {
                    // 键事件**立刻**投递（下面还要可能再投一条字符事件，而 out 只有一份）
                    Event key_ev;
                    key_ev.kind = EventKind::KeyDown;
                    key_ev.key = key;
                    key_ev.shift = out.shift;
                    key_ev.ctrl = ctrl;
                    key_ev.alt = alt;
                    if (w.cb != nullptr) w.cb->on_event(key_ev);

                    // 空格是"既是键又是字符"的那一类：Win32 上它是 WM_KEYDOWN + WM_CHAR 两条消息，
                    // 这里必须也送两条，否则 X11 上编辑框收不到空格（它靠 TEXT_INPUT 插入字符）。
                    // 其余控制键（方向/退格/Tab/回车…）没有字符，就此结束。
                    if (codepoint == 0) return;
                } else if (ctrl || alt) {
                    // 带 Ctrl/Alt 的组合键（Ctrl+A/C/V…）不是文本，别把 'a' 插进编辑框
                    return;
                }

                if (codepoint == 0) return;
                std::string& text = text_input_buffer();
                text = codepoint_to_utf8(codepoint);
                if (text.empty()) return;
                out.kind = EventKind::TextInput;
                out.text_utf8 = text.c_str();
                break;
            }
            case FocusIn:
                out.kind = EventKind::FocusGained;
                break;
            case FocusOut:
                out.kind = EventKind::FocusLost;
                break;
            case ClientMessage:
                if (static_cast<Atom>(ev.xclient.data.l[0]) == wm_delete_) {
                    out.kind = EventKind::Close;
                    quit_ = true;
                } else {
                    return;
                }
                break;
            case DestroyNotify:
                w.realized = false;
                return;
            default:
                return;
        }

        if (w.cb != nullptr) w.cb->on_event(out);
        return;
    }
}

int X11Platform::run() {
    if (display_ == nullptr) return 0;      // 无头：没有可见窗口，也就没有消息循环

    while (!quit_) {
        // 1) 先把 X 队列里的事件处理完
        while (!quit_ && XPending(display_) > 0) {
            XEvent ev{};
            XNextEvent(display_, &ev);
            dispatch(ev);
        }
        if (quit_) break;

        // 2) 算最近的动画帧时刻，用它决定 select 的超时
        double wait_ms = -1.0;
        for (const auto& w : windows_) {
            if (!w->realized || !w->frame_pending) continue;
            const double left = w->frame_at_ms - now_ms();
            if (wait_ms < 0.0 || left < wait_ms) wait_ms = left;
        }

        const int fd = ConnectionNumber(display_);
        fd_set read_set;
        FD_ZERO(&read_set);
        FD_SET(fd, &read_set);

        timeval tv{};
        timeval* ptv = nullptr;
        if (wait_ms >= 0.0) {
            const double clamped = wait_ms > 0.0 ? wait_ms : 0.0;
            tv.tv_sec = static_cast<long>(clamped / 1000.0);
            tv.tv_usec = static_cast<long>((clamped - tv.tv_sec * 1000.0) * 1000.0);
            ptv = &tv;
        }
        select(fd + 1, &read_set, nullptr, nullptr, ptv);   // 有事件或超时都会返回

        // 3) 投递到期的动画帧（一次一帧：由 core 决定是否续帧）
        const double now = now_ms();
        for (auto& w : windows_) {
            if (!w->realized || !w->frame_pending || now < w->frame_at_ms) continue;
            w->frame_pending = false;
            Event ev;
            ev.kind = EventKind::Timer;
            // 实测间隔：select 超时会有抖动，用请求值会让动画忽快忽慢
            const double measured = now - w->frame_requested_ms;
            ev.delta = (measured > 0.0 && measured < 200.0) ? static_cast<float>(measured)
                                                            : w->frame_delay_ms;
            if (w->cb != nullptr) w->cb->on_event(ev);
            if (quit_) break;
        }
    }
    return 0;
}

void X11Platform::quit() {
    quit_ = true;
    // 退出**不需要**再往 X 连接里塞事件：消息循环每处理完一批事件、以及每次 select 超时都会
    // 检查 quit_，而同线程调用是唯一被允许的用法（algui.h 写明"所有 UI 调用必须在创建引擎的
    // 那个线程上"）。
    //
    // 这里原先发一条 ClientMessage 想"捅醒"可能阻塞在 select 上的循环，但那个写法有两个问题
    // （v0.7 的编辑框测试第一次真的去跑 alg_quit 才暴露出来）：
    //   1. **没设 format** —— ClientMessage 的 format 只能是 8/16/32，0 会被 X 服务器判
    //      BadValue，而 Xlib 默认错误处理器直接终止进程：表现就是"退出程序时崩在退出上"。
    //      以前没人发现，是因为窗口都是被 kill 掉的、从来没走过正常退出。
    //   2. 就算补上 format，NoEventMask 的事件按规范只送给**创建该窗口的客户端**
    //      （root window 是服务器创建的）→ 到不了我们自己的连接，唤醒不了任何东西。
    // 所以整段删掉，只把已有请求刷出去。跨线程退出本项目不支持（不要悄悄支持）。
    if (display_ != nullptr) XSync(display_, False);
}

uint32_t X11Platform::thread_id() const {
    return 0;                               // TODO(v0.3): pthread_self()
}

Capabilities X11Platform::capabilities() const {
    // Xlib + 软件光栅；没有 SetTimer 那种系统定时器，靠 select 超时驱动
    return Capabilities{"xlib", /*gpu*/ false, /*color_emoji*/ false,
                        /*frame_scheduling*/ true, /*dpi_awareness*/ false};
}

} // namespace

namespace alg {

std::unique_ptr<Platform> create_platform() {
    return std::make_unique<X11Platform>();
}

std::unique_ptr<RenderBackend> create_render_backend() {
    return std::make_unique<CairoBackend>();
}

} // namespace alg
