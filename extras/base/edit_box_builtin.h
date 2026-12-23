// 编辑框由内核注册，无需调用 algui_extras_register。
#pragma once
#include <algui/algui.h>

#include <cstdint>
#include <cstddef>
#include <string>
#include <string_view>

int32_t algui_edit_box_register_builtin(alg_engine engine);

const char* algui_edit_box_class_name();

struct alg_canvas;
struct alg_rect;
struct alg_color;

bool algui_edit_line_positions(alg_widget owner, std::string_view text, const size_t* offsets,
                              size_t count, float* positions);
void algui_draw_edit_line(alg_canvas* canvas, alg_widget owner, std::string_view text,
                         const alg_rect& rect, const alg_color& color);

using algui_edit_box_text_filter_fn = int32_t (*)(alg_widget widget, const char* text_utf8,
                                                  int32_t shift, int32_t ctrl, int32_t alt,
                                                  void* user);
void algui_edit_box_on_text_filter(alg_widget widget, algui_edit_box_text_filter_fn fn, void* user);

using algui_edit_box_key_code_fn = int32_t (*)(alg_widget widget, int32_t key, int32_t key_code,
                                               int32_t shift, int32_t ctrl, int32_t alt,
                                               void* user);
void algui_edit_box_on_key_code(alg_widget widget, algui_edit_box_key_code_fn fn, void* user);
using algui_edit_box_drag_fn = int32_t (*)(alg_widget widget, int32_t phase, float x, float y,
                                           int32_t shift, int32_t ctrl, void* user);
void algui_edit_box_on_drag(alg_widget widget, algui_edit_box_drag_fn fn, void* user);
void algui_edit_box_on_caret_change(alg_widget widget, alg_click_fn fn, void* user);
int32_t algui_edit_box_insert_text(alg_widget widget, const char* text_utf8);
std::string algui_edit_box_clipboard_get(alg_widget widget);
void algui_edit_box_clipboard_put(alg_widget widget, std::string_view text);
