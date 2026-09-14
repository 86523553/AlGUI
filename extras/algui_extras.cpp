// ============================================================================
//  扩展控件实现（只用公共 C ABI）
//
//  这个文件刻意不 include 任何内核头文件 —— 它编译时只看得到 include/algui/*.h。
//  如果哪天这里需要加个 #include "core/..."，就说明扩展点设计得不够，应该补 ABI。
// ============================================================================
#include <algui/algui.h>
#include <algui/algui_extras.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace {

// ---------------------------------------------------------------------------
//  图标按钮
// ---------------------------------------------------------------------------
struct IconButtonState {
    uint32_t   magic = 0;
    alg_image* icon = nullptr;
    int32_t    align = ALGUI_ICON_LEFT;
    float      icon_side = 0.0f;      ///< <=0 → 用图像原始高度
    float      gap = 8.0f;
    int32_t    activations = 0;
    // 颜色与几何**不再存这里**：它们走命名样式属性（alg_widget_style_*），
    // 于是一份样式表就能改扩展控件的外观 —— 与内置按钮走的是同一条通道。
    // 只有"图标本身"和"图标怎么摆"留作控件私有状态。
};

/// 每个扩展状态块开头放一个魔数。作用：调用方把 icon_button 句柄传给 image_button 的
/// setter（或传了个内置按钮句柄）时，这里返回 nullptr 静默忽略，而不是按错误的布局写内存。
/// ExDUIR 时代这类误传会直接画花/崩溃，代价只有 4 字节。
constexpr uint32_t kIconMagic  = 0x49434F4Eu;  // 'ICON'
constexpr uint32_t kImageMagic = 0x494D4742u;  // 'IMGB'

void* state_of(alg_widget* widget, uint32_t magic) {
    void* data = alg_widget_user_data(widget);
    if (data == nullptr) return nullptr;                       // 内置控件没有私有数据
    if (*static_cast<uint32_t*>(data) != magic) return nullptr; // 不是这个类
    return data;
}

int32_t ALG_CALL icon_button_proc(alg_widget* self, int32_t event,
                                  const alg_widget_event_info* info, void* /*user*/) {
    // proc 只可能被这个类调用，所以这里不需要魔数校验（INIT 时魔数还是 0，校验会把自己挡掉）
    auto* state = static_cast<IconButtonState*>(alg_widget_user_data(self));
    if (state == nullptr) return 0;

    switch (event) {
        case ALG_WE_INIT:
            // user_data 是零初始化原始内存，必须在这里把每个字段写实
            // 颜色/几何走样式属性，所以这里只初始化控件私有字段
            state->magic = kIconMagic;
            state->icon = nullptr;
            state->align = ALGUI_ICON_LEFT;
            state->icon_side = 0.0f;
            state->gap = 8.0f;
            state->activations = 0;
            return 1;

        case ALG_WE_ACTIVATE:
            ++state->activations;
            return 1;

        case ALG_WE_PAINT: {
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;

            // 状态由内核统一裁决（禁用 > 按下 > 选中 > 悬停 > 焦点 > 正常）
            const int32_t widget_state = alg_widget_get_state(self);
            const int32_t index = (widget_state >= 0 && widget_state < ALG_STATE_COUNT)
                                      ? widget_state : ALG_STATE_NORMAL;

            const alg_rect body = alg_widget_get_bounds(self);

            // 颜色与几何从**命名样式属性**读：默认值在这里当 fallback，
            // 样式表（或 setter）写过就用写过的值。扩展控件因此天然可被样式化。
            const alg_color bg = alg_widget_style_color(self, ALG_STYLE_BACKGROUND,
                                                       alg_color{62, 102, 168, 255}, index);
            const alg_color fg = alg_widget_style_color(self, ALG_STYLE_TEXT_COLOR,
                                                       alg_color{240, 244, 250, 255}, index);
            const float radius = alg_widget_style_number(self, ALG_STYLE_BORDER_RADIUS, 6.0f,
                                                        ALG_STYLE_ANY_STATE);
            const float padding_x = alg_widget_style_number(self, ALG_STYLE_PADDING_X, 12.0f,
                                                           ALG_STYLE_ANY_STATE);

            alg_canvas_fill_round_rect(canvas, &body, radius, bg);

            const char* text = alg_widget_get_text(self);
            const float inner_width = body.w - padding_x * 2.0f;

            // 图标尺寸
            // 图标来源：样式里的 background-image 优先，其次 set_icon 设的默认图。
            // 于是"用样式表换图标"是可用的 —— 图标按钮不需要为此加任何 setter。
            alg_image* icon = alg_widget_style_image(self, ALG_STYLE_BACKGROUND_IMAGE, nullptr, index);
            if (icon == nullptr) {
                icon = alg_widget_style_image(self, ALG_STYLE_BACKGROUND_IMAGE, nullptr,
                                              ALG_STYLE_ANY_STATE);
            }
            if (icon == nullptr) icon = state->icon;

            float icon_w = 0.0f;
            float icon_h = 0.0f;
            if (icon != nullptr) {
                const alg_size image_size = alg_image_size(icon);
                const float side = state->icon_side > 0.0f ? state->icon_side : image_size.h;
                const float scale = image_size.h > 0.0f ? side / image_size.h : 1.0f;
                icon_w = image_size.w * scale;
                icon_h = image_size.h * scale;
            }

            const alg_size text_size =
                (text != nullptr && text[0] != '\0')
                    ? alg_canvas_measure_text(canvas, self, text, inner_width)
                    : alg_size{0.0f, 0.0f};
            const bool has_icon = icon != nullptr && icon_w > 0.0f;
            const bool has_text = text_size.w > 0.0f;

            // 先把"图标 + 间隙 + 文本"当成一个整体，量出它的尺寸，再按对齐方式定位
            const float gap = (has_icon && has_text) ? state->gap : 0.0f;

            if (state->align == ALGUI_ICON_TOP) {
                // 上下排：图标在上、文本在下，整体居中
                const float total_w = (icon_w > text_size.w) ? icon_w : text_size.w;
                const float total_h = icon_h + gap + text_size.h;
                const float left = body.x + (body.w - total_w) * 0.5f;
                float y = body.y + (body.h - total_h) * 0.5f;

                if (has_icon) {
                    const alg_rect icon_rect{body.x + (body.w - icon_w) * 0.5f, y, icon_w, icon_h};
                    alg_canvas_draw_image(canvas, icon, &icon_rect, 255);
                    y += icon_h + gap;
                }
                if (has_text) {
                    const alg_rect text_rect{left, y, total_w, text_size.h};
                    alg_canvas_draw_text(canvas, self, text, &text_rect, fg,
                                         ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE);
                }
                return 1;
            }

            // 左右排：图标与文本同一行，整体居中
            const float total_w = icon_w + gap + text_size.w;
            const float origin = body.x + (body.w - total_w) * 0.5f;
            const float text_x = (state->align == ALGUI_ICON_RIGHT) ? origin : origin + icon_w + gap;
            const float icon_x = (state->align == ALGUI_ICON_RIGHT)
                                     ? origin + text_size.w + gap
                                     : origin;

            if (has_icon) {
                const alg_rect icon_rect{icon_x, body.y + (body.h - icon_h) * 0.5f, icon_w, icon_h};
                alg_canvas_draw_image(canvas, icon, &icon_rect, 255);
            }
            if (has_text) {
                // 宽度多给 1px：measure 与 draw 的取整差可能把最后一个字挤掉
                const alg_rect text_rect{text_x, body.y, text_size.w + 1.0f, body.h};
                alg_canvas_draw_text(canvas, self, text, &text_rect, fg,
                                     ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE);
            }
            return 1;
        }

        default:
            return 0;
    }
}

// ---------------------------------------------------------------------------
//  状态图片按钮
// ---------------------------------------------------------------------------
struct ImageButtonState {
    uint32_t   magic = 0;
    alg_image* images[ALG_STATE_COUNT]{};
    int32_t    states_in_row = 1;      ///< 一张横排精灵图里有几格
    float      nine_l = 0.0f, nine_t = 0.0f, nine_r = 0.0f, nine_b = 0.0f;
    alg_color  fg_normal{240, 244, 250, 255};
    alg_color  fg_disabled{168, 170, 176, 255};
    int32_t    activations = 0;
};

int32_t ALG_CALL image_button_proc(alg_widget* self, int32_t event,
                                   const alg_widget_event_info* info, void* /*user*/) {
    auto* state = static_cast<ImageButtonState*>(alg_widget_user_data(self));
    if (state == nullptr) return 0;

    switch (event) {
        case ALG_WE_INIT:
            state->magic = kImageMagic;
            for (int i = 0; i < ALG_STATE_COUNT; ++i) state->images[i] = nullptr;
            state->states_in_row = 1;
            state->nine_l = state->nine_t = state->nine_r = state->nine_b = 0.0f;
            state->fg_normal = alg_color{240, 244, 250, 255};
            state->fg_disabled = alg_color{168, 170, 176, 255};
            return 1;

        case ALG_WE_ACTIVATE:
            ++state->activations;
            return 1;

        case ALG_WE_PAINT: {
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;

            const int32_t widget_state = alg_widget_get_state(self);
            const int32_t visual = (widget_state >= 0 && widget_state < ALG_STATE_COUNT)
                                       ? widget_state : ALG_STATE_NORMAL;
            const int32_t cells = state->states_in_row > 1 ? state->states_in_row : 1;

            // 两种贴图模式必须分开处理，否则会互相破坏：
            //   精灵图模式（states_in_row > 1）：一张横排图每格一个状态，状态只决定"取第几格"；
            //                                   正常态槽位里放的就是整条横排图，不要换图
            //   每态一图模式（states_in_row == 1）：状态直接选图，缺图才退回正常态图
            // 反例（这次的 bug）：精灵图模式下也走"缺图回退到正常态槽"，回退时把取格索引
            // 一起改成了 0 —— 状态一变悬停反而画回第 1 格。窗口像素断言当场抓到。
            // 图片来源：样式里的 background-image 优先（每态一张），其次是 set_image 设的
            alg_image* image = alg_widget_style_image(self, ALG_STYLE_BACKGROUND_IMAGE, nullptr, visual);
            int32_t cell = visual;
            if (image == nullptr) image = state->images[visual];
            if (image == nullptr && cells == 1) {
                image = state->images[ALG_STATE_NORMAL];
                cell = ALG_STATE_NORMAL;
            }
            if (image == nullptr) image = state->images[ALG_STATE_NORMAL];   // 精灵图模式
            if (image == nullptr) return 0;
            if (cell >= cells) cell = 0;

            const alg_rect body = alg_widget_get_bounds(self);
            const alg_size image_size = alg_image_size(image);
            const float cell_w = (cells > 0) ? image_size.w / static_cast<float>(cells) : image_size.w;
            const alg_rect src{cell * cell_w, 0.0f, cell_w, image_size.h};

            const bool nine_slice = state->nine_l > 0.0f || state->nine_t > 0.0f ||
                                    state->nine_r > 0.0f || state->nine_b > 0.0f;
            if (nine_slice) {
                alg_canvas_draw_image_nine(canvas, image, &body, &src, state->nine_l,
                                           state->nine_t, state->nine_r, state->nine_b, 255);
            } else {
                alg_canvas_draw_image_rect(canvas, image, &body, &src, 255);
            }

            const char* text = alg_widget_get_text(self);
            if (text != nullptr && text[0] != '\0') {
                alg_canvas_draw_text(canvas, self, text, &body,
                                     visual == ALG_STATE_DISABLED ? state->fg_disabled
                                                                  : state->fg_normal,
                                     ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE);
            }
            return 1;
        }

        default:
            return 0;
    }
}

// ---------------------------------------------------------------------------
//  编辑框
//
//  仍然只用公共 ABI：值就放在控件自己的文本里（alg_widget_get_text / alg_widget_set_text），
//  颜色 / 圆角 / 内边距 / 只读 / 密码 / 占位 / 最大长度 / 闪烁周期全部走命名样式属性。
//  于是"把编辑框写进 JSON + CSS"不需要内核或声明式层加任何一行 —— 这是那套设计要证明的事。
//
//  与两个参考库刻意不同的四点：
//    1. 光标按**字符簇**走，不按 wchar_t 也不按字节。XCGUI 的 edit 把每个 wchar_t 当成一格，
//       非 BMP 的 emoji 会被劈成两半（退格一次删掉半个）；这里做不到。
//    2. 控制键（退格/删除/左右/Home/End）走 KeyDown，插入走 TextInput。
//       两件事分开，就不会出现"退格既删字符又被当成字符插进去"的双份处理。
//    3. 光标闪烁用内核的帧调度（alg_widget_request_frame），不自己开 SetTimer/定时器；
//       不聚焦时一帧都不要。
//    4. 密码掩码只在**绘制时**替换：控件里的值始终是明文，alg_widget_get_text 拿到的也是明文。
//       （"取回密码却拿到一串圆点"是很多自绘控件的通病。）
// ---------------------------------------------------------------------------
struct EditBoxState {
    uint32_t magic = 0;
    int32_t  caret_bytes = 0;     ///< 光标：UTF-8 **字节**偏移，永远落在字符簇边界上
    int32_t  caret_phase = 0;     ///< 闪烁相位（毫秒，0..2*半周期）
    int32_t  caret_on = 1;
    float    scroll_x = 0.0f;     ///< 单行横向滚动偏移（光标跑出可视区时用）
    int32_t  focused = 0;         ///< 由 ALG_WE_FOCUS_IN/OUT 维护（绘制与闪烁都看它）
    int32_t  edits = 0;           ///< 真实修改次数（测试断言用）
};

constexpr uint32_t kEditMagic = 0x45444954u;  // 'EDIT'

/// 密码掩码符号：U+2022 BULLET（•）。故意写死 —— 掩码字符不是这个控件要解决的问题，
/// 想换的场合（比如显示 *）也只需要改这一处，而不是再加一个样式属性。
constexpr const char* kMaskGlyph = "\xE2\x80\xA2";

/// 量文本时用的"无上限"宽度：单行编辑框要的是**自然宽度**，
/// 用控件宽度去量会把超出部分裁掉，光标就算到错的地方去了。
constexpr float kMeasureUnbounded = 1.0e6f;

// ---- UTF-8 与字符簇 --------------------------------------------------------
// 这些本来该在内核（src/core/text.*）里，但编辑框是**扩展控件**，不允许碰内核；
// 而按设计，扩展控件用到的能力应该通过公共 ABI 暴露 —— 现在缺的是"测字符簇边界"。
// 与其为它开一个 ABI，不如在这里实现：这段逻辑只有几十行，且不需要任何平台知识。
// （如果将来第二个控件也要它，那就该上移；现在上移等于为一个用户加一层。）

struct CodepointRange { uint32_t first, last; };

/// 会"贴在前一个字符上"的码点：组合记号 / 变体选择符 / 肤色修饰 / 标签字符 / 键帽组合。
/// 这是 UAX #29 的**实用子集**，不是完整实现：覆盖日常能遇到的序列
/// （重音、emoji 变体、ZWJ 连字、肤色、旗帜、键帽），不追求字素断行的完整正确性。
constexpr CodepointRange kExtendRanges[] = {
    {0x0300, 0x036F}, {0x0483, 0x0489}, {0x0591, 0x05BD}, {0x05BF, 0x05BF},
    {0x05C1, 0x05C2}, {0x05C4, 0x05C5}, {0x05C7, 0x05C7}, {0x0610, 0x061A},
    {0x064B, 0x065F}, {0x0670, 0x0670}, {0x06D6, 0x06DC}, {0x06DF, 0x06E4},
    {0x06E7, 0x06E8}, {0x06EA, 0x06ED}, {0x0711, 0x0711}, {0x0730, 0x074A},
    {0x07A6, 0x07B0}, {0x07EB, 0x07F3}, {0x0816, 0x0819}, {0x081B, 0x0823},
    {0x0825, 0x0827}, {0x0829, 0x082D}, {0x0900, 0x0903}, {0x093A, 0x093C},
    {0x0941, 0x0948}, {0x094D, 0x094D}, {0x0951, 0x0957}, {0x0962, 0x0963},
    {0x0E31, 0x0E31}, {0x0E34, 0x0E3A}, {0x0E47, 0x0E4E}, {0x0EB1, 0x0EB1},
    {0x0EB4, 0x0EBC}, {0x0EC8, 0x0ECD}, {0x1AB0, 0x1AFF}, {0x1DC0, 0x1DFF},
    {0x20D0, 0x20F0}, {0x20E3, 0x20E3}, {0xFE00, 0xFE0F}, {0xFE20, 0xFE2F},
    {0x1F3FB, 0x1F3FF}, {0xE0020, 0xE007F}, {0xE0100, 0xE01EF},
};

bool is_extend_codepoint(uint32_t cp) {
    for (const CodepointRange& r : kExtendRanges) {
        if (cp >= r.first && cp <= r.last) return true;
    }
    return false;
}

/// 区域指示符（U+1F1E6..U+1F1FF）：两个连在一起才是一面旗 🇨🇳 —— 算**一个**簇
bool is_regional_indicator(uint32_t cp) { return cp >= 0x1F1E6u && cp <= 0x1F1FFu; }

/// 下一个码点边界（非法首字节按 1 字节走，绝不吞掉后面的内容）
size_t next_codepoint(std::string_view s, size_t i) {
    if (i >= s.size()) return s.size();
    const unsigned char lead = static_cast<unsigned char>(s[i]);
    size_t n = 1;
    if ((lead & 0xE0u) == 0xC0u) n = 2;
    else if ((lead & 0xF0u) == 0xE0u) n = 3;
    else if ((lead & 0xF8u) == 0xF0u) n = 4;
    const size_t j = i + n;
    return j > s.size() ? s.size() : j;
}

/// 上一个码点边界（从续字节往回退到首字节）
size_t prev_codepoint(std::string_view s, size_t i) {
    if (i == 0) return 0;
    size_t j = i - 1;
    while (j > 0 && (static_cast<unsigned char>(s[j]) & 0xC0u) == 0x80u) --j;
    return j;
}

