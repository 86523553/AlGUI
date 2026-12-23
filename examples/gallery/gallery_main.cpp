// AlGUI 控件画廊。所有控件均通过 AlGUI 公共接口创建。
// algui_gallery --shot gallery.png
// algui_gallery --demo 11 --shot table.png
#include "gallery_common.h"
#include <charconv>

namespace gallery {
namespace {

uint8_t lerp_u8(uint8_t a, uint8_t b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return static_cast<uint8_t>(std::lround(static_cast<float>(a) + (static_cast<float>(b) - static_cast<float>(a)) * t));
}

alg_color lighten(alg_color c, float f) {
    return alg_color{
        lerp_u8(c.r, 255, f),
        lerp_u8(c.g, 255, f),
        lerp_u8(c.b, 255, f),
        c.a
    };
}

alg_color darken(alg_color c, float f) {
    return alg_color{
        lerp_u8(c.r, 15, f),
        lerp_u8(c.g, 23, f),
        lerp_u8(c.b, 42, f),
        c.a
    };
}

// ============================================================================
//  子窗生命期管理器（安全延迟回收，杜绝 on_close 期间 use-after-free）
// ============================================================================
struct GalleryRuntime {
    std::vector<std::unique_ptr<SubWindowCtx>> live_subwindows;
    std::vector<std::unique_ptr<SubWindowCtx>> retired_subwindows;

    void purge_retired() {
        retired_subwindows.clear();
    }

    void retire(SubWindowCtx* ctx) {
        for (auto it = live_subwindows.begin(); it != live_subwindows.end(); ++it) {
            if (it->get() == ctx) {
                retired_subwindows.push_back(std::move(*it));
                live_subwindows.erase(it);
                return;
            }
        }
    }
};

GalleryRuntime& runtime() {
    static GalleryRuntime rt;
    return rt;
}

std::string to_lower_ascii(std::string s) {
    for (char& ch : s) {
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
    }
    return s;
}

bool contains_ci(const std::string& haystack, const std::string& needle) {
    if (needle.empty()) return true;
    const std::string h = to_lower_ascii(haystack);
    const std::string n = to_lower_ascii(needle);
    return h.find(n) != std::string::npos;
}

} // namespace

// ============================================================================
//  程序化 BGRA 演示资源（图标 / 风景横幅 / 九宫格边框，零外部文件依赖）
// ============================================================================
alg_image make_procedural_icon(alg_engine engine, alg_color c1, alg_color c2, int32_t glyph_kind) {
    constexpr int32_t W = 32;
    constexpr int32_t H = 32;
    std::vector<uint8_t> bgra(static_cast<size_t>(W) * static_cast<size_t>(H) * 4u, 0);
    const float rad = 7.0f;
    for (int32_t y = 0; y < H; ++y) {
        for (int32_t x = 0; x < W; ++x) {
            const float fx = static_cast<float>(x) + 0.5f;
            const float fy = static_cast<float>(y) + 0.5f;
            const float dx = std::max(0.0f, std::fabs(fx - W * 0.5f) - (W * 0.5f - rad));
            const float dy = std::max(0.0f, std::fabs(fy - H * 0.5f) - (H * 0.5f - rad));
            const float d = std::sqrt(dx * dx + dy * dy);
            float alpha = std::clamp(rad - d + 0.5f, 0.0f, 1.0f);
            if (alpha <= 0.0f) continue;

            const float t = (fx + fy) / static_cast<float>(W + H);
            uint8_t r = lerp_u8(c1.r, c2.r, t);
            uint8_t g = lerp_u8(c1.g, c2.g, t);
            uint8_t b = lerp_u8(c1.b, c2.b, t);

            bool white_glyph = false;
            const float cx = fx - W * 0.5f;
            const float cy = fy - H * 0.5f;
            switch (glyph_kind % 6) {
                case 0: // 播放三角
                    white_glyph = (cx >= -5.0f && cx <= 7.0f && std::fabs(cy) <= (7.0f - cx) * 0.62f);
                    break;
                case 1: // 加号
                    white_glyph = (std::fabs(cx) <= 2.2f && std::fabs(cy) <= 7.5f) ||
                                  (std::fabs(cy) <= 2.2f && std::fabs(cx) <= 7.5f);
                    break;
                case 2: // 菱形/星徽
                    white_glyph = (std::fabs(cx) + std::fabs(cy) <= 8.0f);
                    break;
                case 3: // 勾选/圆环
                    white_glyph = (std::fabs(std::sqrt(cx * cx + cy * cy) - 6.0f) <= 2.0f);
                    break;
                case 4: // 水平条
                    white_glyph = (std::fabs(cx) <= 7.5f &&
                                   (std::fabs(cy + 4.5f) <= 1.3f || std::fabs(cy) <= 1.3f || std::fabs(cy - 4.5f) <= 1.3f));
                    break;
                default: // 方形边框
                    white_glyph = (std::fabs(cx) <= 7.0f && std::fabs(cy) <= 7.0f &&
                                   (std::fabs(cx) >= 4.8f || std::fabs(cy) >= 4.8f));
                    break;
            }
            if (white_glyph) {
                r = 255; g = 255; b = 255;
            }

            const size_t idx = (static_cast<size_t>(y) * static_cast<size_t>(W) + static_cast<size_t>(x)) * 4u;
            const uint8_t a8 = static_cast<uint8_t>(std::lround(alpha * 255.0f));
            // Pre-multiplied BGRA32
            bgra[idx + 0] = static_cast<uint8_t>((b * a8) / 255u);
            bgra[idx + 1] = static_cast<uint8_t>((g * a8) / 255u);
            bgra[idx + 2] = static_cast<uint8_t>((r * a8) / 255u);
            bgra[idx + 3] = a8;
        }
    }
    return alg_image_create_bgra(engine, W, H, bgra.data(), W * 4);
}

alg_image make_procedural_banner(alg_engine engine, int32_t w, int32_t h,
                                 alg_color top, alg_color bottom, int32_t style_id) {
    w = std::clamp(w, 32, 640);
    h = std::clamp(h, 32, 480);
    std::vector<uint8_t> bgra(static_cast<size_t>(w) * static_cast<size_t>(h) * 4u, 255u);
    for (int32_t y = 0; y < h; ++y) {
        const float ty = static_cast<float>(y) / static_cast<float>(std::max(1, h - 1));
        for (int32_t x = 0; x < w; ++x) {
            const float tx = static_cast<float>(x) / static_cast<float>(std::max(1, w - 1));
            uint8_t r = lerp_u8(top.r, bottom.r, ty);
            uint8_t g = lerp_u8(top.g, bottom.g, ty);
            uint8_t b = lerp_u8(top.b, bottom.b, ty);

            // 叠加柔和波浪/山影与日轮高光
            const float wave1 = 0.56f + 0.14f * std::sin(tx * 6.283f + static_cast<float>(style_id) * 1.1f);
            const float wave2 = 0.72f + 0.09f * std::cos(tx * 9.42f + static_cast<float>(style_id) * 0.7f);
            if (ty > wave1) {
                r = lerp_u8(r, 20, 0.25f);
                g = lerp_u8(g, 38, 0.22f);
                b = lerp_u8(b, 62, 0.20f);
            }
            if (ty > wave2) {
                r = lerp_u8(r, 12, 0.35f);
                g = lerp_u8(g, 28, 0.32f);
                b = lerp_u8(b, 48, 0.30f);
            }
            const float sun_dx = tx - (0.76f - 0.16f * static_cast<float>(style_id % 3));
            const float sun_dy = (ty - 0.26f) * (static_cast<float>(h) / static_cast<float>(w));
            const float dist = std::sqrt(sun_dx * sun_dx + sun_dy * sun_dy);
            if (dist < 0.18f) {
                const float glow = std::pow(1.0f - dist / 0.18f, 2.0f) * 0.75f;
                r = lerp_u8(r, 255, glow);
                g = lerp_u8(g, 248, glow);
                b = lerp_u8(b, 224, glow);
            }

            const size_t idx = (static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)) * 4u;
            bgra[idx + 0] = b;
            bgra[idx + 1] = g;
            bgra[idx + 2] = r;
            bgra[idx + 3] = 255u;
        }
    }
    return alg_image_create_bgra(engine, w, h, bgra.data(), w * 4);
}

