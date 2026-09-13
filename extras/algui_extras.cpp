// ============================================================================
//  扩展控件实现（只用公共 C ABI）
//
//  这个文件刻意不 include 任何内核头文件 —— 它编译时只看得到 include/algui/*.h。
//  如果哪天这里需要加个 #include "core/..."，就说明扩展点设计得不够，应该补 ABI。
// ============================================================================
#include <algui/algui.h>
#include <algui/algui_extras.h>

#include <cstring>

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

/// 注册一个控件类的小工具
bool register_class(alg_engine* engine, const char* name, uint32_t user_data_size,
                    alg_widget_proc proc) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = name;
    cls.user_data_size = user_data_size;
    cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE;
    cls.cursor = ALG_CURSOR_HAND;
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

} // extern "C"