uint32_t decode_codepoint(std::string_view s, size_t i) {
    const unsigned char b0 = static_cast<unsigned char>(s[i]);
    const size_t n = next_codepoint(s, i) - i;
    if (n == 1) return b0;
    static const uint32_t kLeadMask[5] = {0u, 0x7Fu, 0x1Fu, 0x0Fu, 0x07u};
    uint32_t cp = b0 & kLeadMask[n];
    for (size_t k = 1; k < n; ++k) {
        const unsigned char b = static_cast<unsigned char>(s[i + k]);
        if ((b & 0xC0u) != 0x80u) return 0xFFFDu;      // 非法序列：当替换符，不猜
        cp = (cp << 6) | (b & 0x3Fu);
    }
    return cp;
}

/// 从 pos 前进**一个字符簇**
size_t cluster_next(std::string_view s, size_t pos) {
    if (pos >= s.size()) return s.size();
    size_t i = next_codepoint(s, pos);
    const uint32_t base = decode_codepoint(s, pos);

    if (is_regional_indicator(base)) {              // 旗帜：两个 RI 一起走
        if (i < s.size()) {
            const size_t j = next_codepoint(s, i);
            if (is_regional_indicator(decode_codepoint(s, i))) return j;
        }
        return i;
    }
    for (;;) {
        if (i >= s.size()) break;
        const uint32_t cp = decode_codepoint(s, i);
        if (is_extend_codepoint(cp)) { i = next_codepoint(s, i); continue; }
        if (cp == 0x200Du) {                        // ZWJ：把下一个基字符一起吞进来
            i = next_codepoint(s, i);
            if (i >= s.size()) break;
            i = next_codepoint(s, i);
            continue;                               // 后面还可能再跟附加记号/ZMJ
        }
        break;
    }
    return i;
}

/// 从 pos 后退**一个字符簇**。
/// 判据是"刚退到的这个码点是不是附加在别人身上的"，而不是"前一个是不是附加的" ——
/// 一开始写成后者，肤色修饰就漏了（👍🏽 退格只删掉肤色，留下 👍，正好是要避免的劈半）。
size_t cluster_prev(std::string_view s, size_t pos) {
    if (pos == 0) return 0;
    size_t i = prev_codepoint(s, pos);
    bool paired_ri = false;
    for (;;) {
        const uint32_t cur = decode_codepoint(s, i);
        if (cur == 0x200Du || is_extend_codepoint(cur)) {
            // ZWJ 与附加字符都属于**前面**那个基字符 → 继续往前
            if (i == 0) break;
            i = prev_codepoint(s, i);
            continue;
        }
        if (i == 0) break;
        const size_t before = prev_codepoint(s, i);
        const uint32_t prev = decode_codepoint(s, before);
        if (prev == 0x200Du) {                  // 前面是 ZWJ：它把 cur 连到了更前面
            i = before;
            continue;
        }
        if (is_regional_indicator(cur) && !paired_ri && is_regional_indicator(prev)) {
            paired_ri = true;                   // 旗帜只配对一次，避免整串 RI 连成一块
            i = before;
            continue;
        }
        break;
    }
    return i;
}

/// 文本里有多少个字符簇
int32_t cluster_count(std::string_view s) {
    int32_t count = 0;
    for (size_t i = 0; i < s.size();) {
        i = cluster_next(s, i);
        ++count;
    }
    return count;
}

/// bytes 之前有多少个字符簇（= 光标在第几个簇）
int32_t clusters_before(std::string_view s, size_t bytes) {
    if (bytes > s.size()) bytes = s.size();
    int32_t count = 0;
    for (size_t i = 0; i < bytes;) {
        i = cluster_next(s, i);
        ++count;
    }
    return count;
}

/// 第 index 个簇的字节偏移（越界时夹到两端）
size_t bytes_of_cluster(std::string_view s, int32_t index) {
    size_t i = 0;
    for (int32_t n = 0; n < index && i < s.size(); ++n) i = cluster_next(s, i);
    return i;
}

/// 把字节偏移夹回"簇边界之内"。外部用 alg_widget_set_text 换掉文本（含 JSON 里的 text）
/// 之后，控件里存的光标可能落在中间或越界 —— 每次用之前都夹一次，比到处同步可靠。
size_t clamp_caret(std::string_view s, size_t pos) {
    if (pos >= s.size()) return s.size();
    // 落在续字节中间就往回退到首字节，再退到簇边界
    size_t i = pos;
    while (i > 0 && (static_cast<unsigned char>(s[i]) & 0xC0u) == 0x80u) --i;
    size_t cluster = 0;
    while (cluster < s.size() && cluster < i) cluster = cluster_next(s, cluster);
    return cluster;
}

// ---- 样式属性读取 ----------------------------------------------------------

std::string widget_text(alg_widget* widget) {
    const char* text = alg_widget_get_text(widget);
    return text != nullptr ? std::string(text) : std::string();
}

int32_t style_flag(alg_widget* widget, const char* name) {
    return alg_widget_style_number(widget, name, 0.0f, ALG_STYLE_ANY_STATE) != 0.0f ? 1 : 0;
}

/// 编辑框缺省配色（样式表没写时才用）。深色系，与 demo 的窗口背景配套。
constexpr alg_color kEditBg[ALG_STATE_COUNT] = {
    {30, 33, 40, 255}, {38, 42, 51, 255}, {26, 28, 34, 255},
    {30, 33, 40, 255}, {22, 23, 27, 255}, {34, 38, 47, 255},
};
constexpr alg_color kEditBorder[ALG_STATE_COUNT] = {
    {62, 67, 78, 255}, {92, 100, 116, 255}, {62, 67, 78, 255},
    {62, 67, 78, 255}, {40, 42, 48, 255}, {96, 150, 220, 255},
};
constexpr alg_color kEditFg[ALG_STATE_COUNT] = {
    {232, 236, 244, 255}, {240, 244, 250, 255}, {232, 236, 244, 255},
    {232, 236, 244, 255}, {122, 126, 134, 255}, {240, 244, 250, 255},
};
constexpr alg_color kPlaceholderFg = {128, 134, 148, 255};

int32_t edit_slot(alg_widget* widget) {
    const int32_t state = alg_widget_get_state(widget);
    return (state >= 0 && state < ALG_STATE_COUNT) ? state : ALG_STATE_NORMAL;
}

int32_t edit_blink_ms(alg_widget* widget) {
    const float ms = alg_widget_style_number(widget, ALGUI_STYLE_CARET_BLINK, 500.0f,
                                             ALG_STYLE_ANY_STATE);
    if (ms <= 1.0f) return 0;                 // 0 = 常亮（也就不用帧调度）
    return static_cast<int32_t>(ms + 0.5f);
}

void edit_touch(alg_widget* widget, EditBoxState* state) {
    // 任何真实修改都让光标立刻可见（否则刚敲完字光标正好在"灭"的相位，看起来像卡了）
    state->caret_phase = 0;
    state->caret_on = 1;
    alg_widget_invalidate(widget);
}

int32_t edit_insert(alg_widget* widget, EditBoxState* state, const char* utf8) {
    if (utf8 == nullptr || utf8[0] == '\0') return 0;
    if (style_flag(widget, ALGUI_STYLE_READONLY)) return 1;   // 认领但不动：字符不该跑到别处

    std::string text = widget_text(widget);
    const size_t caret = clamp_caret(text, static_cast<size_t>(state->caret_bytes));

    // 单行框：换行/制表这类控制字符不进文本（粘贴多行文本时这里会把它们剃掉）
    const std::string_view incoming(utf8);
    std::string insert;
    for (size_t i = 0; i < incoming.size();) {
        const size_t next = next_codepoint(incoming, i);
        const uint32_t cp = decode_codepoint(incoming, i);
        if (cp >= 0x20u && cp != 0x7Fu) insert.append(incoming.substr(i, next - i));
        i = next;
    }
    if (insert.empty()) return 1;

    // 最大长度按**字符簇**算，而且要按整簇截断：宁可少插一个，也不能插进半个簇
    const float limit_raw = alg_widget_style_number(widget, ALGUI_STYLE_MAX_LENGTH, 0.0f,
                                                    ALG_STYLE_ANY_STATE);
    if (limit_raw >= 1.0f) {
        const int32_t room = static_cast<int32_t>(limit_raw + 0.5f) - cluster_count(text);
        if (room <= 0) return 1;
        int32_t taken = 0;
        size_t cut = 0;
        while (cut < insert.size() && taken < room) {
            cut = cluster_next(insert, cut);
            ++taken;
        }
        insert.resize(cut);
    }

    text.insert(caret, insert);
    alg_widget_set_text(widget, text.c_str());
    state->caret_bytes = static_cast<int32_t>(caret + insert.size());
    ++state->edits;
    edit_touch(widget, state);
    return 1;
}

int32_t edit_key(alg_widget* widget, EditBoxState* state, const alg_widget_event_info* info) {
    const bool readonly = style_flag(widget, ALGUI_STYLE_READONLY) != 0;
    std::string text = widget_text(widget);
    size_t caret = clamp_caret(text, static_cast<size_t>(state->caret_bytes));

    switch (info->key) {
        case ALG_KEY_LEFT:
            caret = cluster_prev(text, caret);
            break;
        case ALG_KEY_RIGHT:
            caret = cluster_next(text, caret);
            break;
        case ALG_KEY_HOME:
            caret = 0;
            break;
        case ALG_KEY_END:
            caret = text.size();
            break;
        case ALG_KEY_BACKSPACE: {
            if (readonly || caret == 0) return 1;
            const size_t from = cluster_prev(text, caret);
            text.erase(from, caret - from);
            caret = from;
            alg_widget_set_text(widget, text.c_str());
            ++state->edits;
            break;
        }
        case ALG_KEY_DELETE: {
            if (readonly) return 1;
            const size_t to = cluster_next(text, caret);
            if (to <= caret) return 1;
            text.erase(caret, to - caret);
            alg_widget_set_text(widget, text.c_str());
            ++state->edits;
            break;
        }
        // 空格/回车必须**认领**：窗口的默认逻辑会把它们当成"激活按钮"。
        // 这里什么都不做（空格由 TEXT_INPUT 插进来，单行框的回车不换行）。
        case ALG_KEY_SPACE:
        case ALG_KEY_ENTER:
            return 1;
        // Escape 刻意放行：让窗口的默认行为（清焦点）生效，用户才有"退出编辑"的路
        default:
            return 0;                       // 含 Tab：放行 → 走焦点导航
    }

    state->caret_bytes = static_cast<int32_t>(caret);
    edit_touch(widget, state);
    return 1;
}

int32_t edit_paint(alg_widget* widget, EditBoxState* state, alg_canvas* canvas) {
    if (canvas == nullptr) return 0;

    const int32_t slot = edit_slot(widget);
    const alg_rect body = alg_widget_get_bounds(widget);
    const alg_color bg = alg_widget_style_color(widget, ALG_STYLE_BACKGROUND, kEditBg[slot], slot);
    const alg_color fg = alg_widget_style_color(widget, ALG_STYLE_TEXT_COLOR, kEditFg[slot], slot);
    const alg_color border =
        alg_widget_style_color(widget, ALG_STYLE_BORDER_COLOR, kEditBorder[slot], slot);
    const float radius =
        alg_widget_style_number(widget, ALG_STYLE_BORDER_RADIUS, 6.0f, ALG_STYLE_ANY_STATE);
    const float border_w =
        alg_widget_style_number(widget, ALG_STYLE_BORDER_WIDTH, 1.0f, ALG_STYLE_ANY_STATE);
    const float pad_x =
        alg_widget_style_number(widget, ALG_STYLE_PADDING_X, 10.0f, ALG_STYLE_ANY_STATE);
    const float pad_y =
        alg_widget_style_number(widget, ALG_STYLE_PADDING_Y, 6.0f, ALG_STYLE_ANY_STATE);

    alg_canvas_fill_round_rect(canvas, &body, radius, bg);
    if (border_w > 0.0f && border.a > 0) {
        alg_canvas_stroke_round_rect(canvas, &body, radius, border, border_w);
    }

    alg_rect inner{body.x + pad_x, body.y + pad_y, body.w - pad_x * 2.0f, body.h - pad_y * 2.0f};
    if (inner.w < 1.0f) inner.w = 1.0f;
    if (inner.h < 1.0f) inner.h = 1.0f;

    const std::string text = widget_text(widget);
    const size_t caret = clamp_caret(text, static_cast<size_t>(state->caret_bytes));
    state->caret_bytes = static_cast<int32_t>(caret);

    const bool password = style_flag(widget, ALGUI_STYLE_PASSWORD) != 0;
    const char* placeholder =
        alg_widget_style_string(widget, ALGUI_STYLE_PLACEHOLDER, "", ALG_STYLE_ANY_STATE);

    // 显示串与"光标之前那一段"：密码模式下按**簇数**换成掩码符号，
    // 一个簇一个符号 —— 所以 emoji 密码也只是"一个圆点"，不会变成两个
    std::string display;
    std::string prefix;
    if (password) {
        const int32_t total = cluster_count(text);
        for (int32_t i = 0; i < total; ++i) display += kMaskGlyph;
        const int32_t before = clusters_before(text, caret);
        for (int32_t i = 0; i < before; ++i) prefix += kMaskGlyph;
    } else {
        display = text;
        prefix.assign(text, 0, caret);
    }

    const alg_size prefix_size =
        alg_canvas_measure_text(canvas, widget, prefix.c_str(), kMeasureUnbounded);
    float caret_x = inner.x - state->scroll_x + prefix_size.w;

    // 单行横向滚动：光标跑出可视区就把它拉回来（只需要一个偏移量，不做真正的视口）
    const float right_limit = inner.x + inner.w - 1.5f;
    if (caret_x > right_limit) state->scroll_x += caret_x - right_limit;
    if (caret_x < inner.x) state->scroll_x -= inner.x - caret_x;
    if (state->scroll_x < 0.0f) state->scroll_x = 0.0f;
    caret_x = inner.x - state->scroll_x + prefix_size.w;

    const bool show_placeholder =
        !password && text.empty() && placeholder != nullptr && placeholder[0] != '\0';
    const char* drawing = show_placeholder ? placeholder : display.c_str();

    // 裁到圆角内：文本滚动出去的部分不能画到框外（涟漪那次踩过的同一类问题）
    alg_canvas_push_clip_round_rect(canvas, &body, radius);
    if (drawing[0] != '\0') {
        const alg_size size = alg_canvas_measure_text(canvas, widget, drawing, kMeasureUnbounded);
        const alg_rect text_rect{inner.x - state->scroll_x, inner.y, size.w + 2.0f, inner.h};
        const alg_color color =
            show_placeholder
                ? alg_widget_style_color(widget, ALGUI_STYLE_PLACEHOLDER_COLOR, kPlaceholderFg, slot)
                : fg;
        alg_canvas_draw_text(canvas, widget, drawing, &text_rect, color, ALG_ALIGN_LEFT,
                             ALG_VALIGN_MIDDLE);
    }
    if (state->focused && state->caret_on) {
        const alg_color caret_color =
            alg_widget_style_color(widget, ALGUI_STYLE_CARET_COLOR, fg, slot);
        const alg_rect caret_rect{caret_x, inner.y, 1.5f, inner.h};
        alg_canvas_fill_rect(canvas, &caret_rect, caret_color);
    }
    alg_canvas_pop_clip(canvas);
    return 1;
}

int32_t ALG_CALL edit_box_proc(alg_widget* self, int32_t event,
                               const alg_widget_event_info* info, void* /*user*/) {
    auto* state = static_cast<EditBoxState*>(alg_widget_user_data(self));
    if (state == nullptr) return 0;

    switch (event) {
        case ALG_WE_INIT:
            state->magic = kEditMagic;
            state->caret_bytes = 0;
            state->caret_phase = 0;
            state->caret_on = 1;
            state->scroll_x = 0.0f;
            state->focused = 0;
            state->edits = 0;
            // 光标形状：编辑框里是文本光标（I 型），不是手型
            alg_widget_set_cursor(self, ALG_CURSOR_TEXT);
            return 1;

        case ALG_WE_FOCUS_IN:
            state->focused = 1;
            state->caret_phase = 0;              // 一聚焦就先把光标点亮
            state->caret_on = 1;
            alg_widget_request_frame(self, 16.0f);   // 闪烁的帧时钟由此开始
            alg_widget_invalidate(self);
            return 1;

        case ALG_WE_FOCUS_OUT:
            state->focused = 0;
            state->caret_on = 1;                 // 下次聚焦时从"亮"开始
            alg_widget_invalidate(self);
            return 1;                            // tick 下一轮就会返回 0 → 帧时钟停下

        case ALG_WE_KEY_DOWN:
            return edit_key(self, state, info);

        case ALG_WE_TEXT_INPUT:
            return edit_insert(self, state, info->text_utf8);

        case ALG_WE_TICK: {
            if (!state->focused) return 0;        // 不聚焦 = 一帧都不要
            const int32_t half = edit_blink_ms(self);
            if (half <= 0) return 0;              // caret-blink: 0 → 常亮，也不需要帧
            state->caret_phase += static_cast<int32_t>(info->delta + 0.5f);
            const int32_t period = half * 2;
            if (state->caret_phase >= period) state->caret_phase %= period;
            state->caret_on = state->caret_phase < half ? 1 : 0;
            // 返回非 0 → 窗口续帧，并且把本控件矩形并进脏区（闪烁重绘就是靠这条）
            return 1;
        }

        case ALG_WE_PAINT:
            return edit_paint(self, state, info->canvas);

        default:
            return 0;
    }
}

// ===========================================================================
//  第二批扩展控件：复选 / 开关 / 进度条 / 滑块 / 分组框
//
//  对齐 ExDUIR 的 CheckBox / Switch / ProgressBar / SliderBar / GroupBox
//  （它们都是用同一个"自绘对象 + proc"模型写的），但三件事按 AlGUI 的规矩来：
//    * 外观与行为参数全部走**命名样式属性** → CSS 能配、JSON 能建（ExDUIR 是结构体字段
//      + 属性列表 + offset 直写）
//    * 状态配色用内核已有的**状态槽**（EX: 开关"开"就是 :checked 那一格）→ 不需要
//      "image_leave/stay/down/check/disable" 那种属性名爆炸
//    * 值不私有：滑块的值也放在样式属性里（`slider-value`），于是 CSS 能设初值、JSON 能写
// ===========================================================================

// ---- 这一批共用的小工具 ----------------------------------------------------

float style_num(alg_widget* widget, const char* name, float fallback) {
    return alg_widget_style_number(widget, name, fallback, ALG_STYLE_ANY_STATE);
}