alg_image make_procedural_nine_slice(alg_engine engine) {
    constexpr int32_t S = 48;
    std::vector<uint8_t> bgra(static_cast<size_t>(S) * static_cast<size_t>(S) * 4u, 0u);
    const float rad = 11.0f;
    for (int32_t y = 0; y < S; ++y) {
        for (int32_t x = 0; x < S; ++x) {
            const float fx = static_cast<float>(x) + 0.5f;
            const float fy = static_cast<float>(y) + 0.5f;
            const float dx = std::max(0.0f, std::fabs(fx - S * 0.5f) - (S * 0.5f - rad));
            const float dy = std::max(0.0f, std::fabs(fy - S * 0.5f) - (S * 0.5f - rad));
            const float d = std::sqrt(dx * dx + dy * dy);
            const float alpha = std::clamp(rad - d + 0.5f, 0.0f, 1.0f);
            if (alpha <= 0.0f) continue;

            const float ty = fy / static_cast<float>(S);
            uint8_t r = lerp_u8(59, 37, ty);
            uint8_t g = lerp_u8(130, 99, ty);
            uint8_t b = lerp_u8(246, 235, ty);
            // 顶部高光 + 外圈微光描边
            if (d > rad - 2.0f) {
                r = 147; g = 197; b = 253;
            } else if (fy < S * 0.45f) {
                const float hi = (1.0f - fy / (S * 0.45f)) * 0.28f;
                r = lerp_u8(r, 255, hi);
                g = lerp_u8(g, 255, hi);
                b = lerp_u8(b, 255, hi);
            }
            const size_t idx = (static_cast<size_t>(y) * static_cast<size_t>(S) + static_cast<size_t>(x)) * 4u;
            const uint8_t a8 = static_cast<uint8_t>(std::lround(alpha * 255.0f));
            bgra[idx + 0] = static_cast<uint8_t>((b * a8) / 255u);
            bgra[idx + 1] = static_cast<uint8_t>((g * a8) / 255u);
            bgra[idx + 2] = static_cast<uint8_t>((r * a8) / 255u);
            bgra[idx + 3] = a8;
        }
    }
    return alg_image_create_bgra(engine, S, S, bgra.data(), S * 4);
}

