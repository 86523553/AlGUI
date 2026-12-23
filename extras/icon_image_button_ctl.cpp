#include <algui/algui.h>
#include <algui/algui_extras.h>

#include "extras_components.h"
#include "shared/extras_draw.h"
#include "shared/extras_util.h"
#include "shared/popup_layer.h"
#include "shared/utf8.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace {

// 图标按钮
struct IconButtonState {
    uint32_t   magic = 0;
    alg_image icon =  0;
    int32_t    align = ALGUI_ICON_LEFT;
    float      icon_side = 0.0f;      ///< <=0 → 用图像原始高度
    float      gap = 8.0f;
    int32_t    activations = 0;
    // 颜色与几何不再存这里：它们走命名样式属性（alg_widget_style_*），
    // 于是一份样式表就能改扩展控件的外观 —— 与内置按钮走的是同一条通道。
    // 只有"图标本身"和"图标怎么摆"留作控件私有状态。
};

// 读取实例数据前校验类型标记。
constexpr uint32_t kIconMagic  = 0x49434F4Eu;  // 'ICON'
constexpr uint32_t kImageMagic = 0x494D4742u;  // 'IMGB'

int32_t ALG_CALL icon_button_proc(alg_widget self, int32_t event,
                                  const alg_widget_event_info* info, void* /*user*/) {
    // proc 只可能被这个类调用，所以这里不需要魔数校验（INIT 时魔数还是 0，校验会把自己挡掉）
    auto* state = static_cast<IconButtonState*>(alg_widget_user_data(self));
    if (state == nullptr) return 0;

    switch (event) {
        case ALG_WE_INIT:
            // user_data 是零初始化原始内存，必须在这里把每个字段写实
            // 颜色/几何走样式属性，所以这里只初始化控件私有字段
            state->magic = kIconMagic;
            state->icon = 0;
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

            // 颜色与几何从命名样式属性读：默认值在这里当 fallback，
            // 样式表（或 setter）写过就用写过的值。扩展控件因此天然可被样式化。
            const alg_color base = index == ALG_STATE_PRESSED ? alg_color{44, 76, 128, 255}
                                 : index == ALG_STATE_HOVER ? alg_color{80, 124, 198, 255}
                                 : alg_color{62, 102, 168, 255};
            const alg_color bg = alg_widget_style_color(self, ALG_STYLE_BACKGROUND, base, index);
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
            alg_image icon = alg_widget_style_image(self, ALG_STYLE_BACKGROUND_IMAGE, 0, index);
            if (icon == 0) {
                icon = alg_widget_style_image(self, ALG_STYLE_BACKGROUND_IMAGE, 0,
                                              ALG_STYLE_ANY_STATE);
            }
            if (icon == 0) icon = state->icon;

            float icon_w = 0.0f;
            float icon_h = 0.0f;
            if (icon != 0) {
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
            const bool has_icon = icon != 0 && icon_w > 0.0f;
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

// 状态图片按钮
struct ImageButtonState {
    uint32_t   magic = 0;
    alg_image images[ALG_STATE_COUNT]{};
    int32_t    states_in_row = 1;      ///< 一张横排精灵图里有几格
    int32_t    mode = ALGUI_IMAGE_AUTO; ///< 取图方式；0 = 自动（见头文件里"0 必须是自动"的说明）
    float      nine_l = 0.0f, nine_t = 0.0f, nine_r = 0.0f, nine_b = 0.0f;
    alg_color  fg_normal{240, 244, 250, 255};
    alg_color  fg_disabled{168, 170, 176, 255};
    int32_t    activations = 0;
};

/// 九宫边距是否已设置（全 0 视为没设）
bool image_button_has_nine(const ImageButtonState* s) {
    return s->nine_l > 0.0f || s->nine_t > 0.0f || s->nine_r > 0.0f || s->nine_b > 0.0f;
}

/// mode 为 0 时根据是否设置九宫格边距自动选择。
int32_t image_button_mode_of(const ImageButtonState* s) {
    if (s->mode != ALGUI_IMAGE_AUTO) return s->mode;
    return image_button_has_nine(s) ? ALGUI_IMAGE_NINE : ALGUI_IMAGE_STRETCH;
}

/// 某状态该取第几格（0 基）。
/// 精灵图模式 = 状态索引（越界夹到 0）；每态一图模式 = 恒为 0（每张图只有一格）。
/// 绘制与查询共用这一份：否则"决定逻辑"和"实际画出来的"会各算各的。
int32_t image_button_cell_of(const ImageButtonState* s, int32_t visual) {
    if (s->states_in_row > 1) return (visual >= 0 && visual < s->states_in_row) ? visual : 0;
    return 0;
}

/// 某状态实际会画的图（含回退链：样式 background-image → set_image(该状态) → 正常态图）。
/// 回退顺序与 paint 里完全一致，改一处必须改两处 —— 所以两个查询都把这段复用了。
alg_image image_button_image_of(alg_widget self, ImageButtonState* s, int32_t visual) {
    alg_image image = alg_widget_style_image(self, ALG_STYLE_BACKGROUND_IMAGE, 0, visual);
    if (image == 0) image = s->images[visual];
    if (image == 0) image = s->images[ALG_STATE_NORMAL];
    return image;
}

int32_t ALG_CALL image_button_proc(alg_widget self, int32_t event,
                                   const alg_widget_event_info* info, void* /*user*/) {
    auto* state = static_cast<ImageButtonState*>(alg_widget_user_data(self));
    if (state == nullptr) return 0;

    switch (event) {
        case ALG_WE_INIT:
            state->magic = kImageMagic;
            for (int i = 0; i < ALG_STATE_COUNT; ++i) state->images[i] = 0;
            state->states_in_row = 1;
            state->mode = ALGUI_IMAGE_AUTO;   // 零初始化本来就给 0，写实一遍免得日后改成哨兵值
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

            // 精灵图先选择状态帧，九宫格按边距分别缩放。
            const alg_image image = image_button_image_of(self, state, visual);
            const int32_t cell = image_button_cell_of(state, visual);
            // 仅单图缺少状态素材时淡化，精灵图和独立状态图片保持原样。
            const bool single = cells == 1 && !state->images[visual] &&
                                !alg_widget_style_has(self, ALG_STYLE_BACKGROUND_IMAGE, visual);
            const uint8_t opacity = single && visual == ALG_STATE_PRESSED ? 202
                                  : single && visual == ALG_STATE_HOVER ? 235 : 255;
            if (image == 0) return 0;

            const alg_rect body = alg_widget_get_bounds(self);
            const alg_size image_size = alg_image_size(image);
            const float cell_w = (cells > 0) ? image_size.w / static_cast<float>(cells) : image_size.w;
            const alg_rect src{cell * cell_w, 0.0f, cell_w, image_size.h};

            switch (image_button_mode_of(state)) {
                case ALGUI_IMAGE_NINE:
                    alg_canvas_draw_image_nine(canvas, image, &body, &src, state->nine_l,
                                               state->nine_t, state->nine_r, state->nine_b, opacity);
                    break;
                case ALGUI_IMAGE_TILE: {
                    // 平铺：按源图的原始尺寸重复（不是缩放），并裁到控件矩形内 ——
                    // 不裁的话边缘会溢出，圆角控件上尤其明显。
                    alg_canvas_push_clip_rect(canvas, &body);
                    const float tw = src.w > 0.0f ? src.w : 1.0f;
                    const float th = src.h > 0.0f ? src.h : 1.0f;
                    for (float y = body.y; y < body.y + body.h; y += th) {
                        for (float x = body.x; x < body.x + body.w; x += tw) {
                            alg_rect dst{x, y, tw, th};
                            alg_canvas_draw_image_rect(canvas, image, &dst, &src, opacity);
                        }
                    }
                    alg_canvas_pop_clip(canvas);
                    break;
                }
                case ALGUI_IMAGE_STRETCH:
                default:
                    alg_canvas_draw_image_rect(canvas, image, &body, &src, opacity);
                    break;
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

} // namespace

// 图标按钮
void ALG_CALL algui_icon_button_set_icon(alg_widget widget, alg_image icon) {
    if (auto* state = static_cast<IconButtonState*>(state_of(widget, kIconMagic))) {
        state->icon = icon;
        alg_widget_invalidate(widget);
    }
}

void ALG_CALL algui_icon_button_set_icon_align(alg_widget widget, int32_t align) {
    if (auto* state = static_cast<IconButtonState*>(state_of(widget, kIconMagic))) {
        state->align = align;
        alg_widget_invalidate(widget);
    }
}

void ALG_CALL algui_icon_button_set_icon_size(alg_widget widget, float side) {
    if (auto* state = static_cast<IconButtonState*>(state_of(widget, kIconMagic))) {
        state->icon_side = side;
        alg_widget_invalidate(widget);
    }
}

void ALG_CALL algui_icon_button_set_gap(alg_widget widget, float gap) {
    if (auto* state = static_cast<IconButtonState*>(state_of(widget, kIconMagic))) {
        state->gap = gap;
        alg_widget_invalidate(widget);
    }
}

// 几何/颜色的 setter 现在只是"写命名样式属性"的薄封装。
// 好处：样式表能用同一批名字改它（不需要给扩展控件专门写一套样式映射），
// 而"值没变就不重绘"这件事由内核统一处理，setter 里连 invalidate 都不用写。
void ALG_CALL algui_icon_button_set_radius(alg_widget widget, float radius) {
    if (state_of(widget, kIconMagic) != nullptr) {
        alg_widget_set_style_number(widget, ALG_STYLE_BORDER_RADIUS, radius, ALG_STYLE_ANY_STATE);
    }
}

void ALG_CALL algui_icon_button_set_padding(alg_widget widget, float padding_x) {
    if (state_of(widget, kIconMagic) != nullptr) {
        alg_widget_set_style_number(widget, ALG_STYLE_PADDING_X, padding_x, ALG_STYLE_ANY_STATE);
    }
}

void ALG_CALL algui_icon_button_set_bg(alg_widget widget, int32_t state, alg_color color) {
    if (state < 0 || state >= ALG_STATE_COUNT) return;
    if (state_of(widget, kIconMagic) != nullptr) {
        alg_widget_set_style_color(widget, ALG_STYLE_BACKGROUND, color, state);
    }
}

void ALG_CALL algui_icon_button_set_fg(alg_widget widget, int32_t state, alg_color color) {
    if (state < 0 || state >= ALG_STATE_COUNT) return;
    if (state_of(widget, kIconMagic) != nullptr) {
        alg_widget_set_style_color(widget, ALG_STYLE_TEXT_COLOR, color, state);
    }
}

int32_t ALG_CALL algui_icon_button_activations(alg_widget widget) {
    const auto* state = static_cast<const IconButtonState*>(
        state_of(widget, kIconMagic));
    return state != nullptr ? state->activations : 0;
}

// 状态图片按钮
void ALG_CALL algui_image_button_set_image(alg_widget widget, int32_t state, alg_image image) {
    if (state < 0 || state >= ALG_STATE_COUNT) return;
    if (auto* data = static_cast<ImageButtonState*>(state_of(widget, kImageMagic))) {
        data->images[state] = image;
        alg_widget_invalidate(widget);
    }
}

void ALG_CALL algui_image_button_set_states_in_row(alg_widget widget, int32_t count) {
    if (auto* state = static_cast<ImageButtonState*>(state_of(widget, kImageMagic))) {
        state->states_in_row = count > 0 ? count : 1;
        alg_widget_invalidate(widget);
    }
}

void ALG_CALL algui_image_button_set_mode(alg_widget widget, int32_t mode) {
    if (auto* state = static_cast<ImageButtonState*>(state_of(widget, kImageMagic))) {
        const bool known = mode == ALGUI_IMAGE_AUTO || mode == ALGUI_IMAGE_STRETCH ||
                           mode == ALGUI_IMAGE_NINE || mode == ALGUI_IMAGE_TILE;
        // 非法选项恢复为自动模式。
        state->mode = known ? mode : ALGUI_IMAGE_AUTO;
        alg_widget_invalidate(widget);
    }
}

int32_t ALG_CALL algui_image_button_mode(alg_widget widget) {
    if (auto* state = static_cast<ImageButtonState*>(state_of(widget, kImageMagic))) {
        return image_button_mode_of(state);
    }
    return ALGUI_IMAGE_STRETCH;
}

int32_t ALG_CALL algui_image_button_cell_for_state(alg_widget widget, int32_t state) {
    if (auto* s = static_cast<ImageButtonState*>(state_of(widget, kImageMagic))) {
        const int32_t visual = (state >= 0 && state < ALG_STATE_COUNT) ? state : ALG_STATE_NORMAL;
        return image_button_cell_of(s, visual);
    }
    return 0;
}

alg_image ALG_CALL algui_image_button_image_for_state(alg_widget widget, int32_t state) {
    if (auto* s = static_cast<ImageButtonState*>(state_of(widget, kImageMagic))) {
        const int32_t visual = (state >= 0 && state < ALG_STATE_COUNT) ? state : ALG_STATE_NORMAL;
        return image_button_image_of(widget, s, visual);
    }
    return 0;
}

void ALG_CALL algui_image_button_set_nine_margins(alg_widget widget, float left, float top,
                                                  float right, float bottom) {
    if (auto* state = static_cast<ImageButtonState*>(state_of(widget, kImageMagic))) {
        state->nine_l = left;
        state->nine_t = top;
        state->nine_r = right;
        state->nine_b = bottom;
        alg_widget_invalidate(widget);
    }
}

void ALG_CALL algui_image_button_set_text_color(alg_widget widget, alg_color normal,
                                                alg_color disabled) {
    if (auto* state = static_cast<ImageButtonState*>(state_of(widget, kImageMagic))) {
        state->fg_normal = normal;
        state->fg_disabled = disabled;
        alg_widget_invalidate(widget);
    }
}

int32_t ALG_CALL algui_image_button_activations(alg_widget widget) {
    const auto* state = static_cast<const ImageButtonState*>(
        state_of(widget, kImageMagic));
    return state != nullptr ? state->activations : 0;
}

int32_t algui_icon_image_button_ctl_register_self_0(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_ICON_BUTTON;
    cls.user_data_size = static_cast<uint32_t>(sizeof(IconButtonState));
    cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE | ALG_WCF_PRESS_PREVIEW;
    cls.cursor = ALG_CURSOR_HAND;
    cls.proc = &icon_button_proc;
    cls.user = nullptr;
    return alg_widget_class_register(engine, &cls) ? 1 : 0;
}

int32_t algui_icon_image_button_ctl_register_self_1(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_IMAGE_BUTTON;
    cls.user_data_size = static_cast<uint32_t>(sizeof(ImageButtonState));
    cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE | ALG_WCF_PRESS_PREVIEW;
    cls.cursor = ALG_CURSOR_HAND;
    cls.proc = &image_button_proc;
    cls.user = nullptr;
    return alg_widget_class_register(engine, &cls) ? 1 : 0;
}