bool style_on(alg_widget* widget, const char* name, bool fallback) {
    return alg_widget_style_number(widget, name, fallback ? 1.0f : 0.0f, ALG_STYLE_ANY_STATE) != 0.0f;
}

float clamp_float(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

/// 两个颜色按 t 线性混合（开关的轨道色渐变用它 —— ExDUIR 是叠一层 alpha，本质一样）
alg_color blend_color(alg_color a, alg_color b, float t) {
    const float k = clamp_float(t, 0.0f, 1.0f);
    auto mix = [k](uint8_t x, uint8_t y) {
        return static_cast<uint8_t>(static_cast<float>(x) + (static_cast<float>(y) - static_cast<float>(x)) * k + 0.5f);
    };
    return alg_color{mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b), mix(a.a, b.a)};
}

/// 圆角矩形"内缩"（滑块轨道 / 开关轨道的几何都靠它）
alg_rect shrink_rect(const alg_rect& r, float dx, float dy) {
    return alg_rect{r.x + dx, r.y + dy, r.w - dx * 2.0f, r.h - dy * 2.0f};
}

/// 把"两段折线"（勾号）变成可填充的多边形：外侧三个点 + 内侧三个点。
/// 折线在**归一化坐标**（0..1，y 向下）里定义，再乘以方框尺寸 —— 勾号随方框缩放，
/// 与 ExDUIR 那种贴一张勾图的做法不同：这里没有素材，任意 DPI 都清晰。
int tick_polygon(const alg_rect& box, int32_t& out_count, alg_point out[6], float stroke_points) {
    const float ax = 0.20f, ay = 0.50f;      // 起笔
    const float bx = 0.42f, by = 0.70f;      // 拐点
    const float cx = 0.80f, cy = 0.28f;      // 末端（长臂朝右上）
    const float half = stroke_points * 0.5f;

    auto normal = [](float dx, float dy, float half_width) {
        const float len = std::sqrt(dx * dx + dy * dy);
        if (len <= 0.0001f) return alg_point{0.0f, 0.0f};
        return alg_point{-dy / len * half_width, dx / len * half_width};
    };
    const alg_point n1 = normal(bx - ax, by - ay, half);
    const alg_point n2 = normal(cx - bx, cy - by, half);

    const alg_point local[6] = {
        {ax + n1.x, ay + n1.y}, {bx + n1.x, by + n1.y}, {cx + n2.x, cy + n2.y},
        {cx - n2.x, cy - n2.y}, {bx - n2.x, by - n2.y}, {ax - n1.x, ay - n1.y},
    };
    for (int i = 0; i < 6; ++i) {
        out[i].x = box.x + local[i].x * box.w;
        out[i].y = box.y + local[i].y * box.h;
    }
    out_count = 6;
    return 6;
}

// ---- 复选框（对齐 ExDUIR CheckBox）----------------------------------------
//  勾选状态用**内核**的 checked（`Widget::activate()` 自己会翻转），所以这里只管画。
//  差别记一笔：ExDUIR 的 CheckBox 把方框画在**右边**（`rcBlock.left = uWidth - uHeight`），
//  Windows / 易语言 的选择框在左边 —— 这里默认左边，用 `check-side: 1` 可以切成 ExDUIR 那种。
struct CheckBoxState { uint32_t magic = 0; };

constexpr uint32_t kCheckMagic = 0x43484B42u;  // 'CHKB'

constexpr alg_color kCheckBgOn      = {46, 134, 96, 255};
constexpr alg_color kCheckBorderOff = {110, 116, 130, 255};
constexpr alg_color kCheckBorderOn  = {46, 134, 96, 255};
constexpr alg_color kCheckTick      = {255, 255, 255, 255};

int32_t ALG_CALL check_box_proc(alg_widget* self, int32_t event,
                                const alg_widget_event_info* info, void* /*user*/) {
    auto* state = static_cast<CheckBoxState*>(alg_widget_user_data(self));
    if (state == nullptr) return 0;

    switch (event) {
        case ALG_WE_INIT:
            state->magic = kCheckMagic;
            // 勾选 = 内核的可选中态：翻转、焦点、空格/回车激活都由内核负责
            alg_button_set_checkable(self, 1);
            return 1;

        case ALG_WE_PAINT: {
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;

            const int32_t slot = edit_slot(self);
            const alg_rect body = alg_widget_get_bounds(self);
            const float pad = style_num(self, ALG_STYLE_PADDING_X, 4.0f);
            const float wanted = style_num(self, ALGUI_STYLE_INDICATOR_SIZE, 0.0f);
            float side = wanted > 0.0f ? wanted : body.h - pad * 2.0f;
            if (side > 20.0f) side = 20.0f;
            if (side < 8.0f) side = 8.0f;

            const bool on_right = style_on(self, ALGUI_STYLE_CHECK_SIDE, false);
            alg_rect box{};
            box.w = side;
            box.h = side;
            box.x = on_right ? body.x + body.w - pad - side : body.x + pad;
            box.y = body.y + (body.h - side) * 0.5f;

            const int32_t is_checked = alg_button_is_checked(self);
            const float radius = style_num(self, ALG_STYLE_BORDER_RADIUS, 4.0f);
            const float border_w = style_num(self, ALG_STYLE_BORDER_WIDTH, 2.0f);
            const alg_color bg = alg_widget_style_color(
                self, ALG_STYLE_BACKGROUND, is_checked ? kCheckBgOn : alg_color{0, 0, 0, 0}, slot);
            const alg_color border = alg_widget_style_color(
                self, ALG_STYLE_BORDER_COLOR, is_checked ? kCheckBorderOn : kCheckBorderOff, slot);

            if (bg.a > 0) alg_canvas_fill_round_rect(canvas, &box, radius, bg);
            if (border.a > 0 && border_w > 0.0f) {
                alg_canvas_stroke_round_rect(canvas, &box, radius, border, border_w);
            }
            if (is_checked) {
                alg_point tick[6];
                int32_t count = 0;
                tick_polygon(box, count, tick, 0.16f);
                const alg_color tick_color = alg_widget_style_color(
                    self, ALGUI_STYLE_CHECK_COLOR, kCheckTick, slot);
                alg_canvas_fill_polygon(canvas, tick, count, tick_color);
            }

            const char* text = alg_widget_get_text(self);
            if (text != nullptr && text[0] != '\0') {
                const alg_color fg = alg_widget_style_color(self, ALG_STYLE_TEXT_COLOR,
                                                           alg_color{232, 236, 244, 255}, slot);
                const float gap = 8.0f;
                alg_rect text_rect = body;
                if (on_right) {
                    text_rect.x = body.x + pad;
                    text_rect.w = box.x - gap - text_rect.x;
                } else {
                    text_rect.x = box.x + side + gap;
                    text_rect.w = body.x + body.w - pad - text_rect.x;
                }
                if (text_rect.w > 0.0f) {
                    alg_canvas_draw_text(canvas, self, text, &text_rect, fg, ALG_ALIGN_LEFT,
                                         ALG_VALIGN_MIDDLE);
                }
            }
            return 1;
        }

        default:
            return 0;
    }
}

// ---- 开关（对齐 ExDUIR Switch）--------------------------------------------
//  ExDUIR 用一个 0..100 的 `nProgress` **同时**驱动轨道色渐变与滑块位移（见 _switch_paint）：
//  这里照抄这个思路 —— 一个 0..1 的动画量既混色又定位，不会出现"颜色到了、滑块还没到"。
//  不同的是动画时钟：那边是自己 SetTimer 推进度，这里用内核的 `request_frame`（不聚焦也停）。
struct SwitchState {
    uint32_t magic = 0;
    float    anim = 0.0f;        ///< 0 = 关，1 = 开（含缓动的视觉量）
    int32_t  animating = 0;
};

constexpr uint32_t kSwitchMagic = 0x53574954u;  // 'SWIT'

constexpr alg_color kSwitchOff     = {74, 79, 92, 255};
constexpr alg_color kSwitchOn      = {46, 134, 96, 255};
constexpr alg_color kSwitchThumb   = {245, 246, 250, 255};

int32_t ALG_CALL switch_proc(alg_widget* self, int32_t event,
                             const alg_widget_event_info* info, void* /*user*/) {
    auto* state = static_cast<SwitchState*>(alg_widget_user_data(self));
    if (state == nullptr) return 0;

    switch (event) {
        case ALG_WE_INIT:
            state->magic = kSwitchMagic;
            state->anim = alg_button_is_checked(self) ? 1.0f : 0.0f;
            state->animating = 0;
            alg_button_set_checkable(self, 1);
            return 1;

        case ALG_WE_ACTIVATE: {
            state->animating = 1;
            alg_widget_request_frame(self, 16.0f);   // 帧时钟只在这时候要
            return 1;
        }

        case ALG_WE_TICK: {
            // 目标就是**逻辑值**（checked），不是"上次绘制时记下的目标"：
            // 第一版把目标同步放在 PAINT 里，于是"没绘制过就 tick"时动画启动不了
            // （无头测试当场抓到：那条路径在真窗口里恰好总是先绘制，所以很容易蒙混过关）。
            const float target = alg_button_is_checked(self) ? 1.0f : 0.0f;
            if (state->anim == target) {
                state->animating = 0;
                return 0;                                // 到位了：不再要帧
            }
            state->animating = 1;
            const float duration = style_num(self, ALGUI_STYLE_SWITCH_DURATION, 160.0f);
            const float step = info->delta / (duration > 1.0f ? duration : 1.0f);
            if (state->anim < target) {
                state->anim = clamp_float(state->anim + step, 0.0f, target);
            } else {
                state->anim = clamp_float(state->anim - step, target, 1.0f);
            }
            return state->anim != target ? 1 : 0;
        }

        case ALG_WE_PAINT: {
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;

            const int32_t slot = edit_slot(self);
            const alg_rect body = alg_widget_get_bounds(self);

            // 程序化改的 checked（algui_switch_set_on / JSON）也要动起来：不靠调用方记得要帧
            const float target = alg_button_is_checked(self) ? 1.0f : 0.0f;
            if (!state->animating && state->anim != target) {
                state->animating = 1;
                alg_widget_request_frame(self, 16.0f);
            }

            const float t = alg_easing_out_cubic(state->anim);
            const float pad = style_num(self, ALG_STYLE_PADDING_X, 3.0f);
            const float radius = style_num(self, ALG_STYLE_BORDER_RADIUS, body.h * 0.5f);
            const float border_w = style_num(self, ALG_STYLE_BORDER_WIDTH, 0.0f);

            const alg_color off = alg_widget_style_color(self, ALG_STYLE_BACKGROUND, kSwitchOff,
                                                         ALG_STATE_NORMAL);
            const alg_color on = alg_widget_style_color(self, ALG_STYLE_BACKGROUND, kSwitchOn,
                                                        ALG_STATE_CHECKED);
            const alg_color track = blend_color(off, on, t);

            alg_canvas_fill_round_rect(canvas, &body, radius, track);
            if (border_w > 0.0f) {
                const alg_color border = alg_widget_style_color(
                    self, ALG_STYLE_BORDER_COLOR, alg_color{0, 0, 0, 0}, slot);
                if (border.a > 0) {
                    alg_canvas_stroke_round_rect(canvas, &body, radius, border, border_w);
                }
            }

            float side = body.h - pad * 2.0f;
            if (side > body.w * 0.5f) side = body.w * 0.5f;
            if (side < 4.0f) side = 4.0f;
            const float travel = body.w - side - pad * 2.0f;
            const float knob_x = body.x + pad + (travel > 0.0f ? travel * t : 0.0f);

            const alg_color thumb = alg_widget_style_color(self, ALGUI_STYLE_THUMB_COLOR,
                                                          kSwitchThumb, slot);
            alg_rect knob{knob_x, body.y + (body.h - side) * 0.5f, side, side};
            alg_canvas_fill_ellipse(canvas, &knob, thumb);
            return 1;
        }

        default:
            return 0;
    }
}

// ---- 进度条（对齐 ExDUIR ProgressBar）------------------------------------
//  ExDUIR：圆角底 + 圆角前景 + 居中百分比文字，POS/RANGE/RADIUS/方向。这里换成
//  `progress`（0..1 的样式属性）+ 方向 + 是否显示百分比 —— 于是 CSS 里写 `progress: 0.6` 就行。
struct ProgressBarState { uint32_t magic = 0; };

constexpr uint32_t kProgressMagic = 0x50524752u;  // 'PRGR'

constexpr alg_color kProgressTrack = {58, 62, 74, 255};
constexpr alg_color kProgressFill  = {62, 130, 214, 255};

void progress_fill_rect(const alg_rect& body, float ratio, bool vertical, alg_rect& out) {
    const float r = clamp_float(ratio, 0.0f, 1.0f);
    if (vertical) {
        out = alg_rect{body.x, body.y + body.h * (1.0f - r), body.w, body.h * r};
    } else {
        out = alg_rect{body.x, body.y, body.w * r, body.h};
    }
}

int32_t ALG_CALL progress_bar_proc(alg_widget* self, int32_t event,
                                   const alg_widget_event_info* info, void* /*user*/) {
    auto* state = static_cast<ProgressBarState*>(alg_widget_user_data(self));
    if (state == nullptr) return 0;

    switch (event) {
        case ALG_WE_INIT:
            state->magic = kProgressMagic;
            return 1;

        case ALG_WE_PAINT: {
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;

            const int32_t slot = edit_slot(self);
            const alg_rect body = alg_widget_get_bounds(self);
            const float radius = style_num(self, ALG_STYLE_BORDER_RADIUS, 8.0f);
            const bool vertical = style_on(self, ALGUI_STYLE_ORIENTATION, false);
            const float ratio = clamp_float(style_num(self, ALGUI_STYLE_PROGRESS, 0.0f), 0.0f, 1.0f);

            const alg_color track = alg_widget_style_color(self, ALG_STYLE_BACKGROUND, kProgressTrack,
                                                          slot);
            alg_canvas_fill_round_rect(canvas, &body, radius, track);

            alg_rect fill{};
            progress_fill_rect(body, ratio, vertical, fill);
            if (fill.w > 0.5f && fill.h > 0.5f) {
                // 圆角要按细的那一侧夹一下：进度很小时，宽 3px 的块套 8px 圆角会画成怪形状
                float fill_radius = radius;
                const float limit = (vertical ? fill.w : fill.h) * 0.5f;
                if (fill_radius > limit) fill_radius = limit;
                const float along = (vertical ? fill.h : fill.w) * 0.5f;
                if (fill_radius > along) fill_radius = along;
                const alg_color color = alg_widget_style_color(self, ALGUI_STYLE_PROGRESS_COLOR,
                                                              kProgressFill, slot);
                alg_canvas_fill_round_rect(canvas, &fill, fill_radius, color);
            }

            if (style_on(self, ALGUI_STYLE_PROGRESS_TEXT, true)) {
                char label[16];
                const int percent = static_cast<int>(ratio * 100.0f + 0.5f);
                std::snprintf(label, sizeof(label), "%d%%", percent);
                const alg_color fg = alg_widget_style_color(self, ALG_STYLE_TEXT_COLOR,
                                                           alg_color{240, 244, 250, 255}, slot);
                alg_canvas_draw_text(canvas, self, label, &body, fg, ALG_ALIGN_CENTER,
                                     ALG_VALIGN_MIDDLE);
            }
            return 1;
        }

        default:
            return 0;
    }
}

// ---- 滑块（对齐 ExDUIR SliderBar）-----------------------------------------
//  ExDUIR：MIN/MAX/POS/BLOCK_SIZE/方向/滚轮调节，拖动靠"按下期间持续收到 mousemove"。
//  这里值的来源是样式属性 `slider-value`（CSS/JSON 都能设初值），交互补齐：
//    * 按下即跳到点击位置（与 ExDUIR 一致）
//    * 按下期间持续跟随 —— 靠内核新增的"**指针捕获**"（Win32 SetCapture 语义）：
//      没有它，指针一拖出轨道就断线，拖拽控件根本不能用
//    * 键盘 ←/→/↑/↓ 按 `slider-step` 调、Home/End 到两端（ExDUIR 只有滚轮）
//    * 值真的变了才回调（不是"按了多少次键"）
struct SliderState {
    uint32_t magic = 0;
    int32_t  dragging = 0;
    algui_slider_change_fn on_change = nullptr;
    void*    user = nullptr;
};

constexpr uint32_t kSliderMagic = 0x534C4452u;  // 'SLDR'

constexpr alg_color kSliderTrack = {58, 62, 74, 255};
constexpr alg_color kSliderFill  = {62, 130, 214, 255};
constexpr alg_color kSliderThumb = {236, 240, 248, 255};

float slider_min(alg_widget* widget) { return style_num(widget, ALGUI_STYLE_SLIDER_MIN, 0.0f); }
float slider_max(alg_widget* widget) {
    const float hi = style_num(widget, ALGUI_STYLE_SLIDER_MAX, 100.0f);
    const float lo = slider_min(widget);
    return hi > lo ? hi : lo + 1.0f;                 // 上限非法时给一个安全区间，不做除零
}
float slider_value(alg_widget* widget) {
    return clamp_float(style_num(widget, ALGUI_STYLE_SLIDER_VALUE, 0.0f), slider_min(widget),
                       slider_max(widget));
}

void slider_commit(alg_widget* widget, SliderState* state, float value) {
    const float clamped = clamp_float(value, slider_min(widget), slider_max(widget));
    if (clamped == slider_value(widget)) return;      // 值没变：不写属性、不重绘、不回调
    alg_widget_set_style_number(widget, ALGUI_STYLE_SLIDER_VALUE, clamped, ALG_STYLE_ANY_STATE);
    if (state->on_change != nullptr) state->on_change(widget, clamped, state->user);
}