// ============================================================================
//  启动台磁贴矢量图标
// ============================================================================
void draw_tile_vector_icon(alg_canvas* canvas, const alg_rect& box, int32_t icon_id,
                           alg_color accent) {
    if (!canvas) return;
    const float x = box.x;
    const float y = box.y;
    const float w = box.w;
    const float h = box.h;
    const float cx = x + w * 0.5f;
    const float cy = y + h * 0.5f;

    // 彩色圆角渐变底徽章
    const alg_color top_col = lighten(accent, 0.22f);
    const alg_color bot_col = darken(accent, 0.14f);
    alg_canvas_fill_round_rect_gradient(canvas, &box, 9.0f, top_col, bot_col, 0);
    // 顶部微高光边
    alg_canvas_stroke_round_rect(canvas, &box, 9.0f, rgba(255, 255, 255, 110), 1.0f);

    const alg_color W = rgba(255, 255, 255, 245);
    const alg_color W2 = rgba(255, 255, 255, 165);
    const alg_color W3 = rgba(255, 255, 255, 95);

    switch (icon_id) {
        case 0: { // 按钮胶囊
            const alg_rect pill{x + 7, cy - 7, w - 14, 14};
            alg_canvas_fill_round_rect(canvas, &pill, 6.0f, W);
            const alg_rect dot{x + 12, cy - 2, w - 24, 4};
            alg_canvas_fill_round_rect(canvas, &dot, 2.0f, accent);
            break;
        }
        case 1: { // 标签 T
            const alg_rect top{x + 10, y + 10, w - 20, 4.5f};
            const alg_rect stem{cx - 2.3f, y + 13, 4.6f, h - 23};
            alg_canvas_fill_round_rect(canvas, &top, 2.0f, W);
            alg_canvas_fill_round_rect(canvas, &stem, 2.0f, W);
            break;
        }
        case 2: { // 单选/复选勾
            const alg_rect chk{x + 9, y + 9, w - 18, h - 18};
            alg_canvas_stroke_round_rect(canvas, &chk, 5.0f, W, 2.2f);
            const alg_point tick[6] = {
                {cx - 6.5f, cy + 0.5f}, {cx - 2.0f, cy + 5.0f}, {cx + 7.0f, cy - 5.0f},
                {cx + 5.2f, cy - 6.8f}, {cx - 2.0f, cy + 1.8f}, {cx - 4.8f, cy - 1.2f}
            };
            alg_canvas_fill_polygon(canvas, tick, 6, W);
            break;
        }
        case 3: { // 编辑框 + 光标
            const alg_rect field{x + 6, cy - 8, w - 12, 16};
            alg_canvas_fill_round_rect(canvas, &field, 4.0f, W);
            const alg_rect sel{x + 9, cy - 4.5f, 11, 9};
            alg_canvas_fill_round_rect(canvas, &sel, 2.0f, lighten(accent, 0.45f));
            const alg_rect caret{x + 22, cy - 5.5f, 2.0f, 11};
            alg_canvas_fill_rect(canvas, &caret, darken(accent, 0.25f));
            break;
        }
        case 4: { // 组合框（输入区 + 下拉三角）
            const alg_rect box1{x + 6, y + 9, w - 12, 11};
            alg_canvas_fill_round_rect(canvas, &box1, 3.0f, W);
            const alg_rect drop{x + 6, y + 22, w - 12, 11};
            alg_canvas_fill_round_rect(canvas, &drop, 3.0f, W2);
            const alg_point tri[3] = {{x + w - 14, y + 13}, {x + w - 9, y + 13}, {x + w - 11.5f, y + 17}};
            alg_canvas_fill_polygon(canvas, tri, 3, accent);
            break;
        }
        case 5: { // 列表 / 卷帘菜单
            for (int i = 0; i < 3; ++i) {
                const alg_rect row{x + 8, y + 9 + i * 9.0f, w - 16, 6.0f};
                alg_canvas_fill_round_rect(canvas, &row, 2.5f, i == 0 ? W : W2);
            }
            break;
        }
        case 6: { // 数据表格
            const alg_rect hdr{x + 7, y + 8, w - 14, 7};
            alg_canvas_fill_round_rect(canvas, &hdr, 2.0f, W);
            for (int r = 0; r < 2; ++r) {
                for (int c = 0; c < 3; ++c) {
                    const alg_rect cell{x + 7 + c * 9.5f, y + 17 + r * 8.0f, 7.5f, 6.0f};
                    alg_canvas_fill_round_rect(canvas, &cell, 1.5f, (r == 0 && c == 1) ? W : W2);
                }
            }
            break;
        }
        case 7: { // 树形层级
            const alg_rect n0{x + 8, y + 8, 12, 5.5f};
            const alg_rect n1{x + 14, y + 17, 16, 5.5f};
            const alg_rect n2{x + 14, y + 26, 16, 5.5f};
            const alg_rect ln{x + 10, y + 13.5f, 2.0f, 15.5f};
            alg_canvas_fill_round_rect(canvas, &n0, 2.0f, W);
            alg_canvas_fill_round_rect(canvas, &n1, 2.0f, W2);
            alg_canvas_fill_round_rect(canvas, &n2, 2.0f, W2);
            alg_canvas_fill_rect(canvas, &ln, W2);
            break;
        }
        case 8: { // 选项卡
            const alg_rect t1{x + 7, y + 9, 12, 6};
            const alg_rect t2{x + 21, y + 10, 12, 5};
            const alg_rect body{x + 7, y + 15, w - 14, h - 23};
            alg_canvas_fill_round_rect(canvas, &t1, 2.0f, W);
            alg_canvas_fill_round_rect(canvas, &t2, 2.0f, W2);
            alg_canvas_fill_round_rect(canvas, &body, 3.0f, W);
            break;
        }
        case 9: { // 布局方格（流式/网格/线性）
            const alg_rect b1{x + 7, y + 8, 12, 11};
            const alg_rect b2{x + 21, y + 8, 13, 11};
            const alg_rect b3{x + 7, y + 21, 27, 11};
            alg_canvas_fill_round_rect(canvas, &b1, 2.5f, W);
            alg_canvas_fill_round_rect(canvas, &b2, 2.5f, W2);
            alg_canvas_fill_round_rect(canvas, &b3, 2.5f, W2);
            break;
        }
        case 10: { // 开关拨片
            const alg_rect trk{x + 7, cy - 7.5f, w - 14, 15};
            alg_canvas_fill_round_rect(canvas, &trk, 7.5f, W2);
            const alg_rect knob{x + w - 20, cy - 5.5f, 11, 11};
            alg_canvas_fill_ellipse(canvas, &knob, W);
            break;
        }
        case 11: { // 环形进度条
            const alg_rect ring{x + 8, y + 8, w - 16, h - 16};
            alg_canvas_fill_ring_sector(canvas, &ring, (w - 16) * 0.30f, -90.0f, 360.0f, W3);
            alg_canvas_fill_ring_sector(canvas, &ring, (w - 16) * 0.30f, -90.0f, 250.0f, W);
            break;
        }
        case 12: { // 滑块条
            const alg_rect trk{x + 7, cy - 2.0f, w - 14, 4.0f};
            alg_canvas_fill_round_rect(canvas, &trk, 2.0f, W2);
            const alg_rect act{x + 7, cy - 2.0f, (w - 14) * 0.62f, 4.0f};
            alg_canvas_fill_round_rect(canvas, &act, 2.0f, W);
            const alg_rect kn{x + 7 + (w - 14) * 0.62f - 5.0f, cy - 5.0f, 10, 10};
            alg_canvas_fill_ellipse(canvas, &kn, W);
            break;
        }
        case 13: { // 消息气泡 / 弹窗
            const alg_rect bub{x + 7, y + 9, w - 14, 17};
            alg_canvas_fill_round_rect(canvas, &bub, 5.0f, W);
            const alg_point tail[3] = {{x + 12, y + 25}, {x + 19, y + 25}, {x + 12, y + 31}};
            alg_canvas_fill_polygon(canvas, tail, 3, W);
            const alg_rect bar{x + 12, y + 15, w - 24, 3.0f};
            alg_canvas_fill_round_rect(canvas, &bar, 1.5f, accent);
            break;
        }
        case 14: { // 文件夹 / 对话框
            const alg_rect tab{x + 7, y + 10, 11, 5};
            const alg_rect fld{x + 7, y + 14, w - 14, 17};
            alg_canvas_fill_round_rect(canvas, &tab, 2.0f, W2);
            alg_canvas_fill_round_rect(canvas, &fld, 3.5f, W);
            break;
        }
        case 15: { // 颜色拾取（三色圆）
            const alg_rect c1{cx - 9, cy - 9, 12, 12};
            const alg_rect c2{cx - 2, cy - 9, 12, 12};
            const alg_rect c3{cx - 6, cy - 2, 12, 12};
            alg_canvas_fill_ellipse(canvas, &c1, rgba(255, 255, 255, 235));
            alg_canvas_fill_ellipse(canvas, &c2, rgba(254, 240, 138, 225));
            alg_canvas_fill_ellipse(canvas, &c3, rgba(167, 243, 208, 225));
            break;
        }
        case 16: { // 日历
            const alg_rect hdr{x + 8, y + 8, w - 16, 6};
            const alg_rect body{x + 8, y + 15, w - 16, 17};
            alg_canvas_fill_round_rect(canvas, &hdr, 2.0f, W2);
            alg_canvas_fill_round_rect(canvas, &body, 2.5f, W);
            for (int r = 0; r < 2; ++r) {
                for (int c = 0; c < 3; ++c) {
                    const alg_rect d{x + 11 + c * 7.0f, y + 18 + r * 6.0f, 4.0f, 3.5f};
                    alg_canvas_fill_rect(canvas, &d, accent);
                }
            }
            break;
        }
        case 17: { // 折线图 / 缓动曲线
            const alg_point poly[5] = {
                {x + 7, y + 29}, {x + 14, y + 18}, {x + 21, y + 23},
                {x + 31, y + 11}, {x + 31, y + 29}
            };
            alg_canvas_fill_polygon(canvas, poly, 5, W2);
            const alg_rect p1{x + 12, y + 16, 4.5f, 4.5f};
            const alg_rect p2{x + 28, y + 9, 4.5f, 4.5f};
            alg_canvas_fill_ellipse(canvas, &p1, W);
            alg_canvas_fill_ellipse(canvas, &p2, W);
            break;
        }
        case 18: { // 柱状图
            const float heights[3] = {10.0f, 18.0f, 14.0f};
            for (int i = 0; i < 3; ++i) {
                const alg_rect bar{x + 9 + i * 8.5f, y + 31 - heights[i], 6.0f, heights[i]};
                alg_canvas_fill_round_rect(canvas, &bar, 2.0f, i == 1 ? W : W2);
            }
            break;
        }
        case 19: { // 饼图
            const alg_rect pie{x + 8, y + 8, w - 16, h - 16};
            alg_canvas_fill_ring_sector(canvas, &pie, 0.0f, -90.0f, 220.0f, W);
            alg_canvas_fill_ring_sector(canvas, &pie, 0.0f, 130.0f, 120.0f, W2);
            break;
        }
        case 20: { // 标尺刻度
            const alg_rect bar{x + 6, cy - 6, w - 12, 12};
            alg_canvas_fill_round_rect(canvas, &bar, 3.0f, W);
            for (int i = 0; i < 5; ++i) {
                const float th = (i % 2 == 0) ? 6.5f : 4.0f;
                const alg_rect tk{x + 10 + i * 5.0f, cy - 6, 1.6f, th};
                alg_canvas_fill_rect(canvas, &tk, accent);
            }
            break;
        }
        case 21: { // 代码编辑器 / 终端
            const alg_rect scr{x + 6, y + 8, w - 12, h - 16};
            alg_canvas_stroke_round_rect(canvas, &scr, 4.0f, W, 2.0f);
            const alg_rect l1{x + 11, y + 14, 11, 2.8f};
            const alg_rect l2{x + 11, y + 20, 17, 2.8f};
            const alg_rect l3{x + 11, y + 26, 8, 2.8f};
            alg_canvas_fill_round_rect(canvas, &l1, 1.4f, W);
            alg_canvas_fill_round_rect(canvas, &l2, 1.4f, W2);
            alg_canvas_fill_round_rect(canvas, &l3, 1.4f, W);
            break;
        }
        case 22: { // MDI 多窗 / 停靠
            const alg_rect w1{x + 7, y + 8, 17, 14};
            const alg_rect w2{x + 16, y + 16, 17, 15};
            alg_canvas_fill_round_rect(canvas, &w1, 3.0f, W2);
            alg_canvas_fill_round_rect(canvas, &w2, 3.0f, W);
            break;
        }
        default: { // 印章 / 艺术字 / 图片风景
            const alg_rect outer{x + 8, y + 8, w - 16, h - 16};
            alg_canvas_stroke_round_rect(canvas, &outer, (w - 16) * 0.5f, W, 2.2f);
            const alg_rect inner{cx - 5, cy - 5, 10, 10};
            alg_canvas_fill_ellipse(canvas, &inner, W2);
            break;
        }
    }
}

