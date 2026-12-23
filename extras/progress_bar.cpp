#include <algui/algui.h>
#include <algui/algui_extras.h>

#include "extras_components.h"
#include "shared/extras_draw.h"
#include "shared/extras_util.h"

#include <cmath>
#include <cstdint>
#include <cstdio>

namespace {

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

int32_t ALG_CALL progress_bar_proc(alg_widget self, int32_t event,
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
                // 按外框圆角裁剪进度填充，避免小进度时圆角半径改变。
                const alg_color color = alg_widget_style_color(self, ALGUI_STYLE_PROGRESS_COLOR,
                                                              kProgressFill, slot);
                // 用进度矩形裁剪圆角外框，保持填充与轮廓重合。
                float shell_radius = radius;
                const float half_side = (vertical ? body.w : body.h) * 0.5f;
                if (shell_radius > half_side) shell_radius = half_side;
                if (shell_radius < 0.0f) shell_radius = 0.0f;
                alg_canvas_push_clip_rect(canvas, &fill);              // 按进度裁剪
                alg_canvas_fill_round_rect(canvas, &body, shell_radius, color);   // 绘制外框
                alg_canvas_pop_clip(canvas);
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

// 进度条
} // namespace   // ← 公共 ABI 包装必须在文件作用域（进匿名命名空间会成内部链接 ⇒ 链接不到）

void ALG_CALL algui_progress_bar_set_progress(alg_widget widget, float progress) {
    if (state_of(widget, kProgressMagic) == nullptr) return;
    alg_widget_set_style_number(widget, ALGUI_STYLE_PROGRESS, clamp_float(progress, 0.0f, 1.0f),
                                ALG_STYLE_ANY_STATE);
}

float ALG_CALL algui_progress_bar_progress(alg_widget widget) {
    if (state_of(widget, kProgressMagic) == nullptr) return 0.0f;
    return clamp_float(style_num(widget, ALGUI_STYLE_PROGRESS, 0.0f), 0.0f, 1.0f);
}

int32_t algui_progress_bar_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_PROGRESS_BAR;
    cls.user_data_size = static_cast<uint32_t>(sizeof(ProgressBarState));
    cls.flags = 0u;                      // 纯展示：不参与命中、不聚焦（点它等于点父容器）
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &progress_bar_proc;
    cls.user = nullptr;
    return alg_widget_class_register(engine, &cls) ? 1 : 0;
}