/// 滑块轨道 + 手柄的几何：控件内**居中**的一条细轨道，手柄直径默认取控件高度
void slider_geometry(alg_widget* widget, alg_rect& track, float& thumb_side, float& ratio) {
    const alg_rect body = alg_widget_get_bounds(widget);
    const bool vertical = style_on(widget, ALGUI_STYLE_ORIENTATION, false);
    float thumb = style_num(widget, ALGUI_STYLE_THUMB_SIZE, 0.0f);
    if (thumb <= 0.0f) thumb = body.h;
    if (thumb > body.h) thumb = body.h;
    if (thumb < 8.0f) thumb = 8.0f;
    const float thickness = style_num(widget, ALGUI_STYLE_TRACK_THICKNESS, 6.0f);

    if (vertical) {
        const float w = thickness < body.w ? thickness : body.w;
        track = alg_rect{body.x + (body.w - w) * 0.5f, body.y + thumb * 0.5f, w,
                         body.h - thumb > 1.0f ? body.h - thumb : 1.0f};
    } else {
        const float h = thickness < body.h ? thickness : body.h;
        track = alg_rect{body.x + thumb * 0.5f, body.y + (body.h - h) * 0.5f,
                         body.w - thumb > 1.0f ? body.w - thumb : 1.0f, h};
    }
    thumb_side = thumb;
    const float lo = slider_min(widget);
    const float hi = slider_max(widget);
    ratio = (slider_value(widget) - lo) / (hi - lo);
}

/// 把指针位置换算成值。注意单位：事件给的是**控件内局部坐标**，而 slider_geometry 用的是
/// 窗口坐标 —— 先加上控件原点再比，否则控件不在 (0,0) 时点击位置就全错了
/// （第一版就是这么写的，测试里把滑块挪到 (10,300) 当场露馅）。
float slider_value_at(alg_widget* widget, float local_x, float local_y) {
    const alg_rect body = alg_widget_get_bounds(widget);
    alg_rect track{};
    float thumb = 0.0f;
    float ratio = 0.0f;
    slider_geometry(widget, track, thumb, ratio);
    const bool vertical = style_on(widget, ALGUI_STYLE_ORIENTATION, false);
    const float pos = vertical ? body.y + local_y : body.x + local_x;
    const float start = vertical ? track.y : track.x;
    const float length = vertical ? track.h : track.w;
    float t = length > 0.5f ? (pos - start) / length : 0.0f;
    t = clamp_float(t, 0.0f, 1.0f);
    return slider_min(widget) + t * (slider_max(widget) - slider_min(widget));
}

int32_t ALG_CALL slider_proc(alg_widget* self, int32_t event,
                             const alg_widget_event_info* info, void* /*user*/) {
    auto* state = static_cast<SliderState*>(alg_widget_user_data(self));
    if (state == nullptr) return 0;

    switch (event) {
        case ALG_WE_INIT:
            state->magic = kSliderMagic;
            state->dragging = 0;
            state->on_change = nullptr;
            state->user = nullptr;
            return 1;

        case ALG_WE_POINTER_DOWN:
            state->dragging = 1;
            slider_commit(self, state, slider_value_at(self, info->x, info->y));
            alg_widget_invalidate(self);
            return 1;

        case ALG_WE_POINTER_MOVE:
            if (!state->dragging) return 0;
            slider_commit(self, state, slider_value_at(self, info->x, info->y));
            alg_widget_invalidate(self);
            return 1;

        case ALG_WE_POINTER_UP:
            if (state->dragging) {
                slider_commit(self, state, slider_value_at(self, info->x, info->y));
                state->dragging = 0;
                alg_widget_invalidate(self);
            }
            return 1;

        case ALG_WE_KEY_DOWN: {
            const bool vertical = style_on(self, ALGUI_STYLE_ORIENTATION, false);
            const float step = style_num(self, ALGUI_STYLE_SLIDER_STEP,
                                        (slider_max(self) - slider_min(self)) / 100.0f);
            const float current = slider_value(self);
            switch (info->key) {
                case ALG_KEY_LEFT:
                case ALG_KEY_UP:
                    slider_commit(self, state, current - step);
                    break;
                case ALG_KEY_RIGHT:
                case ALG_KEY_DOWN:
                    slider_commit(self, state, current + step);
                    break;
                case ALG_KEY_HOME:
                    slider_commit(self, state, slider_min(self));
                    break;
                case ALG_KEY_END:
                    slider_commit(self, state, slider_max(self));
                    break;
                case ALG_KEY_TAB:
                    return 0;                        // Tab 放行：焦点导航
                default:
                    (void)vertical;
                    return 1;                        // 别的键认领掉，别落到默认逻辑
            }
            alg_widget_invalidate(self);
            return 1;
        }

        case ALG_WE_PAINT: {
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;

            const int32_t slot = edit_slot(self);
            const alg_rect body = alg_widget_get_bounds(self);
            alg_rect track{};
            float thumb = 0.0f;
            float ratio = 0.0f;
            slider_geometry(self, track, thumb, ratio);
            const bool vertical = style_on(self, ALGUI_STYLE_ORIENTATION, false);
            const float radius = track.h * 0.5f;

            const alg_color track_color = alg_widget_style_color(self, ALG_STYLE_BACKGROUND,
                                                                 kSliderTrack, slot);
            alg_canvas_fill_round_rect(canvas, &track, radius, track_color);

            alg_rect filled = track;                 // 已走过的一段（ExDUIR 没有，但很常见）
            if (vertical) {
                const float used = track.h * ratio;
                filled.y = track.y + track.h - used;
                filled.h = used;
            } else {
                filled.w = track.w * ratio;
            }
            if (filled.w > 0.5f && filled.h > 0.5f) {
                const alg_color fill_color = alg_widget_style_color(
                    self, ALGUI_STYLE_PROGRESS_COLOR, kSliderFill, slot);
                alg_canvas_fill_round_rect(canvas, &filled, radius, fill_color);
            }

            // 手柄：沿轨道线性插值（ExDUIR 是 BLOCK_SIZE 的圆角块，这里是圆 —— 更像现代滑块）
            const float travel = vertical ? track.h : track.w;
            const float cx = vertical ? track.x + track.w * 0.5f : track.x + travel * ratio;
            const float cy = vertical ? track.y + travel * ratio : track.y + track.h * 0.5f;
            alg_rect knob{cx - thumb * 0.5f, cy - thumb * 0.5f, thumb, thumb};
            const alg_color thumb_color = alg_widget_style_color(self, ALGUI_STYLE_THUMB_COLOR,
                                                                kSliderThumb, slot);
            alg_canvas_fill_ellipse(canvas, &knob, thumb_color);
            if (style_on(self, ALGUI_STYLE_FOCUS_RING, true) &&
                alg_widget_get_state(self) == ALG_STATE_FOCUSED) {
                alg_rect ring = shrink_rect(knob, -2.0f, -2.0f);
                alg_canvas_stroke_round_rect(canvas, &ring, thumb * 0.5f + 2.0f,
                                             alg_color{96, 150, 220, 200}, 2.0f);
            }
            (void)body;
            return 1;
        }

        default:
            return 0;
    }
}

// ---- 分组框（对齐 ExDUIR GroupBox）----------------------------------------
//  纯容器：圆角边框 + 标题压在顶边上。标题用控件文本（alg_widget_set_text / JSON 的 text），
//  所以不需要额外的 API；子控件照常加在它里面（嵌套容器）。
//  画法顺序很关键：先填内部 → 再描边 → **再用背景色把标题那一小段边框盖掉** → 最后写字。
//  顺序反了就成了"文字压在边框上"的糊样。
struct GroupBoxState { uint32_t magic = 0; };

constexpr uint32_t kGroupMagic = 0x47525042u;  // 'GRPB'

constexpr alg_color kGroupBorder = {74, 79, 92, 255};

int32_t ALG_CALL group_box_proc(alg_widget* self, int32_t event,
                                const alg_widget_event_info* info, void* /*user*/) {
    auto* state = static_cast<GroupBoxState*>(alg_widget_user_data(self));
    if (state == nullptr) return 0;

    switch (event) {
        case ALG_WE_INIT:
            state->magic = kGroupMagic;
            return 1;

        case ALG_WE_PAINT: {
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;

            const int32_t slot = edit_slot(self);
            const alg_rect body = alg_widget_get_bounds(self);
            const float radius = style_num(self, ALG_STYLE_BORDER_RADIUS, 10.0f);
            const float border_w = style_num(self, ALG_STYLE_BORDER_WIDTH, 1.0f);
            const float pad_x = style_num(self, ALG_STYLE_PADDING_X, 12.0f);
            const alg_color bg = alg_widget_style_color(self, ALG_STYLE_BACKGROUND,
                                                       alg_color{32, 33, 36, 255}, slot);
            const alg_color border = alg_widget_style_color(self, ALG_STYLE_BORDER_COLOR,
                                                           kGroupBorder, slot);

            alg_canvas_fill_round_rect(canvas, &body, radius, bg);
            if (border_w > 0.0f && border.a > 0) {
                alg_canvas_stroke_round_rect(canvas, &body, radius, border, border_w);
            }

            const char* title = alg_widget_get_text(self);
            if (title != nullptr && title[0] != '\0') {
                const alg_size size = alg_canvas_measure_text(canvas, self, title, body.w);
                const float chip_h = size.h > 0.0f ? size.h : 16.0f;
                // 标题压在顶边上：用背景色盖掉那一小段边框，再写字
                alg_rect chip{body.x + pad_x - 4.0f, body.y - chip_h * 0.5f - 1.0f,
                              size.w + 8.0f, chip_h + 2.0f};
                alg_canvas_fill_rect(canvas, &chip, bg);
                const alg_color fg = alg_widget_style_color(self, ALG_STYLE_TEXT_COLOR,
                                                           alg_color{190, 196, 208, 255}, slot);
                alg_canvas_draw_text(canvas, self, title, &chip, fg, ALG_ALIGN_LEFT,
                                     ALG_VALIGN_MIDDLE);
            }
            return 1;
        }

        default:
            return 0;
    }
}

// ===========================================================================
//  第三批扩展控件：滚动与布局（v0.9 ③）
//
//  两者都是**纯 extras**：只用公共 ABI（控件树查询、set_bounds、wheel 事件、裁剪开关）。
//  内核为此新增的只有三件通用的东西：滚轮事件（含父链上浮）、控件树查询
//  （parent/child_count/child_at）、"把孩子裁在自己矩形内"的开关。
//
//  一个共同的设计选择：**布局在绘制时结算**（幂等）。
//  好处是容器不需要监听尺寸变化 —— 自己的矩形一变，下一帧摆出来的就是新的；
//  "撑满父控件"这种自适应也就自然成立（而不像那个 demo 那样靠一张手算的坐标表）。
// ===========================================================================

/// 布局容器的公共部分：把样式属性读成一句话
struct LayoutSpec {
    float gap = 8.0f;
    float pad = 0.0f;
    bool  fill_parent = false;
    float fill_margin = 0.0f;
};

LayoutSpec layout_spec_of(alg_widget* widget, float default_gap, float default_pad) {
    LayoutSpec spec;
    spec.gap = style_num(widget, ALGUI_STYLE_GAP, default_gap);
    spec.pad = style_num(widget, ALGUI_STYLE_GRID_PADDING, default_pad);
    spec.fill_parent = style_num(widget, ALGUI_STYLE_FILL_PARENT, 0.0f) != 0.0f;
    spec.fill_margin = style_num(widget, ALGUI_STYLE_FILL_MARGIN, 0.0f);
    return spec;
}

/// "撑满父控件"：把容器自己的矩形对齐到父矩形（减掉留白）。
/// 这是最朴素的"自适应"：窗口一改尺寸 → 父矩形变了 → 下一帧绘制时这里就跟上了。
/// 它替掉的正是那个 demo 里"改尺寸要重算所有控件"的手工活。
void apply_fill_parent(alg_widget* widget, const LayoutSpec& spec) {
    if (!spec.fill_parent) return;
    alg_widget* parent = alg_widget_parent(widget);
    if (parent == nullptr) return;
    const alg_rect p = alg_widget_get_bounds(parent);
    const float m = spec.fill_margin;
    const alg_rect want{p.x + m, p.y + m, p.w - m * 2.0f, p.h - m * 2.0f};
    const alg_rect now = alg_widget_get_bounds(widget);
    if (now.x == want.x && now.y == want.y && now.w == want.w && now.h == want.h) return;
    alg_widget_set_bounds(widget, &want);
}

/// 容器也能当"底板"：设了 `background` 就铺一层圆角底，没设就完全透明（和以前一模一样）。
/// 为什么要有它：滚动区里的**行**是行容器（负责排孩子），可"行的斑马纹、选中底色"总得有人画 ——
/// 让容器画自己那一层，一行就同时是布局单元和视觉单元，不必再往行里套一个面板控件。
/// 这与 ExDUIR "每个控件都得自己画背景"的做法同向，只是这里不设属性就什么都不画。
void paint_container_background(alg_widget* self, alg_canvas* canvas) {
    if (canvas == nullptr) return;
    const int32_t slot = alg_widget_get_state(self);
    const int32_t index = (slot >= 0 && slot < ALG_STATE_COUNT) ? slot : ALG_STATE_NORMAL;
    const alg_color bg = alg_widget_style_color(self, ALG_STYLE_BACKGROUND, alg_color{0, 0, 0, 0},
                                                index);
    if (bg.a == 0) return;
    const alg_rect body = alg_widget_get_bounds(self);
    alg_canvas_fill_round_rect(canvas, &body, style_num(self, ALG_STYLE_BORDER_RADIUS, 0.0f), bg);
}

// ---- 行 / 列容器 -----------------------------------------------------------
//  孩子保持自己的高度（列）或宽度（行），容器只负责排序与间距 —— 简单、可预测，
//  和 CSS 的 flex 相比少了"谁伸缩"的规则，所以另给了一个 fill-parent 让容器自己跟着父走。
enum class FlowAxis { Vertical, Horizontal };

bool flow_layout(alg_widget* widget, FlowAxis axis) {
    const LayoutSpec spec = layout_spec_of(widget, 8.0f, 0.0f);
    apply_fill_parent(widget, spec);
    const alg_rect body = alg_widget_get_bounds(widget);
    const int32_t count = alg_widget_child_count(widget);

    float cursor = (axis == FlowAxis::Vertical ? body.y : body.x) + spec.pad;
    for (int32_t i = 0; i < count; ++i) {
        alg_widget* child = alg_widget_child_at(widget, i);
        if (child == nullptr) continue;
        alg_rect r = alg_widget_get_bounds(child);
        if (axis == FlowAxis::Vertical) {
            r.x = body.x + spec.pad;
            r.y = cursor;
            // 列容器的语义就是"横向铺满"（像 CSS 的块级元素）：宽度由容器说了算，孩子只保留高度。
            // 行容器同理（高度铺满、宽度自己定）—— 这样"容器变宽/变高，孩子自动跟上"才是免费的。
            r.w = body.w - spec.pad * 2.0f;
            cursor += r.h + spec.gap;
        } else {
            r.x = cursor;
            r.y = body.y + spec.pad;
            r.h = body.h - spec.pad * 2.0f;
            cursor += r.w + spec.gap;
        }
        alg_widget_set_bounds(child, &r);
    }
    return true;
}

/// 布局容器的状态只有一个魔数：`algui_layout_apply` 靠它按类分派（与别的扩展控件同一套做法）
struct LayoutState { uint32_t magic = 0; };
constexpr uint32_t kColumnMagic = 0x434F4C4Du;   // 'COLM'
constexpr uint32_t kRowMagic    = 0x524F5721u;   // 'ROW!'
constexpr uint32_t kGridMagic   = 0x47524421u;   // 'GRD!'

int32_t ALG_CALL column_proc(alg_widget* self, int32_t event,
                             const alg_widget_event_info* info, void* /*user*/) {
    switch (event) {
        case ALG_WE_INIT:
            if (auto* st = static_cast<LayoutState*>(alg_widget_user_data(self))) st->magic = kColumnMagic;
            alg_widget_set_clip_children(self, 1);
            return 1;
        case ALG_WE_PAINT:
            paint_container_background(self, info->canvas);
            return flow_layout(self, FlowAxis::Vertical) ? 1 : 0;
        case ALG_WE_TICK:
            return flow_layout(self, FlowAxis::Vertical) ? 1 : 0;
        default:
            (void)info;
            return 0;
    }
}

int32_t ALG_CALL row_proc(alg_widget* self, int32_t event,
                          const alg_widget_event_info* info, void* /*user*/) {
    switch (event) {
        case ALG_WE_INIT:
            if (auto* st = static_cast<LayoutState*>(alg_widget_user_data(self))) st->magic = kRowMagic;
            alg_widget_set_clip_children(self, 1);
            return 1;
        case ALG_WE_PAINT:
            paint_container_background(self, info->canvas);
            return flow_layout(self, FlowAxis::Horizontal) ? 1 : 0;
        case ALG_WE_TICK:
            return flow_layout(self, FlowAxis::Horizontal) ? 1 : 0;
        default:
            (void)info;
            return 0;
    }
}