// ============================================================================
//  统一演示子窗工厂（左：真实控件交互舞台 + 状态栏；右：StyleInspector 实时配置器）
// ============================================================================
alg_window open_demo_subwindow(alg_engine engine, alg_window owner,
                               const SubWindowSpec& spec,
                               const SubWindowBuilder& builder,
                               SubWindowCtx** out_ctx,
                               std::function<void()> on_close) {
    runtime().purge_retired();

    alg_window_desc wd{};
    wd.struct_size = sizeof(wd);
    wd.title_utf8 = spec.title ? spec.title : "AlGUI 组件演示";
    wd.width = std::max(640, spec.width);
    wd.height = std::max(440, spec.height);
    wd.flags = ALG_WINDOW_RESIZABLE;
    wd.owner = owner;

    alg_window win = alg_window_create(engine, &wd);
    if (!win) return 0;
    alg_window_set_background_color(win, rgba(235, 240, 248));

    auto ctx_ptr = std::make_unique<SubWindowCtx>();
    SubWindowCtx* ctx = ctx_ptr.get();
    ctx->win = win;
    ctx->root = alg_window_root(win);
    ctx->on_closed_notify = std::move(on_close);
    runtime().live_subwindows.push_back(std::move(ctx_ptr));

    const float W = static_cast<float>(wd.width);
    const float H = static_cast<float>(wd.height);

    // 顶部标题栏横幅（纯净高对比浅灰蓝头 + 平台后端徽章）
    make_panel(ctx->root, 0, 0, W, 50, rgba(255, 255, 255), rgba(220, 228, 240), 0.0f);
    make_label(ctx->root, 16, 6, W - 180, 22, spec.title ? spec.title : "", 14.5f,
               rgba(15, 23, 42), 700);
    make_label(ctx->root, 16, 28, W - 180, 18, spec.subtitle ? spec.subtitle : "", 11.0f,
               rgba(100, 116, 139), 400);

    alg_backend_info info{};
    info.struct_size = sizeof(info);
    alg_engine_backend_info(engine, &info);
    const char* backend_badge = contains_ci(info.name, "skia") ? "Skia" : "Direct2D";
    alg_widget badge = make_panel(ctx->root, W - 156, 13, 140, 24,
                                  rgba(239, 246, 255), rgba(191, 219, 254), 12.0f);
    (void)badge;
    alg_widget blbl = make_label(ctx->root, W - 156, 14, 140, 22, backend_badge, 10.5f,
                                 rgba(29, 78, 216), 600);
    alg_widget_set_text_align(blbl, ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE);

    const float inspector_w = spec.with_inspector ? 308.0f : 0.0f;
    const float stage_w = spec.with_inspector ? (W - inspector_w - 36.0f) : (W - 28.0f);
    const float stage_h = H - 102.0f;
    const alg_rect stage_rect{14.0f, 58.0f, stage_w, stage_h};

    // 左侧舞台底卡片（统一视觉层次）
    make_panel(ctx->root, stage_rect.x, stage_rect.y, stage_rect.w, stage_rect.h,
               rgba(255, 255, 255), rgba(214, 224, 238), 8.0f);

    // 底部状态回显条
    make_panel(ctx->root, 14.0f, H - 36.0f, stage_w, 26.0f,
               rgba(241, 245, 249), rgba(218, 226, 238), 6.0f);
    ctx->status_lbl = make_label(ctx->root, 24.0f, H - 33.0f, stage_w - 20.0f, 20.0f,
                                 "修改右侧属性可预览效果。",
                                 11.5f, rgba(51, 65, 85), 400);
    ctx->inspector.log_lbl = ctx->status_lbl;

    // 内部可用安全内边距舞台矩形
    const alg_rect inner_stage{stage_rect.x + 12.0f, stage_rect.y + 10.0f,
                               stage_rect.w - 24.0f, stage_rect.h - 20.0f};
    if (builder) {
        builder(*ctx, engine, inner_stage);
    }

    if (spec.with_inspector) {
        ctx->inspector.build_panel(ctx->root, W - inspector_w - 14.0f, 58.0f,
                                   inspector_w, H - 70.0f);
    }

    alg_window_on_close(
        win,
        [](alg_window, void* user) {
            auto* c = static_cast<SubWindowCtx*>(user);
            if (!c) return;
            if (c->on_closed_notify) {
                auto cb = std::move(c->on_closed_notify);
                cb();
            }
            runtime().retire(c);
        },
        ctx);

    if (out_ctx) *out_ctx = ctx;
    return win;
}

// ============================================================================
//  画廊主页（无边框窗口 + 分类筛选 + 搜索框 + 48 磁贴网格）
// ============================================================================
struct LauncherState {
    alg_engine             engine = 0;
    alg_window             win = 0;
    alg_widget             shell = 0;
    alg_widget             grid = 0;
    alg_widget             search_edit = 0;
    alg_widget             hover_lbl = 0;
    alg_widget             cat_btns[7]{};
    alg_widget             btn_min = 0;
    alg_widget             btn_max = 0;
    alg_widget             btn_close = 0;

