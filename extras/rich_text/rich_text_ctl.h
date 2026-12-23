#pragma once

#include <algui/algui.h>
#include <algui/algui_extras.h>
#include <string>

namespace algrich {
bool clipboard_get_rtf(alg_window window, std::string& rtf);
}

// 保持与公共声明相同的链接方式。
void algui_rich_text_set_run_font(alg_widget widget, float size, int32_t weight,
                                  bool italic, const char* family);

extern "C" {

const char* algui_rich_text_class_name();

/// 把 algui.rich_text 注册进引擎。返回 1 = 成功、0 = 失败（重名等）。
/// 由 alg_engine_create 调用（与 algui_edit_box_register_builtin 并列）。
int32_t algui_rich_text_register_builtin(alg_engine engine);

void ALG_CALL algui_rich_text_set_bold(alg_widget widget, int32_t on);
void ALG_CALL algui_rich_text_set_italic(alg_widget widget, int32_t on);
void ALG_CALL algui_rich_text_set_underline(alg_widget widget, int32_t on);
void ALG_CALL algui_rich_text_set_strike(alg_widget widget, int32_t on);
void ALG_CALL algui_rich_text_set_font_size(alg_widget widget, float px);
void ALG_CALL algui_rich_text_set_color(alg_widget widget, alg_color color);
// 将选区格式恢复为继承控件默认值。
void ALG_CALL algui_rich_text_clear_format(alg_widget widget);
/// 段落对齐（对选区覆盖到的所有段落生效）。
void ALG_CALL algui_rich_text_set_align(alg_widget widget, int32_t align);

} /* extern "C" */