// ---- 网格容器（Bento 网格就是它）------------------------------------------
//  `grid-columns` 列 + 每个孩子的 grid-col/row/span；行高可以用 grid-row-height 固定，
//  也可以留 0 让该行最高的孩子决定 —— 那个 demo 的卡片墙两种都用到了。
bool grid_layout(alg_widget* widget) {
    const LayoutSpec spec = layout_spec_of(widget, 8.0f, 0.0f);
    apply_fill_parent(widget, spec);
    const alg_rect body = alg_widget_get_bounds(widget);

    int32_t columns = static_cast<int32_t>(style_num(widget, ALGUI_STYLE_GRID_COLUMNS, 12.0f) + 0.5f);
    if (columns < 1) columns = 1;
    const float row_height_fixed = style_num(widget, ALGUI_STYLE_GRID_ROW_HEIGHT, 0.0f);
    const float inner_w = body.w - spec.pad * 2.0f;
    const float col_w = (inner_w - spec.gap * static_cast<float>(columns - 1)) /
                        static_cast<float>(columns);

    const int32_t count = alg_widget_child_count(widget);

    // 先量每一行需要多高（固定行高时跳过），再摆 —— 两遍走完，避免"后面的孩子把前面的挤下去"
    std::vector<float> row_heights;
    for (int32_t i = 0; i < count; ++i) {
        alg_widget* child = alg_widget_child_at(widget, i);
        if (child == nullptr) continue;
        const int32_t row = static_cast<int32_t>(style_num(child, ALGUI_STYLE_GRID_ROW, 0.0f) + 0.5f);
        const int32_t span = static_cast<int32_t>(style_num(child, ALGUI_STYLE_GRID_ROW_SPAN, 1.0f) + 0.5f);
        if (row < 0) continue;
        if (static_cast<size_t>(row) >= row_heights.size()) row_heights.resize(static_cast<size_t>(row) + 1, 0.0f);
        if (row_height_fixed > 0.0f) {
            for (int32_t s = 0; s < (span > 0 ? span : 1); ++s) {
                const size_t r = static_cast<size_t>(row + s);
                if (r >= row_heights.size()) row_heights.resize(r + 1, 0.0f);
                row_heights[r] = row_height_fixed;
            }
            continue;
        }
        const float h = alg_widget_get_bounds(child).h;
        if (h > row_heights[static_cast<size_t>(row)]) row_heights[static_cast<size_t>(row)] = h;
    }

    std::vector<float> row_top(row_heights.size() + 1, 0.0f);
    for (size_t r = 0; r < row_heights.size(); ++r) {
        row_top[r + 1] = row_top[r] + row_heights[r] + spec.gap;
    }

    for (int32_t i = 0; i < count; ++i) {
        alg_widget* child = alg_widget_child_at(widget, i);
        if (child == nullptr) continue;
        const int32_t col = static_cast<int32_t>(style_num(child, ALGUI_STYLE_GRID_COL, 0.0f) + 0.5f);
        const int32_t row = static_cast<int32_t>(style_num(child, ALGUI_STYLE_GRID_ROW, 0.0f) + 0.5f);
        int32_t col_span = static_cast<int32_t>(style_num(child, ALGUI_STYLE_GRID_COL_SPAN, 1.0f) + 0.5f);
        int32_t row_span = static_cast<int32_t>(style_num(child, ALGUI_STYLE_GRID_ROW_SPAN, 1.0f) + 0.5f);
        if (col_span < 1) col_span = 1;
        if (row_span < 1) row_span = 1;
        if (col < 0 || col >= columns) continue;

        alg_rect r = alg_widget_get_bounds(child);
        r.x = body.x + spec.pad + static_cast<float>(col) * (col_w + spec.gap);
        r.w = col_w * static_cast<float>(col_span) + spec.gap * static_cast<float>(col_span - 1);
        r.y = body.y + spec.pad + row_top[static_cast<size_t>(row)];
        if (row_height_fixed > 0.0f) {
            r.h = row_height_fixed * static_cast<float>(row_span) +
                  spec.gap * static_cast<float>(row_span - 1);
        } else if (row_span > 1 && static_cast<size_t>(row + row_span) <= row_top.size()) {
            r.h = row_top[static_cast<size_t>(row + row_span)] - row_top[static_cast<size_t>(row)] - spec.gap;
        }
        alg_widget_set_bounds(child, &r);
    }
    return true;
}

int32_t ALG_CALL grid_proc(alg_widget* self, int32_t event,
                           const alg_widget_event_info* info, void* /*user*/) {
    switch (event) {
        case ALG_WE_INIT:
            if (auto* st = static_cast<LayoutState*>(alg_widget_user_data(self))) st->magic = kGridMagic;
            alg_widget_set_clip_children(self, 1);
            return 1;
        case ALG_WE_PAINT:
            paint_container_background(self, info->canvas);
            return grid_layout(self) ? 1 : 0;
        case ALG_WE_TICK:
            return grid_layout(self) ? 1 : 0;
        default:
            (void)info;
            return 0;
    }
}

// ---- 滚动区 ---------------------------------------------------------------
struct ScrollViewState {
    uint32_t magic = 0;
    float    offset = 0.0f;        ///< 期望偏移（外面读写的那个；向下滚 = 变大）
    float    applied = 0.0f;       ///< **已经作用到孩子身上**的偏移
    float    applied_x = 0.0f;     ///< 上一次结算时滚动区自己的位置 —— 容器挪了，孩子也要跟着挪
    float    applied_y = 0.0f;
    float    content_h = 0.0f;     ///< 上一次结算出来的内容高度
    int32_t  count = 0;            ///< 上一次结算时的孩子个数（用来认出**这一轮新加的孩子**）
    int32_t  dragging = 0;         ///< 在拖滚动条
    float    drag_origin_y = 0.0f;
    float    drag_origin_offset = 0.0f;
};

constexpr uint32_t kScrollMagic = 0x53435256u;   // 'SCRV'
constexpr alg_color kScrollBar = {140, 148, 164, 190};

/// 结算：算出内容高度、夹住偏移、把孩子整体平移过去。
/// 三条关键点（都是被测试/布局逼出来的）：
///  1. `offset` 是**期望值**、`applied` 是**孩子当前反映的值**，平移量取两者之差。
///     只用 offset 一个字段会出错：外面写 10000（越界）时夹取后的差值是 -9700 ——
///     孩子直接被挪到几万像素外（第一版就是这么翻车的）。
///  2. 滚动区**自己挪位置**时孩子也得跟着挪（比如它被放进网格容器里，窗口一改尺寸
///     网格重排就把滚动区挪走了）。所以位置变化也要按差值补到孩子身上。
///  3. **这一轮新加进来的孩子不吃"位置差值"**：它们多半是刚被创建、本来就按当前
///     位置摆好的（`scroll_view` 先被布局挪到位、随后才往里塞内容，这是最顺手的写法）。
///     不区分新旧的话，差值会把它们又推一遍 —— 内容高度凭空多出一段，滚轮也就跟着错。
void scroll_view_settle(alg_widget* widget, ScrollViewState* state) {
    const alg_rect body = alg_widget_get_bounds(widget);
    const int32_t count = alg_widget_child_count(widget);
    const int32_t old_count = state->count;

    // 内容高度：孩子的最大下边界（相对滚动区）。也可以用 content-height 属性覆盖 ——
    // 内容还没建全、或者故意留白时用得上。
    float content = style_num(widget, ALGUI_STYLE_CONTENT_HEIGHT, 0.0f);
    if (content <= 0.0f) {
        float bottom = 0.0f;
        for (int32_t i = 0; i < count; ++i) {
            alg_widget* child = alg_widget_child_at(widget, i);
            if (child == nullptr) continue;
            const alg_rect r = alg_widget_get_bounds(child);
            const float child_bottom = (r.y - body.y) + state->applied + r.h;
            if (child_bottom > bottom) bottom = child_bottom;
        }
        content = bottom;
    }
    state->content_h = content;

    const float max_offset = content > body.h ? content - body.h : 0.0f;
    const float clamped = clamp_float(state->offset, 0.0f, max_offset);
    const float move_x = body.x - state->applied_x;
    const float move_y = body.y - state->applied_y;
    const float scroll = clamped - state->applied;
    if (move_x != 0.0f || move_y != 0.0f || scroll != 0.0f) {
        for (int32_t i = 0; i < count; ++i) {
            alg_widget* child = alg_widget_child_at(widget, i);
            if (child == nullptr) continue;
            const bool fresh = i >= old_count;       // 这一轮才加进来的孩子
            alg_rect r = alg_widget_get_bounds(child);
            if (!fresh) {
                r.x += move_x;
                r.y += move_y;
            }
            r.y -= scroll;
            alg_widget_set_bounds(child, &r);
        }
    }
    state->applied = clamped;
    state->applied_x = body.x;
    state->applied_y = body.y;
    state->count = count;
    state->offset = clamped;
}

int32_t ALG_CALL scroll_view_proc(alg_widget* self, int32_t event,
                                  const alg_widget_event_info* info, void* /*user*/) {
    auto* state = static_cast<ScrollViewState*>(alg_widget_user_data(self));
    if (state == nullptr) return 0;

    switch (event) {
        case ALG_WE_INIT:
            state->magic = kScrollMagic;
            state->offset = 0.0f;
            state->applied = 0.0f;
            state->applied_x = 0.0f;
            state->applied_y = 0.0f;
            state->content_h = 0.0f;
            state->count = 0;
            state->dragging = 0;
            alg_widget_set_clip_children(self, 1);      // 内容必须裁在视口里
            return 1;

        case ALG_WE_WHEEL: {
            scroll_view_settle(self, state);
            const alg_rect body = alg_widget_get_bounds(self);
            const float max_offset = state->content_h > body.h ? state->content_h - body.h : 0.0f;
            if (max_offset <= 0.0f) return 0;           // 没得滚 → 让父级接管（嵌套滚动区靠这条）
            const float step = style_num(self, ALGUI_STYLE_SCROLL_STEP, 48.0f);
            const float want = state->offset - info->delta * step;
            const float clamped = clamp_float(want, 0.0f, max_offset);
            if (clamped == state->offset) return 0;     // 已经到头还继续滚 → 也交给父级
            state->offset = clamped;
            scroll_view_settle(self, state);
            alg_widget_invalidate(self);
            return 1;
        }

        case ALG_WE_POINTER_DOWN: {
            // 点在滚动条上才开始拖（宽度范围内的右侧细条）
            const alg_rect body = alg_widget_get_bounds(self);
            const float bar_w = style_num(self, ALGUI_STYLE_SCROLLBAR_WIDTH, 4.0f);
            if (bar_w <= 0.0f) return 0;
            scroll_view_settle(self, state);
            const float max_offset = state->content_h > body.h ? state->content_h - body.h : 0.0f;
            if (max_offset <= 0.0f) return 0;
            if (info->x < body.w - bar_w - 4.0f) return 0;    // 不在条上：交给孩子
            state->dragging = 1;
            state->drag_origin_y = info->y;
            state->drag_origin_offset = state->offset;
            return 1;
        }

        case ALG_WE_POINTER_MOVE: {
            if (!state->dragging) return 0;
            const alg_rect body = alg_widget_get_bounds(self);
            const float track = body.h;
            const float ratio = state->content_h > 0.0f ? track / state->content_h : 1.0f;
            state->offset = state->drag_origin_offset +
                            (info->y - state->drag_origin_y) / (ratio > 0.01f ? ratio : 0.01f);
            scroll_view_settle(self, state);
            alg_widget_invalidate(self);
            return 1;
        }

        case ALG_WE_POINTER_UP:
            if (state->dragging) {
                state->dragging = 0;
                return 1;
            }
            return 0;

        case ALG_WE_PAINT: {
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;
            scroll_view_settle(self, state);
            const alg_rect body = alg_widget_get_bounds(self);
            const float bar_w = style_num(self, ALGUI_STYLE_SCROLLBAR_WIDTH, 4.0f);
            if (bar_w > 0.0f && state->content_h > body.h) {
                // 细滚动条：只是指示器 + 可拖（引擎自带的那种带箭头粗条和这套观感不搭）
                const float track_h = body.h;
                const float thumb_h = track_h * (body.h / state->content_h);
                const float max_offset = state->content_h - body.h;
                const float t = max_offset > 0.0f ? state->offset / max_offset : 0.0f;
                const float thumb_y = body.y + t * (track_h - thumb_h);
                const alg_color color = alg_widget_style_color(self, ALGUI_STYLE_SCROLLBAR_COLOR,
                                                              kScrollBar, ALG_STYLE_ANY_STATE);
                alg_rect thumb{body.x + body.w - bar_w - 3.0f, thumb_y, bar_w,
                               thumb_h > 24.0f ? thumb_h : 24.0f};
                alg_canvas_fill_round_rect(canvas, &thumb, bar_w * 0.5f, color);
            }
            return 1;      // 绘制已认领，孩子接着画（paint_tree 会继续）
        }

        default:
            return 0;
    }
}

// ===========================================================================
//  第四批：列表视图（algui.list_view）—— 自绘的表格
//
//  设计选择：**整张表就是一个控件，行不是控件**。
//  两条理由（都是 ExDUIR/XCGUI 那套"每行一个 item 对象"的对照）：
//    * 一千行 = 一千个控件：句柄表、命中测试、绘制遍历全都跟着长；而表格的命中
//      本来就是"算一下第几行"，不需要每个行对象自己参与命中。
//    * 悬停/选中的高亮必须**跟住整行**：行要是由"行容器 + 若干 label"拼出来的，
//      鼠标在文字上时命中的是 label，行自己根本收不到 hover（引擎的 hover 只给最深的那个控件）。
//  于是这里采用 XCGUI 那种"自绘 + 行模型"的路子：文本、列、选中、滚动全在这一个控件里，
//  绘制时按列宽画字。代价说清楚：单元格里放不了别的控件（要的话得有"子控件单元格"模式）。
//
//  行数据（列宽、单元格文本、颜色）是控件私有状态 —— 但**颜色只放在这里一份**（见下面 setter），
//  而行的底色/斑马纹/文字色这些"整表统一"的东西仍然走命名样式属性。
// ===========================================================================
struct ListViewState {
    uint32_t magic;
    std::vector<std::string> cells;        ///< 行主序：row * columns + col
    std::vector<std::string> header;       ///< 列标题（行号 -1；行数据从 0 开始）
    std::vector<alg_color>   cell_colors;  ///< 同上；a == 0 表示"用默认文字色"
    std::vector<float>       widths;       ///< > 0 固定像素；<= 0 弹性（平分剩余宽度）
    std::vector<int32_t>     aligns;       ///< 每列水平对齐（alg_halign）
    int32_t  columns;
    int32_t  rows;
    int32_t  selected;                     ///< -1 = 没选
    int32_t  hover;                        ///< -1 = 没有
    float    offset;                       ///< 滚动偏移（列表自己画行，所以只影响绘制）
    float    content_h;
    int32_t  dragging;                     ///< 在拖滚动条
    float    drag_origin_y;
    float    drag_origin_offset;
    int32_t  activations;                  ///< 自检用：选中变化次数
    algui_list_select_fn on_select;
    void*    select_user;
};

constexpr uint32_t kListMagic = 0x4C495354u;   // 'LIST'
constexpr int32_t  kMaxListColumns = 16;
/// 表格的默认用色（都可以被同名样式属性覆盖）：斑马纹/悬停/选中/表头文字/正文
constexpr alg_color kListHover  {0, 0, 0, 0};        ///< 默认不画悬停底色（用属性开）
constexpr alg_color kListSelect {238, 238, 252, 255};
constexpr alg_color kListHeaderText {138, 147, 163, 255};
constexpr alg_color kListText   {23, 26, 33, 255};

/// 每一列的左边界与宽度：固定列拿自己那份，弹性列平分剩下的（列间距靠 cell-pad 内缩）
void list_column_geometry(const ListViewState& state, const alg_rect& body, float pad,
                          std::vector<alg_rect>& out) {
    out.clear();
    const int32_t n = state.columns > 0 ? state.columns : 0;
    float fixed = 0.0f;
    int32_t flex = 0;
    for (int32_t i = 0; i < n; ++i) {
        const float w = i < static_cast<int32_t>(state.widths.size()) ? state.widths[static_cast<size_t>(i)] : 0.0f;
        if (w > 0.0f) fixed += w;
        else ++flex;
    }
    const float usable = body.w - pad * 2.0f;
    const float each = flex > 0 ? (usable - fixed) / static_cast<float>(flex) : 0.0f;
    float x = body.x + pad;
    for (int32_t i = 0; i < n; ++i) {
        const float w = i < static_cast<int32_t>(state.widths.size()) ? state.widths[static_cast<size_t>(i)] : 0.0f;
        const float cw = w > 0.0f ? w : (each > 0.0f ? each : 0.0f);
        out.push_back(alg_rect{x, body.y, cw, body.h});
        x += cw;
    }
}

const std::string& list_cell(const ListViewState& state, int32_t row, int32_t col) {
    static const std::string kEmpty;
    const size_t index = static_cast<size_t>(row) * static_cast<size_t>(state.columns) +
                         static_cast<size_t>(col);
    if (index >= state.cells.size()) return kEmpty;
    return state.cells[index];
}

float list_row_height(alg_widget* self) { return style_num(self, ALGUI_STYLE_LIST_ROW_HEIGHT, 36.0f); }
float list_header_height(alg_widget* self) {
    return style_num(self, ALGUI_STYLE_LIST_HEADER_HEIGHT, 32.0f);
}

/// 表头高度（0 = 不画表头）
float list_body_top(alg_widget* self, const alg_rect& body) {
    return body.y + list_header_height(self);
}

/// 内容高度 = 行数 × 行高；视口 = 表头以下的部分
float list_viewport_h(alg_widget* self, const alg_rect& body) {
    return body.h - list_header_height(self);
}

void list_clamp(alg_widget* self, ListViewState& state, const alg_rect& body) {
    const float row_h = list_row_height(self);
    state.content_h = static_cast<float>(state.rows) * row_h;
    const float view_h = list_viewport_h(self, body);
    const float max_offset = state.content_h > view_h ? state.content_h - view_h : 0.0f;
    state.offset = clamp_float(state.offset, 0.0f, max_offset);
}

/// 指针局部坐标 → 行号（不在行上返回 -1）。
/// 注意：`x`/`y` 是**控件内局部坐标**，所以这里只能用高度（body.h / 表头高）比，
/// 不能拿局部 y 去跟 body.y（窗口坐标）比 —— 控件不在原点时那样算会整整偏掉一截。
int32_t list_row_at(alg_widget* self, const ListViewState& state, const alg_rect& body, float x,
                    float y) {
    (void)x;
    const float top = list_header_height(self);          // 局部：表头占的高度
    if (y < top) return -1;                              // 在表头上
    const float row_h = list_row_height(self);
    if (row_h <= 0.0f) return -1;
    const int32_t index = static_cast<int32_t>((y - top + state.offset) / row_h);
    return (index >= 0 && index < state.rows) ? index : -1;
}

void list_notify_select(alg_widget* self, ListViewState& state, int32_t index) {
    if (index < 0 || index >= state.rows) return;
    if (state.selected == index) return;
    state.selected = index;
    ++state.activations;
    alg_widget_invalidate(self);
    if (state.on_select != nullptr) state.on_select(self, index, state.select_user);
}

/// 把某一行滚进可视区（bring-into-view）
int32_t list_scroll_to_row(alg_widget* self, ListViewState& state, int32_t index) {
    const alg_rect body = alg_widget_get_bounds(self);
    const float row_h = list_row_height(self);
    const float view_h = list_viewport_h(self, body);
    const float top = static_cast<float>(index) * row_h;
    const float bottom = top + row_h;
    const float before = state.offset;
    if (top < state.offset) {
        state.offset = top;
    } else if (bottom > state.offset + view_h) {
        state.offset = bottom - view_h;
    }
    list_clamp(self, state, body);
    if (state.offset != before) alg_widget_invalidate(self);
    return state.offset != before ? 1 : 0;
}

