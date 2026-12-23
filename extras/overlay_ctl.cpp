#include <algui/algui.h>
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

// 遮罩（overlay）：铺一层半透明底 + 把自己的孩子摆到中间
struct OverlayState { uint32_t magic; };

int32_t ALG_CALL overlay_proc(alg_widget self, int32_t event,
                              const alg_widget_event_info* info, void* /*user*/) {
    auto* state = static_cast<OverlayState*>(alg_widget_user_data(self));
    if (state == nullptr) return 0;
    switch (event) {
        case ALG_WE_INIT:
            state->magic = kOverlayMagic;
            alg_widget_set_clip_children(self, 1);
            return 1;

        case ALG_WE_RESIZE:
            overlay_center_children(self);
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

} // namespace

int32_t algui_overlay_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_OVERLAY;
    cls.user_data_size = static_cast<uint32_t>(sizeof(OverlayState));
    cls.flags = ALG_WCF_INTERACTIVE;
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &overlay_proc;
    cls.user = nullptr;
    return alg_widget_class_register(engine, &cls) ? 1 : 0;
}