    std::vector<DemoEntry> demos;
    std::vector<int32_t>   filtered;
    int32_t                active_category = -1; // -1 = 全部
    std::string            search_query;

    int32_t                hover_tile = -1;
    int32_t                press_tile = -1;
    float                  scroll_y = 0.0f;
    float                  max_scroll_y = 0.0f;

    void rebuild_filter() {
        filtered.clear();
        for (int32_t i = 0; i < static_cast<int32_t>(demos.size()); ++i) {
            const auto& d = demos[static_cast<size_t>(i)];
            if (active_category >= 0 && d.category != active_category) continue;
            if (!search_query.empty()) {
                const bool hit = contains_ci(d.tile_title, search_query) ||
                                 contains_ci(d.sub_title, search_query) ||
                                 contains_ci(d.sub_desc, search_query);
                if (!hit) continue;
            }
            filtered.push_back(i);
        }
        scroll_y = 0.0f;
        hover_tile = -1;
        press_tile = -1;
        update_category_pills();
        if (grid) alg_widget_invalidate(grid);
    }

    void update_category_pills() {
        for (int i = 0; i < 7; ++i) {
            if (!cat_btns[i]) continue;
            const bool active = ((i == 0 && active_category == -1) ||
                                 (i > 0 && active_category == i - 1));
            alg_button_theme t{};
            alg_button_get_default_theme(&t);
            const alg_color bg = active ? rgba(37, 99, 235) : rgba(255, 255, 255, 236);
            const alg_color bg_h = active ? rgba(29, 78, 216) : rgba(235, 244, 255, 250);
            const alg_color bg_p = active ? rgba(30, 64, 175) : rgba(219, 234, 254, 255);
            const alg_color fg = active ? rgba(255, 255, 255) : rgba(30, 41, 59);
            const alg_color bd = active ? rgba(29, 78, 216) : rgba(186, 200, 220);
            t.bg[ALG_STATE_NORMAL] = bg;
            t.bg[ALG_STATE_HOVER] = bg_h;
            t.bg[ALG_STATE_PRESSED] = bg_p;
            t.bg[ALG_STATE_CHECKED] = bg;
            t.bg[ALG_STATE_DISABLED] = bg;
            t.bg[ALG_STATE_FOCUSED] = bg;
            for (int s = 0; s < ALG_STATE_COUNT; ++s) {
                t.text[s] = fg;
                t.border[s] = bd;
            }
            t.radius = 14.0f;
            t.border_width = 1.0f;
            t.text_padding_x = 8.0f;
            alg_button_set_theme(cat_btns[i], &t);
            alg_widget_invalidate(cat_btns[i]);
        }
    }

    alg_window launch_entry(int32_t demo_idx, bool show = true) {
        if (demo_idx < 0 || demo_idx >= static_cast<int32_t>(demos.size())) return 0;
        const auto& d = demos[static_cast<size_t>(demo_idx)];
        SubWindowSpec spec{};
        spec.title = d.sub_title;
        spec.subtitle = d.sub_desc;
        spec.width = 920;
        spec.height = 580;
        spec.with_inspector = true;
        alg_window sub = open_demo_subwindow(engine, win, spec, d.builder);
        if (sub && show) {
            alg_window_show(sub);
        }
        return sub;
    }

    void relayout(float w, float h) {
        if (shell) {
            const alg_rect r{0, 0, w, h};
            alg_widget_set_bounds(shell, &r);
        }
        if (win) {
            const alg_rect drag{0, 0, std::max(100.0f, w - 138.0f), 42.0f};
            alg_window_set_drag_band(win, &drag);
        }
        if (btn_min) {
            const alg_rect r{w - 132.0f, 6.0f, 38.0f, 30.0f};
            alg_widget_set_bounds(btn_min, &r);
        }
        if (btn_max) {
            const alg_rect r{w - 90.0f, 6.0f, 38.0f, 30.0f};
            alg_widget_set_bounds(btn_max, &r);
        }
        if (btn_close) {
            const alg_rect r{w - 48.0f, 6.0f, 40.0f, 30.0f};
            alg_widget_set_bounds(btn_close, &r);
        }
        if (search_edit) {
            const alg_rect r{std::max(640.0f, w - 238.0f), 54.0f, 214.0f, 28.0f};
            alg_widget_set_bounds(search_edit, &r);
        }
        if (grid) {
            const alg_rect r{16.0f, 94.0f, std::max(200.0f, w - 32.0f), std::max(160.0f, h - 126.0f)};
            alg_widget_set_bounds(grid, &r);
        }
        if (hover_lbl) {
            const alg_rect r{20.0f, h - 26.0f, std::max(200.0f, w - 40.0f), 20.0f};
            alg_widget_set_bounds(hover_lbl, &r);
        }
    }
};

struct ShellUser {
    LauncherState* st;
};

struct GridUser {
    LauncherState* st;
};

// 计算当前网格列数与卡片尺寸
struct GridMetrics {
    int32_t cols = 8;
    float   tile_w = 132.0f;
    float   tile_h = 90.0f;
    float   gap_x = 12.0f;
    float   gap_y = 11.0f;
    float   pad_x = 4.0f;
    float   pad_y = 6.0f;
};

GridMetrics compute_grid_metrics(float grid_w) {
    GridMetrics m{};
    m.cols = std::clamp(static_cast<int32_t>((grid_w + 12.0f) / 142.0f), 3, 10);
    if (grid_w >= 1100.0f && grid_w <= 1220.0f) m.cols = 8; // 48 磁贴整好 8×6 满屏无孤行
    m.tile_w = (grid_w - 2.0f * m.pad_x - static_cast<float>(m.cols - 1) * m.gap_x) /
               static_cast<float>(m.cols);
    m.tile_h = 90.0f;
    return m;
}

int32_t hit_test_tile(const LauncherState* st, float grid_w, float lx, float ly) {
    if (!st || st->filtered.empty()) return -1;
    const GridMetrics m = compute_grid_metrics(grid_w);
    const float y_content = ly + st->scroll_y - m.pad_y;
    const float x_content = lx - m.pad_x;
    if (x_content < 0.0f || y_content < 0.0f) return -1;

    const float cell_w = m.tile_w + m.gap_x;
    const float cell_h = m.tile_h + m.gap_y;
    const int32_t col = static_cast<int32_t>(x_content / cell_w);
    const int32_t row = static_cast<int32_t>(y_content / cell_h);
    if (col < 0 || col >= m.cols || row < 0) return -1;

    const float in_x = x_content - static_cast<float>(col) * cell_w;
    const float in_y = y_content - static_cast<float>(row) * cell_h;
    if (in_x > m.tile_w || in_y > m.tile_h) return -1;

    const int32_t idx = row * m.cols + col;
    if (idx < 0 || idx >= static_cast<int32_t>(st->filtered.size())) return -1;
    return idx;
}