int32_t ALG_CALL list_view_proc(alg_widget* self, int32_t event,
                                const alg_widget_event_info* info, void* /*user*/) {
    auto* raw = alg_widget_user_data(self);
    if (raw == nullptr) return 0;

    if (event == ALG_WE_INIT) {
        // user_data 是零初始化原始内存：带 vector/string 的状态必须 placement new
        // （魔数校验只读头 4 字节，所以这条不影响 state_of）
        auto* fresh = new (raw) ListViewState();
        fresh->magic = kListMagic;
        fresh->columns = 0;
        fresh->rows = 0;
        fresh->selected = -1;
        fresh->hover = -1;
        fresh->offset = 0.0f;
        fresh->content_h = 0.0f;
        fresh->dragging = 0;
        fresh->activations = 0;
        fresh->on_select = nullptr;
        fresh->select_user = nullptr;
        return 1;
    }

    auto* state = static_cast<ListViewState*>(raw);
    if (event == ALG_WE_DESTROY) {
        if (state->magic == kListMagic) state->~ListViewState();
        return 0;
    }
    if (state->magic != kListMagic) return 0;

    switch (event) {
        case ALG_WE_PAINT: {
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;
            const alg_rect body = alg_widget_get_bounds(self);
            list_clamp(self, *state, body);

            const float row_h = list_row_height(self);
            const float header_h = list_header_height(self);
            const float pad = style_num(self, ALGUI_STYLE_LIST_CELL_PAD, 12.0f);
            const int32_t slot = alg_widget_get_state(self);
            const int32_t index = (slot >= 0 && slot < ALG_STATE_COUNT) ? slot : ALG_STATE_NORMAL;

            std::vector<alg_rect> cols;
            list_column_geometry(*state, body, pad, cols);

            const alg_color base_text = alg_widget_style_color(
                self, ALGUI_STYLE_LIST_TEXT_COLOR,
                alg_widget_style_color(self, ALG_STYLE_TEXT_COLOR, kListText, index), index);
            const alg_color header_text = alg_widget_style_color(
                self, ALGUI_STYLE_LIST_HEADER_TEXT_COLOR, kListHeaderText, index);
            const alg_color header_bg = alg_widget_style_color(self, ALGUI_STYLE_LIST_HEADER_COLOR,
                                                              alg_color{0, 0, 0, 0}, index);
            const alg_color stripe = alg_widget_style_color(self, ALGUI_STYLE_LIST_STRIPE,
                                                           alg_color{0, 0, 0, 0}, index);
            const alg_color hover_c = alg_widget_style_color(self, ALGUI_STYLE_LIST_HOVER_COLOR,
                                                            kListHover, index);
            const alg_color select_c = alg_widget_style_color(self, ALGUI_STYLE_LIST_SELECT_COLOR,
                                                             kListSelect, index);
            const alg_color line = alg_widget_style_color(self, ALGUI_STYLE_LIST_LINE_COLOR,
                                                         alg_color{0, 0, 0, 0}, index);

            // 行区域：先从表头下面开始裁 —— 行滚上去的时候不许画到表头上
            const alg_rect view{body.x, list_body_top(self, body), body.w,
                                list_viewport_h(self, body)};
            if (view.h > 0.0f) {
                alg_canvas_push_clip_rect(canvas, &view);
                const int32_t first = row_h > 0.0f ? static_cast<int32_t>(state->offset / row_h) : 0;
                const int32_t last = row_h > 0.0f
                                         ? static_cast<int32_t>((state->offset + view.h) / row_h) + 1
                                         : -1;
                for (int32_t r = first; r <= last && r < state->rows; ++r) {
                    if (r < 0) continue;
                    const float y = view.y + static_cast<float>(r) * row_h - state->offset;
                    const alg_rect row_rect{body.x, y, body.w, row_h};
                    // 三档底色：选中 > 悬停 > 斑马纹 > 透明
                    alg_color bg = alg_color{0, 0, 0, 0};
                    if (r == state->selected) {
                        bg = select_c;
                    } else if (r == state->hover) {
                        bg = hover_c;
                    } else if ((r % 2) == 1) {
                        bg = stripe;
                    }
                    if (bg.a > 0) alg_canvas_fill_rect(canvas, &row_rect, bg);

                    for (int32_t c = 0; c < state->columns && c < static_cast<int32_t>(cols.size()); ++c) {
                        const alg_rect cell{cols[static_cast<size_t>(c)].x, y,
                                            cols[static_cast<size_t>(c)].w - pad, row_h};
                        const size_t ci = static_cast<size_t>(r) * static_cast<size_t>(state->columns) +
                                          static_cast<size_t>(c);
                        const alg_color own = ci < state->cell_colors.size()
                                                  ? state->cell_colors[ci]
                                                  : alg_color{0, 0, 0, 0};
                        const alg_halign h = static_cast<alg_halign>(
                            c < static_cast<int32_t>(state->aligns.size())
                                ? state->aligns[static_cast<size_t>(c)]
                                : static_cast<int32_t>(ALG_ALIGN_LEFT));
                        alg_canvas_draw_text(canvas, self, list_cell(*state, r, c).c_str(), &cell,
                                             own.a > 0 ? own : base_text, h, ALG_VALIGN_MIDDLE);
                    }
                    if (line.a > 0) {
                        const alg_rect sep{body.x, y + row_h - 1.0f, body.w, 1.0f};
                        alg_canvas_fill_rect(canvas, &sep, line);
                    }
                }
                alg_canvas_pop_clip(canvas);
            }

            // 表头最后画：它永远盖在行上面（列标题也在这里）
            if (header_h > 0.0f) {
                const alg_rect head{body.x, body.y, body.w, header_h};
                if (header_bg.a > 0) alg_canvas_fill_rect(canvas, &head, header_bg);
                for (int32_t c = 0; c < state->columns && c < static_cast<int32_t>(cols.size()); ++c) {
                    const alg_rect cell{cols[static_cast<size_t>(c)].x, body.y,
                                        cols[static_cast<size_t>(c)].w - pad, header_h};
                    const std::string& title =
                        c < static_cast<int32_t>(state->header.size())
                            ? state->header[static_cast<size_t>(c)]
                            : std::string();
                    const alg_halign h = static_cast<alg_halign>(
                        c < static_cast<int32_t>(state->aligns.size())
                            ? state->aligns[static_cast<size_t>(c)]
                            : static_cast<int32_t>(ALG_ALIGN_LEFT));
                    alg_canvas_draw_text(canvas, self, title.c_str(), &cell, header_text, h,
                                         ALG_VALIGN_MIDDLE);
                }
                if (line.a > 0) {
                    const alg_rect sep{body.x, body.y + header_h - 1.0f, body.w, 1.0f};
                    alg_canvas_fill_rect(canvas, &sep, line);
                }
            }

            // 细滚动条（与滚动区同一套观感与属性名）
            const float bar_w = style_num(self, ALGUI_STYLE_SCROLLBAR_WIDTH, 4.0f);
            const float view_h = list_viewport_h(self, body);
            if (bar_w > 0.0f && state->content_h > view_h && view_h > 0.0f) {
                const float thumb_h = view_h * (view_h / state->content_h);
                const float max_offset = state->content_h - view_h;
                const float t = max_offset > 0.0f ? state->offset / max_offset : 0.0f;
                const float thumb_y = view.y + t * (view_h - thumb_h);
                const alg_color color = alg_widget_style_color(self, ALGUI_STYLE_SCROLLBAR_COLOR,
                                                              kScrollBar, ALG_STYLE_ANY_STATE);
                alg_rect thumb{body.x + body.w - bar_w - 3.0f, thumb_y, bar_w,
                               thumb_h > 24.0f ? thumb_h : 24.0f};
                alg_canvas_fill_round_rect(canvas, &thumb, bar_w * 0.5f, color);
            }
            return 1;
        }

        case ALG_WE_POINTER_MOVE: {
            const alg_rect body = alg_widget_get_bounds(self);
            if (state->dragging) {
                const float ratio = state->content_h > 0.0f ? body.h / state->content_h : 1.0f;
                state->offset = state->drag_origin_offset +
                                (info->y - state->drag_origin_y) / (ratio > 0.01f ? ratio : 0.01f);
                list_clamp(self, *state, body);
                alg_widget_invalidate(self);
                return 1;
            }
            const int32_t row = list_row_at(self, *state, body, info->x, info->y);
            if (row != state->hover) {
                state->hover = row;
                alg_widget_invalidate(self);
            }
            return 1;
        }

        case ALG_WE_POINTER_LEAVE:
            if (state->hover != -1) {
                state->hover = -1;
                alg_widget_invalidate(self);
            }
            return 0;

        case ALG_WE_POINTER_DOWN: {
            const alg_rect body = alg_widget_get_bounds(self);
            const float bar_w = style_num(self, ALGUI_STYLE_SCROLLBAR_WIDTH, 4.0f);
            if (bar_w > 0.0f && info->x >= body.w - bar_w - 4.0f && state->content_h > list_viewport_h(self, body)) {
                state->dragging = 1;
                state->drag_origin_y = info->y;
                state->drag_origin_offset = state->offset;
                return 1;
            }
            // 点行即选中（列表自己算第几行 —— 没有行控件，所以不需要它们参与命中）
            list_notify_select(self, *state, list_row_at(self, *state, body, info->x, info->y));
            return 1;
        }

        case ALG_WE_POINTER_UP:
            if (state->dragging) {
                state->dragging = 0;
                return 1;
            }
            return 0;

        case ALG_WE_WHEEL: {
            const alg_rect body = alg_widget_get_bounds(self);
            list_clamp(self, *state, body);                    // 没绘制过也要有正确的内容高度
            const float view_h = list_viewport_h(self, body);
            const float max_offset = state->content_h > view_h ? state->content_h - view_h : 0.0f;
            if (max_offset <= 0.0f) return 0;                 // 没得滚 → 交给父级
            const float step = style_num(self, ALGUI_STYLE_SCROLL_STEP, 48.0f);
            const float want = clamp_float(state->offset - info->delta * step, 0.0f, max_offset);
            if (want == state->offset) return 0;               // 到头还继续滚 → 也交给父级
            state->offset = want;
            alg_widget_invalidate(self);
            return 1;
        }

        case ALG_WE_KEY_DOWN: {
            // 键盘导航：上/下选行（表格该有的基本操作）
            if (info->key == ALG_KEY_UP || info->key == ALG_KEY_DOWN) {
                if (state->rows <= 0) return 0;
                const int32_t next = info->key == ALG_KEY_DOWN
                                         ? (state->selected < 0 ? 0 : state->selected + 1)
                                         : (state->selected <= 0 ? 0 : state->selected - 1);
                list_notify_select(self, *state, next);
                list_scroll_to_row(self, *state, next);
                return 1;
            }
            return 0;
        }

        default:
            return 0;
    }
}
// ===========================================================================
//  第五批：动画小组件 —— 转圈(spinner) / 浮动提示(toast) / 遮罩(overlay) / 分段控件(segmented)
//
//  这四个的共同点：都需要**逐帧推进**（引擎的 ALG_WE_TICK 就是给这个用的），
//  而且都是"自己画自己"的小控件 —— 没有素材、没有系统主题依赖，任意 DPI 都清晰。
// ===========================================================================
struct SpinnerState {
    uint32_t magic;
    float    phase;      ///< 0..1，转过的比例
    int32_t  frames;     ///< 推进过的帧数（自检用：证明真的在动）
};

constexpr uint32_t kSpinnerMagic = 0x53504E52u;   // 'SPNR'
/// 第五批的默认用色（全部可被同名样式属性覆盖）：主色 / 提示底色与文字 / 遮罩 / 分段控件
constexpr alg_color kAccent       {79, 70, 229, 255};
constexpr alg_color kToastBg      {23, 26, 33, 240};
constexpr alg_color kToastFg      {255, 255, 255, 255};
constexpr alg_color kMask         {15, 18, 25, 120};
constexpr alg_color kSegTrack     {238, 240, 244, 255};
constexpr alg_color kSegPill      {255, 255, 255, 255};
constexpr alg_color kSegText      {110, 118, 133, 255};
constexpr alg_color kSegTextActive{23, 26, 33, 255};

int32_t ALG_CALL spinner_proc(alg_widget* self, int32_t event,
                              const alg_widget_event_info* info, void* /*user*/) {
    auto* state = static_cast<SpinnerState*>(alg_widget_user_data(self));
    if (state == nullptr) return 0;
    switch (event) {
        case ALG_WE_INIT:
            state->magic = kSpinnerMagic;
            state->phase = 0.0f;
            state->frames = 0;
            return 1;

        case ALG_WE_TICK: {
            // 只有"开着"的转圈才要下一帧 —— 停下来的控件不该让引擎一直重绘
            if (style_num(self, ALGUI_STYLE_SPINNER_RUNNING, 1.0f) == 0.0f) return 0;
            const float speed = style_num(self, ALGUI_STYLE_SPINNER_SPEED, 1.1f);   // 圈/秒
            state->phase += (info->delta * 0.001f) * speed;
            while (state->phase >= 1.0f) state->phase -= 1.0f;
            ++state->frames;
            alg_widget_invalidate(self);
            return 1;
        }

        case ALG_WE_PAINT: {
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;
            const alg_rect body = alg_widget_get_bounds(self);
            const int32_t dots = static_cast<int32_t>(style_num(self, ALGUI_STYLE_SPINNER_DOTS, 8.0f));
            if (dots <= 0) return 1;
            const alg_color color = alg_widget_style_color(self, ALGUI_STYLE_SPINNER_COLOR, kAccent,
                                                          ALG_STYLE_ANY_STATE);
            const float side = body.w < body.h ? body.w : body.h;
            const float dot = side * 0.16f;
            const float radius = side * 0.5f - dot * 0.5f;
            const float cx = body.x + body.w * 0.5f;
            const float cy = body.y + body.h * 0.5f;
            // 不用"弧线图元"：一圈逐渐透明的圆点更像那种加载指示器，而且只用 fill_ellipse
            for (int32_t i = 0; i < dots; ++i) {
                const float t = static_cast<float>(i) / static_cast<float>(dots);
                float a = 1.0f - t;
                // 亮度按相位转起来：头部最亮
                float rel = t - state->phase;
                rel -= std::floor(rel);                       // 0..1
                a = (1.0f - rel) * (1.0f - rel);
                const float angle = rel * 6.28318530718f;
                const alg_rect r{cx + std::cos(angle) * radius - dot * 0.5f,
                                 cy + std::sin(angle) * radius - dot * 0.5f, dot, dot};
                alg_color c = color;
                c.a = static_cast<uint8_t>(clamp_float(a, 0.0f, 1.0f) * 255.0f);
                alg_canvas_fill_ellipse(canvas, &r, c);
            }
            return 1;
        }

        default:
            return 0;
    }
}

// ---- 浮动提示（toast）-----------------------------------------------------
struct ToastState {
    uint32_t magic;
    float    elapsed;      ///< 已经活了多久（ms）
    int32_t  closing;      ///< 已经进入"淡出"
    int32_t  closed;       ///< 已经销毁（销毁后句柄失效，这里只是防重入）
    algui_toast_close_fn on_close;
    void*    close_user;
};

constexpr uint32_t kToastMagic = 0x54535421u;   // 'TST!'

void toast_begin(alg_widget* self, ToastState* state) {
    state->closing = 1;
    state->elapsed = 0.0f;
    if (state->on_close != nullptr) state->on_close(self, state->close_user);
}

int32_t ALG_CALL toast_proc(alg_widget* self, int32_t event,
                            const alg_widget_event_info* info, void* /*user*/) {
    auto* state = static_cast<ToastState*>(alg_widget_user_data(self));
    if (state == nullptr) return 0;
    switch (event) {
        case ALG_WE_INIT:
            state->magic = kToastMagic;
            state->elapsed = 0.0f;
            state->closing = 0;
            state->closed = 0;
            state->on_close = nullptr;
            state->close_user = nullptr;
            return 1;

        case ALG_WE_TICK: {
            if (state->closed) return 0;
            state->elapsed += info->delta;
            const float hold = style_num(self, ALGUI_STYLE_TOAST_DURATION, 2600.0f);
            const float anim = style_num(self, ALGUI_STYLE_TOAST_ANIM, 200.0f);
            if (!state->closing && state->elapsed >= hold) toast_begin(self, state);
            if (state->closing && state->elapsed >= (anim > 0.0f ? anim : 1.0f)) {
                state->closed = 1;
                alg_widget_destroy(self);        // 到点了自己销毁：调用方不用记着一堆提示控件
                return 0;
            }
            alg_widget_invalidate(self);
            return 1;
        }

        case ALG_WE_POINTER_DOWN:
            if (!state->closing) toast_begin(self, state);   // 点一下就提前收走
            return 1;

        case ALG_WE_PAINT: {
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;
            const alg_rect body = alg_widget_get_bounds(self);
            const float anim = style_num(self, ALGUI_STYLE_TOAST_ANIM, 200.0f);
            // 淡入 + 从右侧滑进来；淡出反向。t: 0 = 刚出现/刚要走，1 = 完全显示
            float t = 1.0f;
            if (state->closing) {
                t = anim > 0.0f ? 1.0f - clamp_float(state->elapsed / anim, 0.0f, 1.0f) : 0.0f;
            } else if (anim > 0.0f && state->elapsed < anim) {
                t = clamp_float(state->elapsed / anim, 0.0f, 1.0f);
            }
            const float slide = (1.0f - t) * 24.0f;
            alg_rect box{body.x + slide, body.y, body.w, body.h};
            const alg_color bg = alg_widget_style_color(self, ALG_STYLE_BACKGROUND, kToastBg,
                                                        ALG_STYLE_ANY_STATE);
            const alg_color fg = alg_widget_style_color(self, ALG_STYLE_TEXT_COLOR, kToastFg,
                                                        ALG_STYLE_ANY_STATE);
            alg_color fill = bg;
            fill.a = static_cast<uint8_t>(clamp_float(static_cast<float>(bg.a) * t, 0.0f, 255.0f));
            alg_color text = fg;
            text.a = static_cast<uint8_t>(clamp_float(static_cast<float>(fg.a) * t, 0.0f, 255.0f));
            const float radius = style_num(self, ALG_STYLE_BORDER_RADIUS, 10.0f);
            alg_canvas_fill_round_rect(canvas, &box, radius, fill);
            const char* message = alg_widget_get_text(self);
            if (message != nullptr && message[0] != '\0') {
                alg_rect inner{box.x + 14.0f, box.y, box.w - 28.0f, box.h};
                alg_canvas_draw_text(canvas, self, message, &inner, text, ALG_ALIGN_LEFT,
                                     ALG_VALIGN_MIDDLE);
            }
            return 1;
        }

        default:
            return 0;
    }
}

