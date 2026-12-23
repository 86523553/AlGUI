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

struct SpinnerState {
    uint32_t magic;
    float    phase;      ///< 0..1，转过的比例
    int32_t  frames;     ///< 已推进的帧数
};

constexpr uint32_t kSpinnerMagic = 0x53504E52u;   // 'SPNR'

int32_t ALG_CALL spinner_proc(alg_widget self, int32_t event,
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

} // namespace

int32_t algui_spinner_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_SPINNER;
    cls.user_data_size = static_cast<uint32_t>(sizeof(SpinnerState));
    cls.flags = 0u;
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &spinner_proc;
    cls.user = nullptr;
    return alg_widget_class_register(engine, &cls) ? 1 : 0;
}