int32_t ALG_CALL launcher_shell_proc(alg_widget self, int32_t event,
                                     const alg_widget_event_info* info, void* /*user*/) {
    auto* su = static_cast<ShellUser*>(alg_widget_user_data(self));
    if (event == ALG_WE_PAINT && info && info->canvas) {
        const alg_rect b = alg_widget_get_bounds(self);
        alg_canvas_fill_rect(info->canvas, &b, rgba(233, 239, 248));

        // 2. 顶部半透明毛玻璃无边框标题栏
        const alg_rect tbar{b.x, b.y, b.w, 42.0f};
        alg_canvas_fill_round_rect_gradient(info->canvas, &tbar, 0.0f,
                                            rgba(255, 255, 255, 204), rgba(244, 248, 255, 176), 0);
        const alg_rect tline{b.x, b.y + 41.0f, b.w, 1.0f};
        alg_canvas_fill_rect(info->canvas, &tline, rgba(255, 255, 255, 220));

        // 左侧小徽标
        const alg_rect logo{b.x + 14.0f, b.y + 9.0f, 24.0f, 24.0f};
        alg_canvas_fill_round_rect_gradient(info->canvas, &logo, 6.0f,
                                            rgba(59, 130, 246), rgba(37, 99, 235), 0);
        const alg_rect ldot{b.x + 20.0f, b.y + 15.0f, 12.0f, 12.0f};
        alg_canvas_fill_round_rect(info->canvas, &ldot, 3.0f, rgba(255, 255, 255, 235));

        const alg_rect brand_rc{b.x + 44.0f, b.y + 4.0f, 180.0f, 34.0f};
        alg_canvas_draw_text_weighted(info->canvas, self, "AlGUI  控件画廊", &brand_rc,
                                      rgba(15, 23, 42), ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE, 700);

        const char* center_title = "打开示例，在属性栏调整样式";
        const alg_rect mid_rc{b.x + 200.0f, b.y + 4.0f, b.w - 350.0f, 34.0f};
        alg_canvas_draw_text_weighted(info->canvas, self, center_title, &mid_rc,
                                      rgba(30, 58, 138), ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 600);

        // 3. 分类筛选与搜索条半透明磨砂底
        const alg_rect fbar{b.x + 16.0f, b.y + 49.0f, b.w - 32.0f, 38.0f};
        alg_canvas_fill_round_rect(info->canvas, &fbar, 9.0f, rgba(255, 255, 255, 178));
        alg_canvas_stroke_round_rect(info->canvas, &fbar, 9.0f, rgba(255, 255, 255, 225), 1.0f);

        // 4. 底部柔和暗玻璃提示条
        const alg_rect bbar{b.x + 16.0f, b.y + b.h - 29.0f, b.w - 32.0f, 23.0f};
        alg_canvas_fill_round_rect(info->canvas, &bbar, 6.0f, rgba(45, 65, 98));

        // 5. 窗口细外框
        alg_canvas_stroke_rect(info->canvas, &b, rgba(15, 23, 42, 90), 1.0f);
        return 1;
    }
    if (event == ALG_WE_RESIZE && su && su->st && info) {
        su->st->relayout(info->x, info->y);
        return 1;
    }
    return 0;
}

int32_t ALG_CALL tile_grid_proc(alg_widget self, int32_t event,
                                const alg_widget_event_info* info, void* /*user*/) {
    auto* gu = static_cast<GridUser*>(alg_widget_user_data(self));
    LauncherState* st = gu ? gu->st : nullptr;
    if (!st) return 0;

    const alg_rect b = alg_widget_get_bounds(self);
    const GridMetrics m = compute_grid_metrics(b.w);
    const int32_t count = static_cast<int32_t>(st->filtered.size());
    const int32_t rows = (count + m.cols - 1) / m.cols;
    const float content_h = m.pad_y * 2.0f +
                            (rows > 0 ? (static_cast<float>(rows) * m.tile_h +
                                         static_cast<float>(rows - 1) * m.gap_y)
                                      : 0.0f);
    st->max_scroll_y = std::max(0.0f, content_h - b.h);
    st->scroll_y = std::clamp(st->scroll_y, 0.0f, st->max_scroll_y);

    if (event == ALG_WE_PAINT && info && info->canvas) {
        alg_canvas* cv = info->canvas;
        alg_canvas_push_clip_rect(cv, &b);

        if (count == 0) {
            const alg_rect msg_rc{b.x + 40.0f, b.y + 80.0f, b.w - 80.0f, 54.0f};
            alg_canvas_fill_round_rect(cv, &msg_rc, 10.0f, rgba(255, 255, 255, 225));
            alg_canvas_draw_text_weighted(cv, self, "没有匹配的组件演示，请清空搜索框或切换分类",
                                          &msg_rc, rgba(51, 65, 85),
                                          ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 600);
        }

        for (int32_t i = 0; i < count; ++i) {
            const int32_t row = i / m.cols;
            const int32_t col = i % m.cols;
            const float tx = b.x + m.pad_x + static_cast<float>(col) * (m.tile_w + m.gap_x);
            float ty = b.y + m.pad_y + static_cast<float>(row) * (m.tile_h + m.gap_y) - st->scroll_y;
            if (ty + m.tile_h < b.y - 10.0f || ty > b.y + b.h + 10.0f) continue;

            const bool hovered = (i == st->hover_tile);
            const bool pressed = (i == st->press_tile);
            if (hovered && !pressed) ty -= 2.0f;
            if (pressed) ty += 1.0f;

            const DemoEntry& d = st->demos[static_cast<size_t>(st->filtered[static_cast<size_t>(i)])];

            // 柔和悬浮投影
            const alg_rect shadow{tx + 1.0f, ty + (hovered ? 4.5f : 2.5f), m.tile_w, m.tile_h};
            alg_canvas_fill_round_rect(cv, &shadow, 10.0f, rgba(15, 23, 42, hovered ? 64 : 40));

            // 半透明卡片
            const alg_rect card{tx, ty, m.tile_w, m.tile_h};
            alg_canvas_fill_round_rect(cv, &card, 10.0f,
                                       hovered ? rgba(255, 255, 255, 252) : rgba(255, 255, 255, 236));
            alg_canvas_stroke_round_rect(cv, &card, 10.0f,
                                         hovered ? d.accent : rgba(255, 255, 255, 245),
                                         hovered ? 1.8f : 1.0f);

            // 右上角微分类小色点
            const alg_rect cdot{tx + m.tile_w - 11.0f, ty + 7.0f, 5.0f, 5.0f};
            alg_canvas_fill_ellipse(cv, &cdot, d.accent);

            // 上半部居中矢量图标（38×38）
            const float icon_sz = 38.0f;
            const alg_rect icon_rc{tx + (m.tile_w - icon_sz) * 0.5f, ty + 13.0f, icon_sz, icon_sz};
            draw_tile_vector_icon(cv, icon_rc, d.icon_id, d.accent);

            // 下半部居中标题
            const alg_rect title_rc{tx + 5.0f, ty + 56.0f, m.tile_w - 10.0f, 26.0f};
            alg_canvas_draw_text_weighted(cv, self, d.tile_title, &title_rc,
                                          hovered ? rgba(15, 23, 42) : rgba(38, 48, 66),
                                          ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE,
                                          hovered ? 600 : 500);
        }

        // 若内容超出一屏，绘制右侧轻盈半透明滚动条
        if (st->max_scroll_y > 1.0f) {
            const float track_h = b.h - 12.0f;
            const float thumb_h = std::max(32.0f, track_h * (b.h / content_h));
            const float thumb_y = b.y + 6.0f + (track_h - thumb_h) * (st->scroll_y / st->max_scroll_y);
            const alg_rect trk{b.x + b.w - 7.0f, b.y + 6.0f, 5.0f, track_h};
            const alg_rect thm{b.x + b.w - 7.0f, thumb_y, 5.0f, thumb_h};
            alg_canvas_fill_round_rect(cv, &trk, 2.5f, rgba(15, 23, 42, 48));
            alg_canvas_fill_round_rect(cv, &thm, 2.5f, rgba(255, 255, 255, 200));
        }

        alg_canvas_pop_clip(cv);
        return 1;
    }

    if (event == ALG_WE_POINTER_MOVE && info) {
        const int32_t h = hit_test_tile(st, b.w, info->x, info->y);
        if (h != st->hover_tile) {
            st->hover_tile = h;
            if (st->hover_lbl) {
                if (h >= 0 && h < count) {
                    const DemoEntry& d = st->demos[static_cast<size_t>(st->filtered[static_cast<size_t>(h)])];
                    std::string tip = std::string("点击打开「") + d.sub_title + "」 — " + d.sub_desc;
                    alg_widget_set_text(st->hover_lbl, tip.c_str());
                } else {
                    std::string tip = "共 " + std::to_string(st->demos.size()) +
                                      " 个示例（当前显示 " +
                                      std::to_string(count) + " 个）";
                    alg_widget_set_text(st->hover_lbl, tip.c_str());
                }
            }
            alg_widget_invalidate(self);
        }
        return 1;
    }

    if (event == ALG_WE_POINTER_LEAVE) {
        if (st->hover_tile != -1 || st->press_tile != -1) {
            st->hover_tile = -1;
            st->press_tile = -1;
            alg_widget_invalidate(self);
        }
        return 1;
    }

    if (event == ALG_WE_POINTER_DOWN && info) {
        st->press_tile = hit_test_tile(st, b.w, info->x, info->y);
        alg_widget_invalidate(self);
        return 1;
    }

    if (event == ALG_WE_POINTER_UP && info) {
        const int32_t hit = hit_test_tile(st, b.w, info->x, info->y);
        const bool fire = (hit >= 0 && hit == st->press_tile && hit < count);
        st->press_tile = -1;
        alg_widget_invalidate(self);
        if (fire) {
            st->launch_entry(st->filtered[static_cast<size_t>(hit)]);
        }
        return 1;
    }

    if (event == ALG_WE_WHEEL && info) {
        if (st->max_scroll_y > 0.0f) {
            st->scroll_y = std::clamp(st->scroll_y - info->delta * 46.0f, 0.0f, st->max_scroll_y);
            alg_widget_invalidate(self);
            return 1;
        }
        return 0;
    }

    if (event == ALG_WE_CURSOR_QUERY && info) {
        return (hit_test_tile(st, b.w, info->x, info->y) >= 0) ? ALG_CURSOR_HAND : ALG_CURSOR_ARROW;
    }

    return 0;
}