// ---- 遮罩（overlay）：铺一层半透明底 + 把自己的孩子摆到中间 ----------------
struct OverlayState { uint32_t magic; };
constexpr uint32_t kOverlayMagic = 0x4F564C59u;   // 'OVLY'

/// 把孩子摆到正中间（保持孩子自己声明的尺寸）—— 遮罩同时兼任"居中容器"
void overlay_center_children(alg_widget* self) {
    const alg_rect body = alg_widget_get_bounds(self);
    const int32_t count = alg_widget_child_count(self);
    for (int32_t i = 0; i < count; ++i) {
        alg_widget* child = alg_widget_child_at(self, i);
        if (child == nullptr) continue;
        alg_rect r = alg_widget_get_bounds(child);
        const alg_rect want{body.x + (body.w - r.w) * 0.5f, body.y + (body.h - r.h) * 0.5f, r.w, r.h};
        if (r.x == want.x && r.y == want.y) continue;
        alg_widget_set_bounds(child, &want);
    }
}

int32_t ALG_CALL overlay_proc(alg_widget* self, int32_t event,
                              const alg_widget_event_info* info, void* /*user*/) {
    auto* state = static_cast<OverlayState*>(alg_widget_user_data(self));
    if (state == nullptr) return 0;
    switch (event) {
        case ALG_WE_INIT:
            state->magic = kOverlayMagic;
            alg_widget_set_clip_children(self, 1);
            return 1;

        case ALG_WE_PAINT:
        case ALG_WE_TICK: {
            overlay_center_children(self);
            if (event == ALG_WE_TICK) return 0;              // 遮罩自己不动，不需要帧
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;
            const alg_rect body = alg_widget_get_bounds(self);
            const alg_color mask = alg_widget_style_color(self, ALGUI_STYLE_OVERLAY_MASK, kMask,
                                                         ALG_STYLE_ANY_STATE);
            alg_canvas_fill_rect(canvas, &body, mask);
            return 1;
        }

        case ALG_WE_POINTER_DOWN:
        case ALG_WE_POINTER_UP:
        case ALG_WE_WHEEL:
            return 1;        // 吃掉事件：遮罩下面的东西不该被点到（模态的本意）

        default:
            return 0;
    }
}

// ---- 分段控件（segmented）：一排选项 + 一个滑动的"药丸" --------------------
struct SegmentedState {
    uint32_t magic;
    std::vector<std::string> items;
    int32_t  selected;
    int32_t  hover;
    int32_t  changes;
    algui_segmented_change_fn on_change;
    void*    change_user;
};

constexpr uint32_t kSegmentedMagic = 0x53454721u;   // 'SEG!'

/// 每一项的矩形（等分宽度）
alg_rect segment_rect_of(alg_widget* self, const SegmentedState& state, const alg_rect& body,
                         int32_t index) {
    const float pad = style_num(self, ALGUI_STYLE_SEGMENT_PAD, 3.0f);
    const float gap = style_num(self, ALGUI_STYLE_GAP, 2.0f);
    const int32_t n = static_cast<int32_t>(state.items.size());
    if (n <= 0) return alg_rect{body.x, body.y, 0.0f, 0.0f};
    const float inner_w = body.w - pad * 2.0f - gap * static_cast<float>(n - 1);
    const float each = inner_w / static_cast<float>(n);
    return alg_rect{body.x + pad + static_cast<float>(index) * (each + gap), body.y + pad, each,
                    body.h - pad * 2.0f};
}

/// 指针局部坐标 → 第几段（不在任何一段上返回 -1）。
/// 同样的坑：段矩形是**窗口坐标**（绘制要用），所以比较时先把原点挪回 0。
int32_t segmented_index_at(alg_widget* self, const SegmentedState& state, const alg_rect& body,
                           float x, float y) {
    if (y < 0.0f || y > body.h) return -1;
    const alg_rect local{0.0f, 0.0f, body.w, body.h};
    for (int32_t i = 0; i < static_cast<int32_t>(state.items.size()); ++i) {
        const alg_rect r = segment_rect_of(self, state, local, i);
        if (x >= r.x && x <= r.x + r.w) return i;
    }
    return -1;
}

void segmented_select(alg_widget* self, SegmentedState& state, int32_t index) {
    if (index < 0 || index >= static_cast<int32_t>(state.items.size())) return;
    if (state.selected == index) return;
    state.selected = index;
    ++state.changes;
    alg_widget_invalidate(self);
    if (state.on_change != nullptr) state.on_change(self, index, state.change_user);
}

int32_t ALG_CALL segmented_proc(alg_widget* self, int32_t event,
                                const alg_widget_event_info* info, void* /*user*/) {
    auto* raw = alg_widget_user_data(self);
    if (raw == nullptr) return 0;
    if (event == ALG_WE_INIT) {
        auto* fresh = new (raw) SegmentedState();     // 带 vector：必须 placement new
        fresh->magic = kSegmentedMagic;
        fresh->selected = 0;
        fresh->hover = -1;
        fresh->changes = 0;
        fresh->on_change = nullptr;
        fresh->change_user = nullptr;
        return 1;
    }
    auto* state = static_cast<SegmentedState*>(raw);
    if (event == ALG_WE_DESTROY) {
        if (state->magic == kSegmentedMagic) state->~SegmentedState();
        return 0;
    }
    if (state->magic != kSegmentedMagic) return 0;

    switch (event) {
        case ALG_WE_PAINT: {
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;
            const alg_rect body = alg_widget_get_bounds(self);
            const float pad = style_num(self, ALGUI_STYLE_SEGMENT_PAD, 3.0f);
            const alg_color track = alg_widget_style_color(self, ALG_STYLE_BACKGROUND, kSegTrack,
                                                          ALG_STYLE_ANY_STATE);
            const alg_color pill = alg_widget_style_color(self, ALGUI_STYLE_SEGMENT_PILL, kSegPill,
                                                         ALG_STYLE_ANY_STATE);
            const alg_color fg = alg_widget_style_color(self, ALGUI_STYLE_SEGMENT_TEXT, kSegText,
                                                       ALG_STYLE_ANY_STATE);
            const alg_color fg_active = alg_widget_style_color(
                self, ALGUI_STYLE_SEGMENT_TEXT_ACTIVE, kSegTextActive, ALG_STYLE_ANY_STATE);
            const float radius = style_num(self, ALG_STYLE_BORDER_RADIUS, 9.0f);
            alg_canvas_fill_round_rect(canvas, &body, radius, track);
            const int32_t n = static_cast<int32_t>(state->items.size());
            if (n <= 0) return 1;
            const alg_rect sel = segment_rect_of(self, *state, body, state->selected);
            alg_canvas_fill_round_rect(canvas, &sel, radius - pad, pill);
            for (int32_t i = 0; i < n; ++i) {
                const alg_rect r = segment_rect_of(self, *state, body, i);
                alg_canvas_draw_text(canvas, self, state->items[static_cast<size_t>(i)].c_str(), &r,
                                     i == state->selected ? fg_active : fg, ALG_ALIGN_CENTER,
                                     ALG_VALIGN_MIDDLE);
            }
            return 1;
        }

        case ALG_WE_POINTER_MOVE: {
            const alg_rect body = alg_widget_get_bounds(self);
            const int32_t hover = segmented_index_at(self, *state, body, info->x, info->y);
            if (hover != state->hover) {
                state->hover = hover;
                alg_widget_invalidate(self);
            }
            return 1;
        }

        case ALG_WE_POINTER_LEAVE:
            if (state->hover != -1) {
                state->hover = -1;
                alg_widget_invalidate(self);
            }
            return 0;

        case ALG_WE_POINTER_DOWN: {
            const alg_rect body = alg_widget_get_bounds(self);
            segmented_select(self, *state, segmented_index_at(self, *state, body, info->x, info->y));
            return 1;
        }

        case ALG_WE_KEY_DOWN: {
            const int32_t n = static_cast<int32_t>(state->items.size());
            if (n <= 0) return 0;
            if (info->key == ALG_KEY_RIGHT) {
                segmented_select(self, *state, (state->selected + 1) % n);
                return 1;
            }
            if (info->key == ALG_KEY_LEFT) {
                segmented_select(self, *state, (state->selected + n - 1) % n);
                return 1;
            }
            return 0;
        }

        default:
            return 0;
    }
}

/// 注册一个控件类的小工具
bool register_class(alg_engine* engine, const char* name, uint32_t user_data_size,
                    alg_widget_proc proc, int32_t cursor = ALG_CURSOR_HAND,
                    uint32_t flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = name;
    cls.user_data_size = user_data_size;
    cls.flags = flags;
    cls.cursor = cursor;
    cls.proc = proc;
    cls.user = nullptr;
    return alg_widget_class_register(engine, &cls) != 0;
}

} // namespace

