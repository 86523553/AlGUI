#include <algui/algui.h>
#include "shared/control_proc.h"
#include <algui/algui_extras.h>

#include "extras_components.h"
#include "shared/extras_draw.h"
#include "shared/extras_util.h"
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

struct CheckBoxState { uint32_t magic = 0; };

constexpr uint32_t kCheckMagic = 0x43484B42u;  // 'CHKB'

int32_t check_box_proc(alg_widget self, int32_t event, const alg_widget_event_info* info,
                       CheckBoxState* /*state*/) {
    if (event == ALG_WE_INIT) {
        alg_button_set_checkable(self, 1);
        return 1;
    }

    switch (event) {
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
            const int32_t box_slot = (is_checked && slot != ALG_STATE_DISABLED) ? ALG_STATE_CHECKED : slot;
            const float radius = style_num(self, ALG_STYLE_BORDER_RADIUS, 4.0f);
            const float border_w = style_num(self, ALG_STYLE_BORDER_WIDTH, 2.0f);
            const alg_color bg = indicator_color(self, ALG_STYLE_BACKGROUND, slot, is_checked != 0,
                                                 {}, kCheckBgOn);
            const alg_color border = indicator_color(self, ALG_STYLE_BORDER_COLOR, slot, is_checked != 0,
                                                     kCheckBorderOff, kCheckBorderOn);

            if (bg.a > 0) alg_canvas_fill_round_rect(canvas, &box, radius, bg);
            if (border.a > 0 && border_w > 0.0f) {
                alg_canvas_stroke_round_rect(canvas, &box, radius, border, border_w);
            }
            if (is_checked) {
                alg_point tick[6];
                int32_t count = 0;
                tick_polygon(box, count, tick, 0.16f);
                const alg_color tick_color = alg_widget_style_color(
                    self, ALGUI_STYLE_CHECK_COLOR, kCheckTick, box_slot);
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

int32_t ALG_CALL check_box_dispatch(alg_widget self, int32_t event,
                               const alg_widget_event_info* info, void*) {
    return algui::extras::control_proc<CheckBoxState, kCheckMagic>(self, event, info, check_box_proc);
}

} // namespace

// 复选框 / 开关
// 勾选状态就是内核的 checked（复合框的点击翻转、空格激活都由内核做），这里只做类型校验，
// 让"把编辑框句柄传给复选框 setter"这种事被静默拒绝而不是写坏别人的状态。
void ALG_CALL algui_check_box_set_checked(alg_widget widget, int32_t checked) {
    if (state_of(widget, kCheckMagic) == nullptr) return;
    alg_button_set_checked(widget, checked);
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_check_box_is_checked(alg_widget widget) {
    if (state_of(widget, kCheckMagic) == nullptr) return 0;
    return alg_button_is_checked(widget);
}

int32_t algui_check_box_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_CHECK_BOX;
    cls.user_data_size = static_cast<uint32_t>(sizeof(CheckBoxState));
    cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE | ALG_WCF_PRESS_PREVIEW;
    cls.cursor = ALG_CURSOR_HAND;
    cls.proc = &check_box_dispatch;
    cls.user = nullptr;
    return alg_widget_class_register(engine, &cls) ? 1 : 0;
}