void register_launcher_classes(alg_engine engine) {
    alg_widget_class shell_cls{};
    shell_cls.struct_size = sizeof(shell_cls);
    shell_cls.class_name_utf8 = "gallery.launcher_shell";
    shell_cls.user_data_size = sizeof(ShellUser);
    shell_cls.flags = 0;
    shell_cls.cursor = ALG_CURSOR_ARROW;
    shell_cls.proc = launcher_shell_proc;
    alg_widget_class_register(engine, &shell_cls);

    alg_widget_class grid_cls{};
    grid_cls.struct_size = sizeof(grid_cls);
    grid_cls.class_name_utf8 = "gallery.tile_grid";
    grid_cls.user_data_size = sizeof(GridUser);
    grid_cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE;
    grid_cls.cursor = ALG_CURSOR_ARROW;
    grid_cls.proc = tile_grid_proc;
    alg_widget_class_register(engine, &grid_cls);
}

void build_launcher_window(LauncherState& st) {
    register_launcher_classes(st.engine);
    register_basic_demos(st.demos);
    register_advanced_demos(st.demos);

    constexpr int32_t WIN_W = 1180;
    constexpr int32_t WIN_H = 748;
    alg_window_desc wd{};
    wd.struct_size = sizeof(wd);
    wd.title_utf8 = "AlGUI 控件画廊";
    wd.width = WIN_W;
    wd.height = WIN_H;
    wd.flags = ALG_WINDOW_FRAMELESS | ALG_WINDOW_RESIZABLE;

    st.win = alg_window_create(st.engine, &wd);
    if (!st.win) return;
    alg_window_set_background_color(st.win, rgba(233, 239, 248));
    alg_window_set_resize_border(st.win, 6);
    alg_widget root = alg_window_root(st.win);

    const alg_rect full_rc{0, 0, static_cast<float>(WIN_W), static_cast<float>(WIN_H)};
    st.shell = alg_widget_create_ex(root, "gallery.launcher_shell", &full_rc);
    style_cjk(st.shell, 13.0f);
    if (auto* su = static_cast<ShellUser*>(alg_widget_user_data(st.shell))) {
        su->st = &st;
    }

    // 右上角无边框三键（最小化 / 最大化 / 关闭）
    st.btn_min = make_btn(st.shell, WIN_W - 132.0f, 6.0f, 38.0f, 30.0f, "—",
                          rgba(255, 255, 255, 0), rgba(30, 41, 59), 6.0f, rgba(0, 0, 0, 0), 0.0f);
    alg_widget_on_click(st.btn_min, [](alg_widget, void* u) {
        alg_window_minimize(static_cast<LauncherState*>(u)->win);
    }, &st);

    st.btn_max = make_btn(st.shell, WIN_W - 90.0f, 6.0f, 38.0f, 30.0f, "□",
                          rgba(255, 255, 255, 0), rgba(30, 41, 59), 6.0f, rgba(0, 0, 0, 0), 0.0f);
    alg_widget_on_click(st.btn_max, [](alg_widget, void* u) {
        alg_window_toggle_maximize(static_cast<LauncherState*>(u)->win);
    }, &st);

    st.btn_close = make_btn(st.shell, WIN_W - 48.0f, 6.0f, 40.0f, 30.0f, "×",
                            rgba(255, 255, 255, 0), rgba(30, 41, 59), 6.0f, rgba(0, 0, 0, 0), 0.0f);
    alg_widget_set_font_size(st.btn_close, 15.0f);
    alg_widget_set_style_color(st.btn_close, ALG_STYLE_BACKGROUND, rgba(220, 38, 38), ALG_STATE_HOVER);
    alg_widget_set_style_color(st.btn_close, ALG_STYLE_BACKGROUND, rgba(185, 28, 28), ALG_STATE_PRESSED);
    alg_widget_set_style_color(st.btn_close, ALG_STYLE_TEXT_COLOR, rgba(255, 255, 255), ALG_STATE_HOVER);
    alg_widget_set_style_color(st.btn_close, ALG_STYLE_TEXT_COLOR, rgba(255, 255, 255), ALG_STATE_PRESSED);
    alg_widget_on_click(st.btn_close, [](alg_widget, void* u) {
        alg_window_request_close(static_cast<LauncherState*>(u)->win);
    }, &st);

    // 统计各分类数量并创建 7 个分类筛选胶囊按钮
    int32_t cat_cnt[6]{};
    for (const auto& d : st.demos) {
        if (d.category >= 0 && d.category < 6) ++cat_cnt[d.category];
    }
    const char* cat_names[7] = {
        "全部", "基础输入", "选择容器", "导航布局", "反馈弹窗", "图表办公", "高阶系统"
    };
    float px = 26.0f;
    for (int i = 0; i < 7; ++i) {
        const int cnt = (i == 0) ? static_cast<int>(st.demos.size()) : cat_cnt[i - 1];
        const std::string label = std::string(cat_names[i]) + " (" + std::to_string(cnt) + ")";
        const float bw = (i == 0) ? 88.0f : 112.0f;
        alg_widget cb = make_btn(st.shell, px, 54.0f, bw, 28.0f, label.c_str(),
                                 rgba(255, 255, 255, 224), rgba(30, 41, 59), 14.0f);
        alg_widget_set_font_size(cb, 11.5f);
        st.cat_btns[i] = cb;
        px += bw + 7.0f;
    }
    alg_widget_on_click(st.cat_btns[0], [](alg_widget, void* u) { auto* s = static_cast<LauncherState*>(u); s->active_category = -1; s->rebuild_filter(); }, &st);
    alg_widget_on_click(st.cat_btns[1], [](alg_widget, void* u) { auto* s = static_cast<LauncherState*>(u); s->active_category = 0;  s->rebuild_filter(); }, &st);
    alg_widget_on_click(st.cat_btns[2], [](alg_widget, void* u) { auto* s = static_cast<LauncherState*>(u); s->active_category = 1;  s->rebuild_filter(); }, &st);
    alg_widget_on_click(st.cat_btns[3], [](alg_widget, void* u) { auto* s = static_cast<LauncherState*>(u); s->active_category = 2;  s->rebuild_filter(); }, &st);
    alg_widget_on_click(st.cat_btns[4], [](alg_widget, void* u) { auto* s = static_cast<LauncherState*>(u); s->active_category = 3;  s->rebuild_filter(); }, &st);
    alg_widget_on_click(st.cat_btns[5], [](alg_widget, void* u) { auto* s = static_cast<LauncherState*>(u); s->active_category = 4;  s->rebuild_filter(); }, &st);
    alg_widget_on_click(st.cat_btns[6], [](alg_widget, void* u) { auto* s = static_cast<LauncherState*>(u); s->active_category = 5;  s->rebuild_filter(); }, &st);

    // 实时搜索框
    const alg_rect sr{WIN_W - 238.0f, 54.0f, 214.0f, 28.0f};
    st.search_edit = alg_widget_create_ex(st.shell, ALGUI_CLASS_EDIT_BOX, &sr);
    style_cjk(st.search_edit, 12.0f);
    algui_edit_box_set_placeholder(st.search_edit, "搜索组件名（如 编辑框 / 组合框）...");
    alg_widget_set_style_color(st.search_edit, ALG_STYLE_BACKGROUND, rgba(255, 255, 255, 245), ALG_STATE_NORMAL);
    alg_widget_set_style_color(st.search_edit, ALG_STYLE_BORDER_COLOR, rgba(180, 196, 216), ALG_STATE_NORMAL);
    alg_widget_set_style_color(st.search_edit, ALG_STYLE_BORDER_COLOR, rgba(37, 99, 235), ALG_STATE_FOCUSED);
    alg_widget_set_style_number(st.search_edit, ALG_STYLE_BORDER_RADIUS, 14.0f, ALG_STYLE_ANY_STATE);
    algui_edit_box_on_change(
        st.search_edit,
        [](alg_widget w, void* u) {
            auto* s = static_cast<LauncherState*>(u);
            const char* text = alg_widget_get_text(w);
            s->search_query = text ? text : "";
            s->rebuild_filter();
        },
        &st);

    // 48 磁贴主网格
    const alg_rect gr{16.0f, 94.0f, WIN_W - 32.0f, WIN_H - 126.0f};
    st.grid = alg_widget_create_ex(st.shell, "gallery.tile_grid", &gr);
    style_cjk(st.grid, 12.0f);
    if (auto* gu = static_cast<GridUser*>(alg_widget_user_data(st.grid))) {
        gu->st = &st;
    }

    // 底部提示栏文字
    const std::string init_tip = "共 " + std::to_string(st.demos.size()) +
                                 " 个示例，点击图标打开窗口。";
    st.hover_lbl = make_label(st.shell, 24.0f, WIN_H - 27.0f, WIN_W - 48.0f, 20.0f,
                              init_tip.c_str(), 11.5f, rgba(241, 245, 249), 400);

    st.rebuild_filter();
    st.relayout(static_cast<float>(WIN_W), static_cast<float>(WIN_H));
}

} // namespace gallery