extern "C" {

int32_t ALG_CALL algui_extras_register(alg_engine* engine) {
    if (engine == nullptr) return 0;
    int32_t registered = 0;
    if (register_class(engine, ALGUI_CLASS_ICON_BUTTON, sizeof(IconButtonState),
                       &icon_button_proc)) {
        ++registered;
    }
    if (register_class(engine, ALGUI_CLASS_IMAGE_BUTTON, sizeof(ImageButtonState),
                       &image_button_proc)) {
        ++registered;
    }
    // 编辑框用文本光标（I 型），其余同类交互控件用手型
    if (register_class(engine, ALGUI_CLASS_EDIT_BOX, sizeof(EditBoxState), &edit_box_proc,
                       ALG_CURSOR_TEXT)) {
        ++registered;
    }
    // 第二批：复选框 / 开关 / 进度条 / 滑块 / 分组框（对齐 ExDUIR 的同名控件）
    // 进度条与分组框是**纯展示**：不参与命中、不聚焦（flags = 0），点它们等于点父容器
    if (register_class(engine, ALGUI_CLASS_CHECK_BOX, sizeof(CheckBoxState), &check_box_proc)) {
        ++registered;
    }
    if (register_class(engine, ALGUI_CLASS_SWITCH, sizeof(SwitchState), &switch_proc)) {
        ++registered;
    }
    if (register_class(engine, ALGUI_CLASS_PROGRESS_BAR, sizeof(ProgressBarState),
                       &progress_bar_proc, ALG_CURSOR_ARROW, 0u)) {
        ++registered;
    }
    if (register_class(engine, ALGUI_CLASS_SLIDER, sizeof(SliderState), &slider_proc)) {
        ++registered;
    }
    if (register_class(engine, ALGUI_CLASS_GROUP_BOX, sizeof(GroupBoxState), &group_box_proc,
                       ALG_CURSOR_ARROW, 0u)) {
        ++registered;
    }
    // 第三批：滚动与布局（容器都可裁剪孩子；只有滚动区参与命中，行/列/网格是纯布局）
    if (register_class(engine, ALGUI_CLASS_SCROLL_VIEW, sizeof(ScrollViewState), &scroll_view_proc,
                       ALG_CURSOR_ARROW, ALG_WCF_INTERACTIVE)) {
        ++registered;
    }
    if (register_class(engine, ALGUI_CLASS_COLUMN, sizeof(LayoutState), &column_proc, ALG_CURSOR_ARROW, 0u)) {
        ++registered;
    }
    if (register_class(engine, ALGUI_CLASS_ROW, sizeof(LayoutState), &row_proc, ALG_CURSOR_ARROW, 0u)) {
        ++registered;
    }
    if (register_class(engine, ALGUI_CLASS_GRID, sizeof(LayoutState), &grid_proc, ALG_CURSOR_ARROW, 0u)) {
        ++registered;
    }
    // 第四批：列表视图（自绘表格：行不是控件，但表自己参与命中/聚焦/键盘导航）
    if (register_class(engine, ALGUI_CLASS_LIST_VIEW, sizeof(ListViewState), &list_view_proc,
                       ALG_CURSOR_ARROW)) {
        ++registered;
    }
    // 第五批：动画小组件（转圈 / 浮动提示 / 遮罩 / 分段控件）
    // 遮罩不聚焦（它是"挡板"，键盘焦点该留在原来的控件上），但参与命中（吃掉点击）
    if (register_class(engine, ALGUI_CLASS_SPINNER, sizeof(SpinnerState), &spinner_proc,
                       ALG_CURSOR_ARROW, 0u)) {
        ++registered;
    }
    if (register_class(engine, ALGUI_CLASS_TOAST, sizeof(ToastState), &toast_proc,
                       ALG_CURSOR_HAND, ALG_WCF_INTERACTIVE)) {
        ++registered;
    }
    if (register_class(engine, ALGUI_CLASS_OVERLAY, sizeof(OverlayState), &overlay_proc,
                       ALG_CURSOR_ARROW, ALG_WCF_INTERACTIVE)) {
        ++registered;
    }
    if (register_class(engine, ALGUI_CLASS_SEGMENTED, sizeof(SegmentedState), &segmented_proc)) {
        ++registered;
    }
    return registered;
}

// ---- 图标按钮 ----
void ALG_CALL algui_icon_button_set_icon(alg_widget* widget, alg_image* icon) {
    if (auto* state = static_cast<IconButtonState*>(state_of(widget, kIconMagic))) {
        state->icon = icon;
        alg_widget_invalidate(widget);
    }
}

void ALG_CALL algui_icon_button_set_icon_align(alg_widget* widget, int32_t align) {
    if (auto* state = static_cast<IconButtonState*>(state_of(widget, kIconMagic))) {
        state->align = align;
        alg_widget_invalidate(widget);
    }
}

void ALG_CALL algui_icon_button_set_icon_size(alg_widget* widget, float side) {
    if (auto* state = static_cast<IconButtonState*>(state_of(widget, kIconMagic))) {
        state->icon_side = side;
        alg_widget_invalidate(widget);
    }
}

void ALG_CALL algui_icon_button_set_gap(alg_widget* widget, float gap) {
    if (auto* state = static_cast<IconButtonState*>(state_of(widget, kIconMagic))) {
        state->gap = gap;
        alg_widget_invalidate(widget);
    }
}

// 几何/颜色的 setter 现在只是"写命名样式属性"的薄封装。
// 好处：样式表能用同一批名字改它（不需要给扩展控件专门写一套样式映射），
// 而"值没变就不重绘"这件事由内核统一处理，setter 里连 invalidate 都不用写。
void ALG_CALL algui_icon_button_set_radius(alg_widget* widget, float radius) {
    if (state_of(widget, kIconMagic) != nullptr) {
        alg_widget_set_style_number(widget, ALG_STYLE_BORDER_RADIUS, radius, ALG_STYLE_ANY_STATE);
    }
}

void ALG_CALL algui_icon_button_set_padding(alg_widget* widget, float padding_x) {
    if (state_of(widget, kIconMagic) != nullptr) {
        alg_widget_set_style_number(widget, ALG_STYLE_PADDING_X, padding_x, ALG_STYLE_ANY_STATE);
    }
}

void ALG_CALL algui_icon_button_set_bg(alg_widget* widget, int32_t state, alg_color color) {
    if (state < 0 || state >= ALG_STATE_COUNT) return;
    if (state_of(widget, kIconMagic) != nullptr) {
        alg_widget_set_style_color(widget, ALG_STYLE_BACKGROUND, color, state);
    }
}

void ALG_CALL algui_icon_button_set_fg(alg_widget* widget, int32_t state, alg_color color) {
    if (state < 0 || state >= ALG_STATE_COUNT) return;
    if (state_of(widget, kIconMagic) != nullptr) {
        alg_widget_set_style_color(widget, ALG_STYLE_TEXT_COLOR, color, state);
    }
}

int32_t ALG_CALL algui_icon_button_activations(alg_widget* widget) {
    const auto* state = static_cast<const IconButtonState*>(
        state_of(widget, kIconMagic));
    return state != nullptr ? state->activations : 0;
}

// ---- 状态图片按钮 ----
void ALG_CALL algui_image_button_set_image(alg_widget* widget, int32_t state, alg_image* image) {
    if (state < 0 || state >= ALG_STATE_COUNT) return;
    if (auto* data = static_cast<ImageButtonState*>(state_of(widget, kImageMagic))) {
        data->images[state] = image;
        alg_widget_invalidate(widget);
    }
}

void ALG_CALL algui_image_button_set_states_in_row(alg_widget* widget, int32_t count) {
    if (auto* state = static_cast<ImageButtonState*>(state_of(widget, kImageMagic))) {
        state->states_in_row = count > 0 ? count : 1;
        alg_widget_invalidate(widget);
    }
}

void ALG_CALL algui_image_button_set_nine_margins(alg_widget* widget, float left, float top,
                                                  float right, float bottom) {
    if (auto* state = static_cast<ImageButtonState*>(state_of(widget, kImageMagic))) {
        state->nine_l = left;
        state->nine_t = top;
        state->nine_r = right;
        state->nine_b = bottom;
        alg_widget_invalidate(widget);
    }
}

void ALG_CALL algui_image_button_set_text_color(alg_widget* widget, alg_color normal,
                                                alg_color disabled) {
    if (auto* state = static_cast<ImageButtonState*>(state_of(widget, kImageMagic))) {
        state->fg_normal = normal;
        state->fg_disabled = disabled;
        alg_widget_invalidate(widget);
    }
}

int32_t ALG_CALL algui_image_button_activations(alg_widget* widget) {
    const auto* state = static_cast<const ImageButtonState*>(
        state_of(widget, kImageMagic));
    return state != nullptr ? state->activations : 0;
}

// ---- 编辑框 ----
// 读光标/长度这类查询都从**当前文本**算，不信任控件里存着的字节偏移：
// 外部随时可能用 alg_widget_set_text（或 JSON 的 text）换掉整段文本。
int32_t ALG_CALL algui_edit_box_caret(alg_widget* widget) {
    const auto* state = static_cast<const EditBoxState*>(state_of(widget, kEditMagic));
    if (state == nullptr) return 0;
    return clusters_before(widget_text(widget), static_cast<size_t>(state->caret_bytes));
}

void ALG_CALL algui_edit_box_set_caret(alg_widget* widget, int32_t cluster_index) {
    auto* state = static_cast<EditBoxState*>(state_of(widget, kEditMagic));
    if (state == nullptr) return;
    const std::string text = widget_text(widget);
    state->caret_bytes = static_cast<int32_t>(bytes_of_cluster(text, cluster_index < 0 ? 0 : cluster_index));
    edit_touch(widget, state);
}

int32_t ALG_CALL algui_edit_box_length(alg_widget* widget) {
    if (state_of(widget, kEditMagic) == nullptr) return 0;
    return cluster_count(widget_text(widget));
}

int32_t ALG_CALL algui_edit_box_edit_count(alg_widget* widget) {
    const auto* state = static_cast<const EditBoxState*>(state_of(widget, kEditMagic));
    return state != nullptr ? state->edits : 0;
}

int32_t ALG_CALL algui_edit_box_caret_visible(alg_widget* widget) {
    const auto* state = static_cast<const EditBoxState*>(state_of(widget, kEditMagic));
    return state != nullptr ? state->caret_on : 0;
}

// 下面这些既是 setter，也是样式属性写入 —— 一行都不多写：
// “值没变就不重绘、就动版本号”那件事由内核的命名样式属性统一负责。
void ALG_CALL algui_edit_box_set_readonly(alg_widget* widget, int32_t readonly) {
    if (state_of(widget, kEditMagic) == nullptr) return;
    alg_widget_set_style_number(widget, ALGUI_STYLE_READONLY, readonly ? 1.0f : 0.0f,
                                ALG_STYLE_ANY_STATE);
}

void ALG_CALL algui_edit_box_set_password(alg_widget* widget, int32_t password) {
    if (state_of(widget, kEditMagic) == nullptr) return;
    alg_widget_set_style_number(widget, ALGUI_STYLE_PASSWORD, password ? 1.0f : 0.0f,
                                ALG_STYLE_ANY_STATE);
}

void ALG_CALL algui_edit_box_set_max_length(alg_widget* widget, int32_t clusters) {
    if (state_of(widget, kEditMagic) == nullptr) return;
    alg_widget_set_style_number(widget, ALGUI_STYLE_MAX_LENGTH,
                                clusters > 0 ? static_cast<float>(clusters) : 0.0f,
                                ALG_STYLE_ANY_STATE);
}

void ALG_CALL algui_edit_box_set_placeholder(alg_widget* widget, const char* text_utf8) {
    if (state_of(widget, kEditMagic) == nullptr) return;
    alg_widget_set_style_string(widget, ALGUI_STYLE_PLACEHOLDER,
                                text_utf8 != nullptr ? text_utf8 : "", ALG_STYLE_ANY_STATE);
}

void ALG_CALL algui_edit_box_focus(alg_widget* widget) {
    if (state_of(widget, kEditMagic) == nullptr) return;
    alg_widget_set_focus(widget);      // 聚焦事件 → 光标开始闪（不需要在这里碰私有状态）
}

// ---- 复选框 / 开关 ----
// 勾选状态就是内核的 checked（复合框的点击翻转、空格激活都由内核做），这里只做类型校验，
// 让"把编辑框句柄传给复选框 setter"这种事被静默拒绝而不是写坏别人的状态。
void ALG_CALL algui_check_box_set_checked(alg_widget* widget, int32_t checked) {
    if (state_of(widget, kCheckMagic) == nullptr) return;
    alg_button_set_checked(widget, checked);
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_check_box_is_checked(alg_widget* widget) {
    if (state_of(widget, kCheckMagic) == nullptr) return 0;
    return alg_button_is_checked(widget);
}

void ALG_CALL algui_switch_set_on(alg_widget* widget, int32_t on) {
    if (state_of(widget, kSwitchMagic) == nullptr) return;
    alg_button_set_checked(widget, on);
    // 动画由 tick 推进；这里只把"该动了"这件事交给控件自己（下一次绘制会要帧）
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_switch_is_on(alg_widget* widget) {
    if (state_of(widget, kSwitchMagic) == nullptr) return 0;
    return alg_button_is_checked(widget);
}

float ALG_CALL algui_switch_anim(alg_widget* widget) {
    const auto* state = static_cast<const SwitchState*>(state_of(widget, kSwitchMagic));
    return state != nullptr ? state->anim : 0.0f;
}

// ---- 进度条 ----
void ALG_CALL algui_progress_bar_set_progress(alg_widget* widget, float progress) {
    if (state_of(widget, kProgressMagic) == nullptr) return;
    alg_widget_set_style_number(widget, ALGUI_STYLE_PROGRESS, clamp_float(progress, 0.0f, 1.0f),
                                ALG_STYLE_ANY_STATE);
}

float ALG_CALL algui_progress_bar_progress(alg_widget* widget) {
    if (state_of(widget, kProgressMagic) == nullptr) return 0.0f;
    return clamp_float(style_num(widget, ALGUI_STYLE_PROGRESS, 0.0f), 0.0f, 1.0f);
}

// ---- 滑块 ----
void ALG_CALL algui_slider_set_value(alg_widget* widget, float value) {
    if (state_of(widget, kSliderMagic) == nullptr) return;
    alg_widget_set_style_number(widget, ALGUI_STYLE_SLIDER_VALUE,
                                clamp_float(value, slider_min(widget), slider_max(widget)),
                                ALG_STYLE_ANY_STATE);
}

float ALG_CALL algui_slider_value(alg_widget* widget) {
    if (state_of(widget, kSliderMagic) == nullptr) return 0.0f;
    return slider_value(widget);
}

void ALG_CALL algui_slider_set_range(alg_widget* widget, float min_value, float max_value) {
    if (state_of(widget, kSliderMagic) == nullptr) return;
    if (max_value <= min_value) return;                 // 非法区间：拒绝，而不是留下除零的坑
    alg_widget_set_style_number(widget, ALGUI_STYLE_SLIDER_MIN, min_value, ALG_STYLE_ANY_STATE);
    alg_widget_set_style_number(widget, ALGUI_STYLE_SLIDER_MAX, max_value, ALG_STYLE_ANY_STATE);
    algui_slider_set_value(widget, slider_value(widget));   // 夹回新区间
}

void ALG_CALL algui_slider_on_change(alg_widget* widget, algui_slider_change_fn fn, void* user) {
    auto* state = static_cast<SliderState*>(state_of(widget, kSliderMagic));
    if (state == nullptr) return;
    state->on_change = fn;
    state->user = user;
}

// ---- 第三批：滚动与布局 ----
void ALG_CALL algui_layout_apply(alg_widget* widget) {
    // 按类分派（每个布局容器的状态块里有个魔数，与别的扩展控件同一套做法）：
    // 于是"立即结算一次布局"只依赖控件自己，调用方不需要知道它是什么类。
    // **先结算孩子再结算自己**（后序）：父容器的规则会覆盖孩子的矩形，
    // 但孩子自己的规则（比如 fill-parent）得先算好，父容器才好摆它。
    if (widget == nullptr) return;
    const int32_t count = alg_widget_child_count(widget);
    for (int32_t i = 0; i < count; ++i) {
        alg_widget* child = alg_widget_child_at(widget, i);
        if (child != nullptr && alg_widget_user_data(child) != nullptr) {
            algui_layout_apply(child);            // 递归（只有自定义控件才可能是布局容器）
        }
    }

    auto* state = static_cast<LayoutState*>(alg_widget_user_data(widget));
    if (state == nullptr) return;
    switch (state->magic) {
        case kColumnMagic: flow_layout(widget, FlowAxis::Vertical); break;
        case kRowMagic:    flow_layout(widget, FlowAxis::Horizontal); break;
        case kGridMagic:   grid_layout(widget); break;
        case kScrollMagic: scroll_view_settle(widget, reinterpret_cast<ScrollViewState*>(state)); break;
        case kOverlayMagic: overlay_center_children(widget); break;   // 遮罩兼任"居中容器"
        default: return;
    }
    alg_widget_invalidate(widget);
}

float ALG_CALL algui_scroll_view_offset(alg_widget* widget) {
    const auto* state = static_cast<const ScrollViewState*>(state_of(widget, kScrollMagic));
    return state != nullptr ? state->offset : 0.0f;
}

void ALG_CALL algui_scroll_view_set_offset(alg_widget* widget, float offset) {
    auto* state = static_cast<ScrollViewState*>(state_of(widget, kScrollMagic));
    if (state == nullptr) return;
    state->offset = offset;
    scroll_view_settle(widget, state);
    alg_widget_invalidate(widget);
}

float ALG_CALL algui_scroll_view_content_height(alg_widget* widget) {
    auto* state = static_cast<ScrollViewState*>(state_of(widget, kScrollMagic));
    if (state == nullptr) return 0.0f;
    scroll_view_settle(widget, state);
    return state->content_h;
}

int ALG_CALL algui_scroll_view_scroll_to(alg_widget* widget, alg_widget* child) {
    auto* state = static_cast<ScrollViewState*>(state_of(widget, kScrollMagic));
    if (state == nullptr || child == nullptr) return 0;
    scroll_view_settle(widget, state);
    const alg_rect body = alg_widget_get_bounds(widget);
    const alg_rect target = alg_widget_get_bounds(child);
    const float top = target.y - body.y;                 // 相对视口
    const float bottom = top + target.h;
    float want = state->offset;
    if (top < 0.0f) want += top;                          // 在上方 → 往上滚
    else if (bottom > body.h) want += bottom - body.h;    // 在下方 → 往下滚
    if (want == state->offset) return 0;
    state->offset = want;
    scroll_view_settle(widget, state);
    alg_widget_invalidate(widget);
    return 1;
}

// ---- 列表视图：对外 API（全部是"改状态 + 重绘"的薄封装）-------------------
void ALG_CALL algui_list_view_set_columns(alg_widget* widget, const float* widths,
                                          const char* const* titles, int32_t count) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr || widths == nullptr || count < 0) return;
    if (count > kMaxListColumns) count = kMaxListColumns;
    state->widths.assign(widths, widths + count);
    state->aligns.assign(static_cast<size_t>(count), static_cast<int32_t>(ALG_ALIGN_LEFT));
    state->header.assign(static_cast<size_t>(count), std::string());
    if (titles != nullptr) {
        for (int32_t c = 0; c < count; ++c) {
            state->header[static_cast<size_t>(c)] = titles[c] != nullptr ? titles[c] : "";
        }
    }
    state->columns = count;
    alg_widget_invalidate(widget);
}

void ALG_CALL algui_list_view_set_column_align(alg_widget* widget, int32_t column, int32_t align) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    if (column < 0 || column >= static_cast<int32_t>(state->aligns.size())) return;
    if (align != ALG_ALIGN_LEFT && align != ALG_ALIGN_CENTER && align != ALG_ALIGN_RIGHT) return;
    state->aligns[static_cast<size_t>(column)] = align;
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_list_view_add_row(alg_widget* widget, const char* const* cells,
                                         int32_t count) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr || state->columns <= 0) return -1;
    const int32_t row = state->rows;
    for (int32_t c = 0; c < state->columns; ++c) {
        state->cells.push_back(c < count && cells != nullptr && cells[c] != nullptr ? cells[c] : "");
        state->cell_colors.push_back(alg_color{0, 0, 0, 0});
    }
    state->rows += 1;
    const alg_rect body = alg_widget_get_bounds(widget);
    list_clamp(widget, *state, body);
    alg_widget_invalidate(widget);
    return row;
}

void ALG_CALL algui_list_view_clear_rows(alg_widget* widget) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    state->cells.clear();
    state->cell_colors.clear();
    state->rows = 0;
    state->selected = -1;
    state->hover = -1;
    state->offset = 0.0f;
    alg_widget_invalidate(widget);
}

void ALG_CALL algui_list_view_set_cell_text(alg_widget* widget, int32_t row, int32_t column,
                                            const char* text_utf8) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    if (row < 0 || row >= state->rows || column < 0 || column >= state->columns) return;
    const size_t index = static_cast<size_t>(row) * static_cast<size_t>(state->columns) +
                         static_cast<size_t>(column);
    if (index >= state->cells.size()) return;
    state->cells[index] = text_utf8 != nullptr ? text_utf8 : "";
    alg_widget_invalidate(widget);
}

void ALG_CALL algui_list_view_set_cell_color(alg_widget* widget, int32_t row, int32_t column,
                                             alg_color color) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    if (row < 0 || row >= state->rows || column < 0 || column >= state->columns) return;
    const size_t index = static_cast<size_t>(row) * static_cast<size_t>(state->columns) +
                         static_cast<size_t>(column);
    if (index >= state->cell_colors.size()) return;
    state->cell_colors[index] = color;
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_list_view_row_count(alg_widget* widget) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    return state != nullptr ? state->rows : 0;
}

int32_t ALG_CALL algui_list_view_selected(alg_widget* widget) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    return state != nullptr ? state->selected : -1;
}

void ALG_CALL algui_list_view_set_selected(alg_widget* widget, int32_t index) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    if (index < -1 || index >= state->rows) return;
    // 程序化选中**不发回调**（与"用户点了"区分开，和 ExDUIR 的 set_select 一致）
    if (state->selected == index) return;
    state->selected = index;
    alg_widget_invalidate(widget);
}

void ALG_CALL algui_list_view_scroll_to_row(alg_widget* widget, int32_t index) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    if (index < 0 || index >= state->rows) return;
    list_scroll_to_row(widget, *state, index);
}

float ALG_CALL algui_list_view_scroll(alg_widget* widget) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    return state != nullptr ? state->offset : 0.0f;
}

void ALG_CALL algui_list_view_set_scroll(alg_widget* widget, float offset) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    state->offset = offset;
    list_clamp(widget, *state, alg_widget_get_bounds(widget));
    alg_widget_invalidate(widget);
}

void ALG_CALL algui_list_view_on_select(alg_widget* widget, algui_list_select_fn fn, void* user) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    state->on_select = fn;
    state->select_user = user;
}

// ---- 浮动提示：弹一条 + 往上叠 -------------------------------------------
alg_widget* ALG_CALL algui_toast_show(alg_widget* parent, const char* text_utf8, int32_t kind) {
    if (parent == nullptr || text_utf8 == nullptr) return nullptr;
    const alg_rect body = alg_widget_get_bounds(parent);
    const float w = 280.0f;
    const float h = 44.0f;
    const float margin = 20.0f;
    const float gap = 8.0f;

    // 往上叠：已有的提示（同父、同类）都往上顶一格。
    // 这里用的是 v0.9 ③ 加的控件树查询 + 魔数校验 —— 不需要任何"提示管理器"。
    int32_t stacked = 0;
    const int32_t count = alg_widget_child_count(parent);
    for (int32_t i = 0; i < count; ++i) {
        alg_widget* child = alg_widget_child_at(parent, i);
        if (state_of(child, kToastMagic) == nullptr) continue;
        alg_rect r = alg_widget_get_bounds(child);
        r.y -= (h + gap);
        alg_widget_set_bounds(child, &r);
        ++stacked;
    }

    const alg_rect rect{body.x + body.w - w - margin, body.y + body.h - h - margin, w, h};
    alg_widget* toast = alg_widget_create_ex(parent, ALGUI_CLASS_TOAST, &rect);
    if (toast == nullptr) return nullptr;
    alg_widget_set_text(toast, text_utf8);
    // kind 只影响底色：0=深色 1=绿 2=橙 3=红
    static const alg_color kinds[4] = {{23, 26, 33, 240},
                                       {22, 163, 74, 240},
                                       {217, 119, 6, 240},
                                       {220, 38, 38, 240}};
    const int32_t k = (kind >= 0 && kind < 4) ? kind : 0;
    alg_widget_set_style_color_all(toast, ALG_STYLE_BACKGROUND, kinds[k]);
    alg_widget_set_style_color_all(toast, ALG_STYLE_TEXT_COLOR, kToastFg);
    alg_widget_set_style_number(toast, ALG_STYLE_BORDER_RADIUS, 10.0f, ALG_STYLE_ANY_STATE);
    (void)stacked;
    return toast;
}

void ALG_CALL algui_toast_dismiss(alg_widget* widget) {
    auto* state = static_cast<ToastState*>(state_of(widget, kToastMagic));
    if (state == nullptr || state->closing || state->closed) return;
    toast_begin(widget, state);
}

void ALG_CALL algui_toast_on_close(alg_widget* widget, algui_toast_close_fn fn, void* user) {
    auto* state = static_cast<ToastState*>(state_of(widget, kToastMagic));
    if (state == nullptr) return;
    state->on_close = fn;
    state->close_user = user;
}

int32_t ALG_CALL algui_toast_count(alg_widget* parent) {
    if (parent == nullptr) return 0;
    int32_t live = 0;
    const int32_t count = alg_widget_child_count(parent);
    for (int32_t i = 0; i < count; ++i) {
        alg_widget* child = alg_widget_child_at(parent, i);
        if (state_of(child, kToastMagic) != nullptr) ++live;
    }
    return live;
}

// ---- 分段控件 -------------------------------------------------------------
int32_t ALG_CALL algui_segmented_add(alg_widget* widget, const char* text_utf8) {
    auto* state = static_cast<SegmentedState*>(state_of(widget, kSegmentedMagic));
    if (state == nullptr) return -1;
    state->items.push_back(text_utf8 != nullptr ? text_utf8 : "");
    alg_widget_invalidate(widget);
    return static_cast<int32_t>(state->items.size()) - 1;
}

int32_t ALG_CALL algui_segmented_selected(alg_widget* widget) {
    const auto* state = static_cast<const SegmentedState*>(state_of(widget, kSegmentedMagic));
    return state != nullptr ? state->selected : -1;
}

void ALG_CALL algui_segmented_set_selected(alg_widget* widget, int32_t index) {
    auto* state = static_cast<SegmentedState*>(state_of(widget, kSegmentedMagic));
    if (state == nullptr) return;
    if (index < 0 || index >= static_cast<int32_t>(state->items.size())) return;
    // 程序化切换不发回调（与"用户点了"区分开）
    if (state->selected == index) return;
    state->selected = index;
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_segmented_count(alg_widget* widget) {
    const auto* state = static_cast<const SegmentedState*>(state_of(widget, kSegmentedMagic));
    return state != nullptr ? static_cast<int32_t>(state->items.size()) : 0;
}

void ALG_CALL algui_segmented_on_change(alg_widget* widget, algui_segmented_change_fn fn,
                                        void* user) {
    auto* state = static_cast<SegmentedState*>(state_of(widget, kSegmentedMagic));
    if (state == nullptr) return;
    state->on_change = fn;
    state->change_user = user;
}

} // extern "C"
