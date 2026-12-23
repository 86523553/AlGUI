#include <algui/algui.h>
#include <algui/algui_extras.h>

#include "extras_components.h"
#include "shared/extras_util.h"

#include <cstdint>

namespace {

struct GroupBoxState { uint32_t magic = 0; };

constexpr uint32_t kGroupMagic = 0x47525042u;  // 'GRPB'

constexpr alg_color kGroupBorder = {74, 79, 92, 255};

int32_t ALG_CALL group_box_proc(alg_widget self, int32_t event,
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
                // 用背景色覆盖标题下的局部边框。
                alg_rect chip{body.x + pad_x - 4.0f, body.y - chip_h * 0.5f - 1.0f,
                              size.w + 8.0f, chip_h + 2.0f};
                // 背景从边框的顶边开始填充，给标题留出空间。
                alg_rect plate{chip.x, chip.y, chip.w, chip.h};
                const float plate_top = body.y - (border_w > 0.0f ? border_w * 0.5f : 0.0f);
                if (plate.y < plate_top) {
                    const float cut = plate_top - plate.y;
                    plate.y += cut;
                    plate.h -= cut;
                }
                alg_canvas_fill_rect(canvas, &plate, bg);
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

} // namespace

int32_t algui_group_box_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_GROUP_BOX;
    cls.user_data_size = static_cast<uint32_t>(sizeof(GroupBoxState));
    cls.flags = 0u;                       // 纯容器：不参与命中、不聚焦（点它等于点父容器）
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &group_box_proc;
    cls.user = nullptr;
    return alg_widget_class_register(engine, &cls) ? 1 : 0;
}