int main(int argc, char** argv) {
    int demo = 0;
    const char* shot = nullptr;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--shot") == 0 && i + 1 < argc) {
            shot = argv[++i];
        } else if (std::strcmp(argv[i], "--demo") == 0 && i + 1 < argc) {
            const char* id = argv[++i];
            const auto end = id + std::strlen(id);
            const auto parsed = std::from_chars(id, end, demo);
            if (parsed.ec != std::errc{} || parsed.ptr != end || demo < 1) return 2;
        } else {
            std::fprintf(stderr, "Usage: algui_gallery [--demo 1..48] [--shot file.png]\n");
            return 2;
        }
    }
    alg_engine_desc desc{};
    desc.struct_size = sizeof(desc);
    desc.default_font_utf8 = gallery::body_font();
    desc.default_font_size = 13.0f;
    auto engine = alg_engine_create(&desc);
    if (!engine) return 1;
    gallery::LauncherState launcher{};
    launcher.engine = engine;
    if (algui_extras_register(engine)) gallery::build_launcher_window(launcher);
    int rc = 1;
    if (launcher.win && demo <= static_cast<int>(launcher.demos.size())) {
        if (shot) {
            auto window = demo ? launcher.launch_entry(demo - 1, false) : launcher.win;
            if (window) {
                for (int i = 0; i < 12; ++i) alg_window_inject_tick(window, 16.0f);
                rc = alg_window_render_to_png(window, shot, 0, 0) ? 0 : 1;
                if (demo) alg_window_destroy(window);
            }
        } else {
            alg_window_show(launcher.win);
            if (demo) launcher.launch_entry(demo - 1);
            rc = alg_run(engine);
        }
    }
    gallery::runtime().live_subwindows.clear();
    gallery::runtime().retired_subwindows.clear();
    alg_engine_destroy(engine);
    return rc;
}
