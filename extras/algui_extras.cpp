// ============================================================================
//  扩展控件实现（只用公共 C ABI）
//
//  这个文件刻意不 include 任何内核头文件 —— 它编译时只看得到 include/algui/*.h。
//  如果哪天这里需要加个 #include "core/..."，就说明扩展点设计得不够，应该补 ABI。
// ============================================================================
#include <algui/algui.h>
#include <algui/algui_extras.h>

#include <cstring>
#include <string>
#include <string_view>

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

/// 注册一个控件类的小工具
bool register_class(alg_engine* engine, const char* name, uint32_t user_data_size,
                    alg_widget_proc proc, int32_t cursor = ALG_CURSOR_HAND) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = name;
    cls.user_data_size = user_data_size;
    cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE;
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

} // extern "C"
