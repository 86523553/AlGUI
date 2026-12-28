# AlGUI 公共 C 接口索引

函数按头文件和名称前缀分组。参数说明见[公共头文件](../include/algui)，接入步骤见[上手教程](getting-started.md)。

合计 **1314 个函数**、7 个不透明句柄类型、141 个 `ALG_*` 常量。

## 不透明句柄类型

| 类型 | 说明 |
|---|---|
| `alg_engine` | 64 位句柄，按值传递，0 表示无效 |
| `alg_image` | 64 位句柄，按值传递，0 表示无效 |
| `alg_timer` | 64 位句柄，按值传递，0 表示无效 |
| `alg_widget` | 64 位句柄，按值传递，0 表示无效 |
| `alg_window` | 64 位句柄，按值传递，0 表示无效 |
| `alg_canvas` | 不完整结构体，通过指针传递 |
| `alg_decl_doc` | 不完整结构体，通过指针传递 |

## `algui.h`

### accel（2）

| 函数 | 原型 |
|---|---|
| `alg_accel_format_hint` | `ALG_API int32_t ALG_CALL alg_accel_format_hint(const alg_accel_entry* entry, char* buf, int32_t cap);` |
| `alg_accel_normalize_key_code` | `ALG_API int32_t ALG_CALL alg_accel_normalize_key_code(int32_t raw_key_code);` |

### alg（2）

| 函数 | 原型 |
|---|---|
| `alg_quit` | `ALG_API void ALG_CALL alg_quit(alg_engine engine);` |
| `alg_run` | `ALG_API int ALG_CALL alg_run(alg_engine engine); /* 消息循环，窗口全关后返回 0 */` |

### button（6）

| 函数 | 原型 |
|---|---|
| `alg_button_create` | `ALG_API alg_widget ALG_CALL alg_button_create(alg_widget parent, const alg_rect* rect, const char* text_utf8);` |
| `alg_button_get_default_theme` | `ALG_API void ALG_CALL alg_button_get_default_theme(alg_button_theme* out_theme);` |
| `alg_button_is_checked` | `ALG_API int ALG_CALL alg_button_is_checked(alg_widget widget);` |
| `alg_button_set_checkable` | `ALG_API void ALG_CALL alg_button_set_checkable(alg_widget widget, int checkable);` |
| `alg_button_set_checked` | `ALG_API void ALG_CALL alg_button_set_checked(alg_widget widget, int checked);` |
| `alg_button_set_theme` | `ALG_API int ALG_CALL alg_button_set_theme(alg_widget widget, const alg_button_theme* theme);` |

### canvas（42）

| 函数 | 原型 |
|---|---|
| `alg_canvas_clear` | `ALG_API void ALG_CALL alg_canvas_clear(alg_canvas* canvas, alg_color color);` |
| `alg_canvas_draw_image` | `ALG_API void ALG_CALL alg_canvas_draw_image(alg_canvas* canvas, alg_image image, const alg_rect* dst, uint8_t opacity);` |
| `alg_canvas_draw_image_nine` | `ALG_API void ALG_CALL alg_canvas_draw_image_nine(alg_canvas* canvas, alg_image image, const alg_rect* dst, const alg_rect* src, float margin_left, float margin_top, float margin_right, float margin_bottom, uint8_t opacity);` |
| `alg_canvas_draw_image_rect` | `ALG_API void ALG_CALL alg_canvas_draw_image_rect(alg_canvas* canvas, alg_image image, const alg_rect* dst, const alg_rect* src, uint8_t opacity);` |
| `alg_canvas_draw_round_rect_shadow` | `ALG_API void ALG_CALL alg_canvas_draw_round_rect_shadow(alg_canvas* canvas, const alg_rect* rect, float radius, float dx, float dy, float blur_sigma, float spread, alg_color color);` |
| `alg_canvas_draw_text` | `ALG_API void ALG_CALL alg_canvas_draw_text(alg_canvas* canvas, alg_widget owner, const char* text_utf8, const alg_rect* rect, alg_color color, alg_halign h, alg_valign v);` |
| `alg_canvas_draw_text_effect` | `ALG_API int32_t ALG_CALL alg_canvas_draw_text_effect(alg_canvas* canvas, alg_widget owner, const char* text_utf8, const alg_rect* rect, alg_halign h, alg_valign v, const alg_text_effect_desc* desc);` |
| `alg_canvas_draw_text_sized` | `ALG_API int32_t ALG_CALL alg_canvas_draw_text_sized(alg_canvas* canvas, alg_widget owner, const char* text_utf8, const alg_rect* rect, alg_color color, alg_halign h, alg_valign v, float size_pt);` |
| `alg_canvas_draw_text_weighted` | `ALG_API int32_t ALG_CALL alg_canvas_draw_text_weighted(alg_canvas* canvas, alg_widget owner, const char* text_utf8, const alg_rect* rect, alg_color color, alg_halign h, alg_valign v, int32_t weight);` |
| `alg_canvas_fill_ellipse` | `ALG_API void ALG_CALL alg_canvas_fill_ellipse(alg_canvas* canvas, const alg_rect* rect, alg_color color);` |
| `alg_canvas_fill_ellipse_gradient` | `ALG_API void ALG_CALL alg_canvas_fill_ellipse_gradient(alg_canvas* canvas, const alg_rect* rect, alg_color inner, alg_color outer);` |
| `alg_canvas_fill_path` | `ALG_API void ALG_CALL alg_canvas_fill_path(alg_canvas* canvas, const alg_path_cmd* cmds, int32_t count, alg_color color, int32_t fill_rule);` |
| `alg_canvas_fill_polygon` | `ALG_API void ALG_CALL alg_canvas_fill_polygon(alg_canvas* canvas, const alg_point* points, int32_t count, alg_color color);` |
| `alg_canvas_fill_rect` | `ALG_API void ALG_CALL alg_canvas_fill_rect(alg_canvas* canvas, const alg_rect* rect, alg_color color);` |
| `alg_canvas_fill_ring_sector` | `ALG_API void ALG_CALL alg_canvas_fill_ring_sector(alg_canvas* canvas, const alg_rect* rect, float r_in, float start_deg, float sweep_deg, alg_color color);` |
| `alg_canvas_fill_round_rect` | `ALG_API void ALG_CALL alg_canvas_fill_round_rect(alg_canvas* canvas, const alg_rect* rect, float radius, alg_color color);` |
| `alg_canvas_fill_round_rect_gradient` | `ALG_API void ALG_CALL alg_canvas_fill_round_rect_gradient(alg_canvas* canvas, const alg_rect* rect, float radius, alg_color begin, alg_color end, int32_t horizontal);` |
| `alg_canvas_fill_round_rect_gradient_stops` | `ALG_API void ALG_CALL alg_canvas_fill_round_rect_gradient_stops( alg_canvas* canvas, const alg_rect* rect, float radius, const float* positions, const alg_color* colors, int32_t n_stops, float x0, float y0, float x1, float y1, int32_t extend_wrap);` |
| `alg_canvas_measure_text` | `ALG_API alg_size ALG_CALL alg_canvas_measure_text(alg_canvas* canvas, alg_widget owner, const char* text_utf8, float max_width);` |
| `alg_canvas_pop_clip` | `ALG_API void ALG_CALL alg_canvas_pop_clip(alg_canvas* canvas);` |
| `alg_canvas_pop_layer` | `ALG_API void ALG_CALL alg_canvas_pop_layer(alg_canvas* canvas);` |
| `alg_canvas_pop_rotation` | `ALG_API void ALG_CALL alg_canvas_pop_rotation(alg_canvas* canvas);` |
| `alg_canvas_pop_scale` | `ALG_API void ALG_CALL alg_canvas_pop_scale(alg_canvas* canvas);` |
| `alg_canvas_pop_skew` | `ALG_API void ALG_CALL alg_canvas_pop_skew(alg_canvas* canvas);` |
| `alg_canvas_pop_transform` | `ALG_API void ALG_CALL alg_canvas_pop_transform(alg_canvas* canvas);` |
| `alg_canvas_pop_translation` | `ALG_API void ALG_CALL alg_canvas_pop_translation(alg_canvas* canvas);` |
| `alg_canvas_push_clip_path` | `ALG_API void ALG_CALL alg_canvas_push_clip_path(alg_canvas* canvas, const alg_path_cmd* cmds, int32_t count, int32_t fill_rule);` |
| `alg_canvas_push_clip_rect` | `ALG_API void ALG_CALL alg_canvas_push_clip_rect(alg_canvas* canvas, const alg_rect* rect);` |
| `alg_canvas_push_clip_round_rect` | `ALG_API void ALG_CALL alg_canvas_push_clip_round_rect(alg_canvas* canvas, const alg_rect* rect, float radius);` |
| `alg_canvas_push_filter_layer` | `ALG_API void ALG_CALL alg_canvas_push_filter_layer(alg_canvas* canvas, const alg_rect* bounds, const alg_layer_filter_desc* desc);` |
| `alg_canvas_push_matrix_44` | `ALG_API void ALG_CALL alg_canvas_push_matrix_44(alg_canvas* canvas, const float row_major_16[16]);` |
| `alg_canvas_push_opacity` | `ALG_API void ALG_CALL alg_canvas_push_opacity(alg_canvas* canvas, float alpha, const alg_rect* bounds);` |
| `alg_canvas_push_perspective_3d` | `ALG_API void ALG_CALL alg_canvas_push_perspective_3d(alg_canvas* canvas, const alg_transform_3d* desc);` |
| `alg_canvas_push_rotation` | `ALG_API void ALG_CALL alg_canvas_push_rotation(alg_canvas* canvas, float angle_deg, float cx, float cy);` |
| `alg_canvas_push_scale` | `ALG_API void ALG_CALL alg_canvas_push_scale(alg_canvas* canvas, float sx, float sy, float cx, float cy);` |
| `alg_canvas_push_skew` | `ALG_API void ALG_CALL alg_canvas_push_skew(alg_canvas* canvas, float skew_x, float skew_y, float cx, float cy);` |
| `alg_canvas_push_translation` | `ALG_API void ALG_CALL alg_canvas_push_translation(alg_canvas* canvas, float dx, float dy);` |
| `alg_canvas_stroke_path` | `ALG_API void ALG_CALL alg_canvas_stroke_path(alg_canvas* canvas, const alg_path_cmd* cmds, int32_t count, alg_color color, const alg_path_stroke_desc* desc);` |
| `alg_canvas_stroke_rect` | `ALG_API void ALG_CALL alg_canvas_stroke_rect(alg_canvas* canvas, const alg_rect* rect, alg_color color, float width);` |
| `alg_canvas_stroke_round_rect` | `ALG_API void ALG_CALL alg_canvas_stroke_round_rect(alg_canvas* canvas, const alg_rect* rect, float radius, alg_color color, float width);` |
| `alg_canvas_stroke_round_rect_gradient` | `ALG_API void ALG_CALL alg_canvas_stroke_round_rect_gradient( alg_canvas* canvas, const alg_rect* rect, float radius, float width, const float* positions, const alg_color* colors, int32_t n_stops, float angle_deg, float glow_sigma);` |
| `alg_canvas_stroke_round_rect_sweep` | `ALG_API void ALG_CALL alg_canvas_stroke_round_rect_sweep( alg_canvas* canvas, const alg_rect* rect, float radius, float width, const float* positions, const alg_color* colors, int32_t n_stops, float angle_deg, float glow_sigma);` |

### clipboard（2）

| 函数 | 原型 |
|---|---|
| `alg_clipboard_get_text` | `ALG_API int32_t ALG_CALL alg_clipboard_get_text(alg_window window, char* buf, int32_t cap);` |
| `alg_clipboard_set_text` | `ALG_API int32_t ALG_CALL alg_clipboard_set_text(alg_window window, const char* text_utf8);` |

### container（1）

| 函数 | 原型 |
|---|---|
| `alg_container_create` | `ALG_API alg_widget ALG_CALL alg_container_create(alg_widget parent, const alg_rect* rect);` |

### easing（6）

| 函数 | 原型 |
|---|---|
| `alg_easing_eval` | `ALG_API float ALG_CALL alg_easing_eval(int32_t curve, float t);` |
| `alg_easing_in_cubic` | `ALG_API float ALG_CALL alg_easing_in_cubic(float t);` |
| `alg_easing_in_out_quad` | `ALG_API float ALG_CALL alg_easing_in_out_quad(float t);` |
| `alg_easing_linear` | `ALG_API float ALG_CALL alg_easing_linear(float t);` |
| `alg_easing_out_back` | `ALG_API float ALG_CALL alg_easing_out_back(float t);` |
| `alg_easing_out_cubic` | `ALG_API float ALG_CALL alg_easing_out_cubic(float t);` |

### engine（14）

| 函数 | 原型 |
|---|---|
| `alg_engine_backend_info` | `ALG_API int32_t ALG_CALL alg_engine_backend_info(alg_engine engine, alg_backend_info* out_info);` |
| `alg_engine_create` | `ALG_API alg_engine ALG_CALL alg_engine_create(const alg_engine_desc* desc);` |
| `alg_engine_destroy` | `ALG_API void ALG_CALL alg_engine_destroy(alg_engine engine);` |
| `alg_engine_font_family_at` | `ALG_API int32_t ALG_CALL alg_engine_font_family_at(alg_engine engine, int32_t index, alg_font_family* out_family);` |
| `alg_engine_font_family_count` | `ALG_API int32_t ALG_CALL alg_engine_font_family_count(alg_engine engine);` |
| `alg_engine_on_release` | `ALG_API int32_t ALG_CALL alg_engine_on_release(alg_engine engine, alg_task_fn release, void* user);` |
| `alg_engine_post` | `ALG_API int32_t ALG_CALL alg_engine_post(alg_engine engine, alg_task_fn fn, void* user);` |
| `alg_engine_post_ex` | `ALG_API int32_t ALG_CALL alg_engine_post_ex(alg_engine engine, alg_task_fn fn, void* user, alg_task_fn release);` |
| `alg_engine_pump` | `ALG_API int32_t ALG_CALL alg_engine_pump(alg_engine engine, int32_t* next_wait_ms);` |
| `alg_engine_run_modal` | `ALG_API int32_t ALG_CALL alg_engine_run_modal(alg_engine engine, alg_modal_pred_fn keep_running, void* user);` |
| `alg_engine_set_native_message_filter` | `ALG_API void ALG_CALL alg_engine_set_native_message_filter(alg_engine engine, alg_native_message_filter_fn fn, void* user);` |
| `alg_engine_thread_id` | `ALG_API uint32_t ALG_CALL alg_engine_thread_id(alg_engine engine);` |
| `alg_engine_wait_sources` | `ALG_API int32_t ALG_CALL alg_engine_wait_sources(alg_engine engine, alg_wait_source* out, int32_t capacity);` |
| `alg_engine_window_count` | `ALG_API int32_t ALG_CALL alg_engine_window_count(alg_engine engine);` |

### host（5）

| 函数 | 原型 |
|---|---|
| `alg_host_back` | `ALG_API int32_t ALG_CALL alg_host_back(alg_window window);` |
| `alg_host_get_frame` | `ALG_API int32_t ALG_CALL alg_host_get_frame(alg_window window, alg_host_frame* out);` |
| `alg_host_input_window` | `ALG_API alg_window ALG_CALL alg_host_input_window(alg_window root);` |
| `alg_host_resize` | `ALG_API int32_t ALG_CALL alg_host_resize(alg_window window, int32_t width_px, int32_t height_px, float scale);` |
| `alg_host_set_present` | `ALG_API int32_t ALG_CALL alg_host_set_present(alg_window window, alg_host_present_fn fn, void* user);` |

### image（7）

| 函数 | 原型 |
|---|---|
| `alg_image_create_bgra` | `ALG_API alg_image ALG_CALL alg_image_create_bgra(alg_engine engine, int32_t width, int32_t height, const void* bgra_pixels, int32_t stride);` |
| `alg_image_destroy` | `ALG_API void ALG_CALL alg_image_destroy(alg_image image);` |
| `alg_image_load` | `ALG_API alg_image ALG_CALL alg_image_load(alg_engine engine, const char* path_utf8);` |
| `alg_image_load_memory` | `ALG_API alg_image ALG_CALL alg_image_load_memory(alg_engine engine, const void* data, size_t size);` |
| `alg_image_load_svg` | `ALG_API alg_image ALG_CALL alg_image_load_svg(alg_engine engine, const char* path_utf8, int32_t width, int32_t height);` |
| `alg_image_load_svg_memory` | `ALG_API alg_image ALG_CALL alg_image_load_svg_memory(alg_engine engine, const void* data, size_t size, int32_t width, int32_t height);` |
| `alg_image_size` | `ALG_API alg_size ALG_CALL alg_image_size(alg_image image);` |

### label（1）

| 函数 | 原型 |
|---|---|
| `alg_label_create` | `ALG_API alg_widget ALG_CALL alg_label_create(alg_widget parent, const alg_rect* rect, const char* text_utf8);` |

### last（1）

| 函数 | 原型 |
|---|---|
| `alg_last_error` | `ALG_API const char* ALG_CALL alg_last_error(alg_engine engine);` |

### native（7）

| 函数 | 原型 |
|---|---|
| `alg_native_host_attach` | `ALG_API int32_t ALG_CALL alg_native_host_attach(alg_widget host, alg_native_handle child, uint32_t flags);` |
| `alg_native_host_attached` | `ALG_API alg_native_handle ALG_CALL alg_native_host_attached(alg_widget host);` |
| `alg_native_host_create` | `ALG_API alg_widget ALG_CALL alg_native_host_create(alg_widget parent, const alg_rect* rect);` |
| `alg_native_host_detach` | `ALG_API void ALG_CALL alg_native_host_detach(alg_widget host, int32_t restore_original);` |
| `alg_native_host_get_state` | `ALG_API int32_t ALG_CALL alg_native_host_get_state(alg_widget host, alg_native_host_state* out_state, alg_rect* out_occluders, int32_t occluder_cap);` |
| `alg_native_host_handle` | `ALG_API alg_native_handle ALG_CALL alg_native_host_handle(alg_widget host);` |
| `alg_native_host_set_adapter` | `ALG_API void ALG_CALL alg_native_host_set_adapter(alg_widget host, const alg_native_host_adapter* adapter, void* user);` |

### spring（6）

| 函数 | 原型 |
|---|---|
| `alg_spring_impulse` | `ALG_API void ALG_CALL alg_spring_impulse(alg_spring* spring, float delta_velocity);` |
| `alg_spring_init` | `ALG_API void ALG_CALL alg_spring_init(alg_spring* spring, float initial, float response, float damping_ratio);` |
| `alg_spring_is_active` | `ALG_API int32_t ALG_CALL alg_spring_is_active(const alg_spring* spring);` |
| `alg_spring_set_target` | `ALG_API void ALG_CALL alg_spring_set_target(alg_spring* spring, float target);` |
| `alg_spring_snap` | `ALG_API void ALG_CALL alg_spring_snap(alg_spring* spring, float value);` |
| `alg_spring_step` | `ALG_API int32_t ALG_CALL alg_spring_step(alg_spring* spring, float dt_ms);` |

### timer（2）

| 函数 | 原型 |
|---|---|
| `alg_timer_cancel` | `ALG_API int32_t ALG_CALL alg_timer_cancel(alg_engine engine, alg_timer timer);` |
| `alg_timer_start` | `ALG_API alg_timer ALG_CALL alg_timer_start(alg_engine engine, uint32_t delay_ms, uint32_t interval_ms, alg_timer_fn fn, void* user);` |

### widget（64）

| 函数 | 原型 |
|---|---|
| `alg_widget_add_anim_frame` | `ALG_API int32_t ALG_CALL alg_widget_add_anim_frame( alg_widget widget, alg_image image, float duration_ms);` |
| `alg_widget_anim_frame_index` | `ALG_API int32_t ALG_CALL alg_widget_anim_frame_index(alg_widget widget);` |
| `alg_widget_child_at` | `ALG_API alg_widget ALG_CALL alg_widget_child_at(alg_widget widget, int32_t index);` |
| `alg_widget_child_count` | `ALG_API int32_t ALG_CALL alg_widget_child_count(alg_widget widget);` |
| `alg_widget_class_register` | `ALG_API int32_t ALG_CALL alg_widget_class_register(alg_engine engine, const alg_widget_class* cls);` |
| `alg_widget_clear_anim_frames` | `ALG_API void ALG_CALL alg_widget_clear_anim_frames(alg_widget widget);` |
| `alg_widget_clear_border_effect` | `ALG_API void ALG_CALL alg_widget_clear_border_effect(alg_widget widget);` |
| `alg_widget_clear_style` | `ALG_API void ALG_CALL alg_widget_clear_style(alg_widget widget);` |
| `alg_widget_create_ex` | `ALG_API alg_widget ALG_CALL alg_widget_create_ex(alg_widget parent, const char* class_name_utf8, const alg_rect* rect);` |
| `alg_widget_destroy` | `ALG_API void ALG_CALL alg_widget_destroy(alg_widget widget);` |
| `alg_widget_engine` | `ALG_API alg_engine ALG_CALL alg_widget_engine(alg_widget widget);` |
| `alg_widget_from_user` | `ALG_API alg_widget ALG_CALL alg_widget_from_user(void* user_token);` |
| `alg_widget_get_bounds` | `ALG_API alg_rect ALG_CALL alg_widget_get_bounds(alg_widget widget);` |
| `alg_widget_get_state` | `ALG_API int32_t ALG_CALL alg_widget_get_state(alg_widget widget);` |
| `alg_widget_get_text` | `ALG_API const char* ALG_CALL alg_widget_get_text(alg_widget widget);` |
| `alg_widget_invalidate` | `ALG_API void ALG_CALL alg_widget_invalidate(alg_widget widget);` |
| `alg_widget_invalidate_rect` | `ALG_API void ALG_CALL alg_widget_invalidate_rect(alg_widget widget, const alg_rect* rect);` |
| `alg_widget_is_visible` | `ALG_API int32_t ALG_CALL alg_widget_is_visible(alg_widget widget);` |
| `alg_widget_kind_of` | `ALG_API int ALG_CALL alg_widget_kind_of(alg_widget widget); /* alg_widget_kind，非法句柄返回 -1 */` |
| `alg_widget_measure` | `ALG_API alg_size ALG_CALL alg_widget_measure(alg_widget widget, float max_width);` |
| `alg_widget_notify_resize` | `ALG_API void ALG_CALL alg_widget_notify_resize(alg_widget widget);` |
| `alg_widget_on_click` | `ALG_API void ALG_CALL alg_widget_on_click(alg_widget widget, alg_click_fn fn, void* user);` |
| `alg_widget_on_focus` | `ALG_API void ALG_CALL alg_widget_on_focus(alg_widget widget, alg_focus_fn fn, void* user);` |
| `alg_widget_on_key` | `ALG_API void ALG_CALL alg_widget_on_key(alg_widget widget, alg_key_fn fn, void* user);` |
| `alg_widget_on_measure` | `ALG_API void ALG_CALL alg_widget_on_measure(alg_widget widget, alg_measure_fn fn, void* user);` |
| `alg_widget_parent` | `ALG_API alg_widget ALG_CALL alg_widget_parent(alg_widget widget);` |
| `alg_widget_request_frame` | `ALG_API void ALG_CALL alg_widget_request_frame(alg_widget widget, float delay_ms);` |
| `alg_widget_reset_style` | `ALG_API void ALG_CALL alg_widget_reset_style(alg_widget widget, const char* name_utf8);` |
| `alg_widget_set_anim_mode` | `ALG_API void ALG_CALL alg_widget_set_anim_mode( alg_widget widget, alg_frame_anim_mode mode, int32_t playing);` |
| `alg_widget_set_bg_color` | `ALG_API void ALG_CALL alg_widget_set_bg_color(alg_widget widget, alg_color color);` |
| `alg_widget_set_border_gradient` | `ALG_API void ALG_CALL alg_widget_set_border_gradient( alg_widget widget, const alg_color* colors, int32_t n_stops, float angle_deg, int32_t state);` |
| `alg_widget_set_border_sweep` | `ALG_API void ALG_CALL alg_widget_set_border_sweep( alg_widget widget, const alg_color* colors, int32_t n_stops, float start_angle_deg, float spin_deg_per_sec, float glow_sigma, int32_t state);` |
| `alg_widget_set_bounds` | `ALG_API void ALG_CALL alg_widget_set_bounds(alg_widget widget, const alg_rect* rect);` |
| `alg_widget_set_clip_children` | `ALG_API void ALG_CALL alg_widget_set_clip_children(alg_widget widget, int clip);` |
| `alg_widget_set_cursor` | `ALG_API void ALG_CALL alg_widget_set_cursor(alg_widget widget, alg_cursor cursor);` |
| `alg_widget_set_enabled` | `ALG_API void ALG_CALL alg_widget_set_enabled(alg_widget widget, int enabled);` |
| `alg_widget_set_focus` | `ALG_API void ALG_CALL alg_widget_set_focus(alg_widget widget);` |
| `alg_widget_set_focusable` | `ALG_API void ALG_CALL alg_widget_set_focusable(alg_widget widget, int focusable);` |
| `alg_widget_set_font_family` | `ALG_API void ALG_CALL alg_widget_set_font_family(alg_widget widget, const char* family_utf8);` |
| `alg_widget_set_font_italic` | `ALG_API void ALG_CALL alg_widget_set_font_italic(alg_widget widget, int italic);` |
| `alg_widget_set_font_size` | `ALG_API void ALG_CALL alg_widget_set_font_size(alg_widget widget, float size);` |
| `alg_widget_set_font_weight` | `ALG_API void ALG_CALL alg_widget_set_font_weight(alg_widget widget, int32_t weight);` |
| `alg_widget_set_sprite_anim` | `ALG_API void ALG_CALL alg_widget_set_sprite_anim( alg_widget widget, alg_image sheet, int32_t frame_count, float fps, alg_frame_anim_mode mode);` |
| `alg_widget_set_style_color` | `ALG_API void ALG_CALL alg_widget_set_style_color(alg_widget widget, const char* name_utf8, alg_color color, int32_t state);` |
| `alg_widget_set_style_color_all` | `ALG_API void ALG_CALL alg_widget_set_style_color_all(alg_widget widget, const char* name_utf8, alg_color color);` |
| `alg_widget_set_style_image` | `ALG_API void ALG_CALL alg_widget_set_style_image(alg_widget widget, const char* name_utf8, alg_image image, int32_t state);` |
| `alg_widget_set_style_number` | `ALG_API void ALG_CALL alg_widget_set_style_number(alg_widget widget, const char* name_utf8, float value, int32_t state);` |
| `alg_widget_set_style_string` | `ALG_API void ALG_CALL alg_widget_set_style_string(alg_widget widget, const char* name_utf8, const char* value_utf8, int32_t state);` |
| `alg_widget_set_text` | `ALG_API void ALG_CALL alg_widget_set_text(alg_widget widget, const char* text_utf8);` |
| `alg_widget_set_text_align` | `ALG_API void ALG_CALL alg_widget_set_text_align(alg_widget widget, alg_halign h, alg_valign v);` |
| `alg_widget_set_text_color` | `ALG_API void ALG_CALL alg_widget_set_text_color(alg_widget widget, alg_color color);` |
| `alg_widget_set_text_ellipsis` | `ALG_API void ALG_CALL alg_widget_set_text_ellipsis(alg_widget widget, int ellipsis);` |
| `alg_widget_set_text_wrap` | `ALG_API void ALG_CALL alg_widget_set_text_wrap(alg_widget widget, int wrap);` |
| `alg_widget_set_visible` | `ALG_API void ALG_CALL alg_widget_set_visible(alg_widget widget, int visible);` |
| `alg_widget_style_color` | `ALG_API alg_color ALG_CALL alg_widget_style_color(alg_widget widget, const char* name_utf8, alg_color fallback, int32_t state);` |
| `alg_widget_style_has` | `ALG_API int ALG_CALL alg_widget_style_has(alg_widget widget, const char* name_utf8, int32_t state);` |
| `alg_widget_style_image` | `ALG_API alg_image ALG_CALL alg_widget_style_image(alg_widget widget, const char* name_utf8, alg_image fallback, int32_t state);` |
| `alg_widget_style_number` | `ALG_API float ALG_CALL alg_widget_style_number(alg_widget widget, const char* name_utf8, float fallback, int32_t state);` |
| `alg_widget_style_revision` | `ALG_API uint32_t ALG_CALL alg_widget_style_revision(alg_widget widget);` |
| `alg_widget_style_string` | `ALG_API const char* ALG_CALL alg_widget_style_string(alg_widget widget, const char* name_utf8, const char* fallback_utf8, int32_t state);` |
| `alg_widget_text_revision` | `ALG_API uint64_t ALG_CALL alg_widget_text_revision(alg_widget widget);` |
| `alg_widget_to_user` | `ALG_API void* ALG_CALL alg_widget_to_user(alg_widget widget);` |
| `alg_widget_user_data` | `ALG_API void* ALG_CALL alg_widget_user_data(alg_widget widget);` |
| `alg_widget_window` | `ALG_API alg_window ALG_CALL alg_widget_window(alg_widget widget);` |

### window（56）

| 函数 | 原型 |
|---|---|
| `alg_window_cancel_contacts` | `ALG_API void ALG_CALL alg_window_cancel_contacts(alg_window window);` |
| `alg_window_clear_accelerators` | `ALG_API void ALG_CALL alg_window_clear_accelerators(alg_window win);` |
| `alg_window_client_size` | `ALG_API alg_size ALG_CALL alg_window_client_size(alg_window window);` |
| `alg_window_create` | `ALG_API alg_window ALG_CALL alg_window_create(alg_engine engine, const alg_window_desc* desc);` |
| `alg_window_cursor_at` | `ALG_API int32_t ALG_CALL alg_window_cursor_at(alg_window window, float x, float y);` |
| `alg_window_destroy` | `ALG_API void ALG_CALL alg_window_destroy(alg_window window);` |
| `alg_window_dpi_scale` | `ALG_API float ALG_CALL alg_window_dpi_scale(alg_window window);` |
| `alg_window_focused_widget` | `ALG_API alg_widget ALG_CALL alg_window_focused_widget(alg_window window);` |
| `alg_window_ime_notify` | `ALG_API void ALG_CALL alg_window_ime_notify(alg_window window, int32_t commit);` |
| `alg_window_inject_activate` | `ALG_API void ALG_CALL alg_window_inject_activate(alg_window window, int32_t active);` |
| `alg_window_inject_close` | `ALG_API void ALG_CALL alg_window_inject_close(alg_window window);` |
| `alg_window_inject_double_click` | `ALG_API void ALG_CALL alg_window_inject_double_click(alg_window window, float x, float y);` |
| `alg_window_inject_dpi_scale` | `ALG_API void ALG_CALL alg_window_inject_dpi_scale(alg_window window, float scale);` |
| `alg_window_inject_ime_cancel` | `ALG_API void ALG_CALL alg_window_inject_ime_cancel(alg_window window);` |
| `alg_window_inject_ime_composition` | `ALG_API void ALG_CALL alg_window_inject_ime_composition(alg_window window, const char* text_utf8, int32_t caret, int32_t flags);` |
| `alg_window_inject_ime_start` | `ALG_API void ALG_CALL alg_window_inject_ime_start(alg_window window, int32_t flags);` |
| `alg_window_inject_key` | `ALG_API void ALG_CALL alg_window_inject_key(alg_window window, alg_key key, int shift);` |
| `alg_window_inject_key_code` | `ALG_API void ALG_CALL alg_window_inject_key_code(alg_window window, alg_key key, int32_t key_code, int shift, int ctrl, int alt);` |
| `alg_window_inject_key_ex` | `ALG_API void ALG_CALL alg_window_inject_key_ex(alg_window window, alg_key key, int shift, int ctrl, int alt);` |
| `alg_window_inject_mouse` | `ALG_API void ALG_CALL alg_window_inject_mouse(alg_window window, int32_t evt, float x, float y);` |
| `alg_window_inject_mouse_ex` | `ALG_API void ALG_CALL alg_window_inject_mouse_ex(alg_window window, int32_t evt, float x, float y, int32_t shift, int32_t ctrl, int32_t alt);` |
| `alg_window_inject_pointer` | `ALG_API int32_t ALG_CALL alg_window_inject_pointer(alg_window window, const alg_pointer_event* event);` |
| `alg_window_inject_resize` | `ALG_API void ALG_CALL alg_window_inject_resize(alg_window window, int32_t width, int32_t height);` |
| `alg_window_inject_right_click` | `ALG_API void ALG_CALL alg_window_inject_right_click(alg_window window, float x, float y);` |
| `alg_window_inject_text` | `ALG_API void ALG_CALL alg_window_inject_text(alg_window window, const char* text_utf8);` |
| `alg_window_inject_text_ex` | `ALG_API void ALG_CALL alg_window_inject_text_ex(alg_window window, const char* text_utf8, int shift, int ctrl, int alt);` |
| `alg_window_inject_tick` | `ALG_API void ALG_CALL alg_window_inject_tick(alg_window window, float dt_ms);` |
| `alg_window_inject_wheel` | `ALG_API void ALG_CALL alg_window_inject_wheel(alg_window window, float x, float y, float notches);` |
| `alg_window_invalidate` | `ALG_API void ALG_CALL alg_window_invalidate(alg_window window);` |
| `alg_window_is_active` | `ALG_API int ALG_CALL alg_window_is_active(alg_window window);` |
| `alg_window_is_maximized` | `ALG_API int ALG_CALL alg_window_is_maximized(alg_window window);` |
| `alg_window_measure_text` | `ALG_API alg_size ALG_CALL alg_window_measure_text(alg_window window, alg_widget owner, const char* text_utf8, float max_width);` |
| `alg_window_measure_text_lines` | `ALG_API int32_t ALG_CALL alg_window_measure_text_lines(alg_window window, alg_widget owner, const char* text_utf8, float max_width, int32_t* out_lines, float* out_widest);` |
| `alg_window_minimize` | `ALG_API void ALG_CALL alg_window_minimize(alg_window window);` |
| `alg_window_native_handle` | `ALG_API void* ALG_CALL alg_window_native_handle(alg_window window);` |
| `alg_window_native_handle_info` | `ALG_API alg_native_handle ALG_CALL alg_window_native_handle_info(alg_window window);` |
| `alg_window_on_activate` | `ALG_API void ALG_CALL alg_window_on_activate(alg_window window, alg_window_activate_fn fn, void* user);` |
| `alg_window_on_close` | `ALG_API void ALG_CALL alg_window_on_close(alg_window window, alg_window_close_fn fn, void* user);` |
| `alg_window_on_close_request` | `ALG_API void ALG_CALL alg_window_on_close_request(alg_window window, alg_window_close_request_fn fn, void* user);` |
| `alg_window_on_command` | `ALG_API void ALG_CALL alg_window_on_command(alg_window win, alg_command_fn fn, void* user);` |
| `alg_window_on_resize` | `ALG_API void ALG_CALL alg_window_on_resize(alg_window window, alg_window_resize_fn fn, void* user);` |
| `alg_window_pointer_pos` | `ALG_API int32_t ALG_CALL alg_window_pointer_pos(alg_window window, float* x, float* y);` |
| `alg_window_render_to_png` | `ALG_API int ALG_CALL alg_window_render_to_png(alg_window window, const char* path_utf8, int32_t width, int32_t height);` |
| `alg_window_request_close` | `ALG_API void ALG_CALL alg_window_request_close(alg_window window);` |
| `alg_window_root` | `ALG_API alg_widget ALG_CALL alg_window_root(alg_window window);` |
| `alg_window_set_accelerators` | `ALG_API void ALG_CALL alg_window_set_accelerators(alg_window win, const alg_accel_entry* entries, int32_t count);` |
| `alg_window_set_background_color` | `ALG_API void ALG_CALL alg_window_set_background_color(alg_window window, alg_color color);` |
| `alg_window_set_drag_band` | `ALG_API void ALG_CALL alg_window_set_drag_band(alg_window window, const alg_rect* band);` |
| `alg_window_set_resize_border` | `ALG_API void ALG_CALL alg_window_set_resize_border(alg_window window, int32_t pixels);` |
| `alg_window_set_topmost` | `ALG_API void ALG_CALL alg_window_set_topmost(alg_window window, int topmost);` |
| `alg_window_show` | `ALG_API void ALG_CALL alg_window_show(alg_window window);` |
| `alg_window_sync_native_hosts` | `ALG_API void ALG_CALL alg_window_sync_native_hosts(alg_window window);` |
| `alg_window_title_custom_slot` | `ALG_API alg_widget ALG_CALL alg_window_title_custom_slot(alg_window window, float width);` |
| `alg_window_title_part` | `ALG_API alg_widget ALG_CALL alg_window_title_part(alg_window window, int32_t part);` |
| `alg_window_toggle_maximize` | `ALG_API void ALG_CALL alg_window_toggle_maximize(alg_window window);` |
| `alg_window_toggle_topmost` | `ALG_API int ALG_CALL alg_window_toggle_topmost(alg_window window);` |

## `algui_animation.h`

### segmented（8）

| 函数 | 原型 |
|---|---|
| `algui_segmented_add` | `ALG_API int32_t ALG_CALL algui_segmented_add(alg_widget widget, const char* text_utf8);` |
| `algui_segmented_anim` | `ALG_API float ALG_CALL algui_segmented_anim(alg_widget widget);` |
| `algui_segmented_count` | `ALG_API int32_t ALG_CALL algui_segmented_count(alg_widget widget);` |
| `algui_segmented_on_change` | `ALG_API void ALG_CALL algui_segmented_on_change(alg_widget widget, algui_segmented_change_fn fn, void* user);` |
| `algui_segmented_segment_rect` | `ALG_API int32_t ALG_CALL algui_segmented_segment_rect(alg_widget widget, int32_t index, alg_rect* out_rect);` |
| `algui_segmented_selected` | `ALG_API int32_t ALG_CALL algui_segmented_selected(alg_widget widget);` |
| `algui_segmented_set_anim_ms` | `ALG_API void ALG_CALL algui_segmented_set_anim_ms(alg_widget widget, float ms);` |
| `algui_segmented_set_selected` | `ALG_API void ALG_CALL algui_segmented_set_selected(alg_widget widget, int32_t index);` |

### toast（4）

| 函数 | 原型 |
|---|---|
| `algui_toast_count` | `ALG_API int32_t ALG_CALL algui_toast_count(alg_widget parent);` |
| `algui_toast_dismiss` | `ALG_API void ALG_CALL algui_toast_dismiss(alg_widget widget);` |
| `algui_toast_on_close` | `ALG_API void ALG_CALL algui_toast_on_close(alg_widget widget, algui_toast_close_fn fn, void* user);` |
| `algui_toast_show` | `ALG_API alg_widget ALG_CALL algui_toast_show(alg_widget parent, const char* text_utf8, int32_t kind);` |

## `algui_buttons.h`

### check（2）

| 函数 | 原型 |
|---|---|
| `algui_check_box_is_checked` | `ALG_API int32_t ALG_CALL algui_check_box_is_checked(alg_widget widget);` |
| `algui_check_box_set_checked` | `ALG_API void ALG_CALL algui_check_box_set_checked(alg_widget widget, int32_t checked);` |

### hyperlink（14）

| 函数 | 原型 |
|---|---|
| `algui_hyperlink_create` | `ALG_API alg_widget ALG_CALL algui_hyperlink_create(alg_widget parent, const alg_rect* rect, const char* markup_utf8);` |
| `algui_hyperlink_focus_link` | `ALG_API int32_t ALG_CALL algui_hyperlink_focus_link(alg_widget widget);` |
| `algui_hyperlink_hit` | `ALG_API int32_t ALG_CALL algui_hyperlink_hit(alg_widget widget, float x, float y);` |
| `algui_hyperlink_hover_link` | `ALG_API int32_t ALG_CALL algui_hyperlink_hover_link(alg_widget widget);` |
| `algui_hyperlink_is_visited` | `ALG_API int32_t ALG_CALL algui_hyperlink_is_visited(alg_widget widget, int32_t index);` |
| `algui_hyperlink_link_count` | `ALG_API int32_t ALG_CALL algui_hyperlink_link_count(alg_widget widget);` |
| `algui_hyperlink_link_rect` | `ALG_API int32_t ALG_CALL algui_hyperlink_link_rect(alg_widget widget, int32_t index, alg_rect* out_rect);` |
| `algui_hyperlink_link_text` | `ALG_API const char* ALG_CALL algui_hyperlink_link_text(alg_widget widget, int32_t index);` |
| `algui_hyperlink_link_url` | `ALG_API const char* ALG_CALL algui_hyperlink_link_url(alg_widget widget, int32_t index);` |
| `algui_hyperlink_on_activate` | `ALG_API void ALG_CALL algui_hyperlink_on_activate(alg_widget widget, algui_hyperlink_fn fn, void* user);` |
| `algui_hyperlink_set_text` | `ALG_API int32_t ALG_CALL algui_hyperlink_set_text(alg_widget widget, const char* markup_utf8);` |
| `algui_hyperlink_set_visited` | `ALG_API int32_t ALG_CALL algui_hyperlink_set_visited(alg_widget widget, int32_t index, int32_t visited);` |
| `algui_hyperlink_set_visited_all` | `ALG_API int32_t ALG_CALL algui_hyperlink_set_visited_all(alg_widget widget, int32_t visited);` |
| `algui_hyperlink_text` | `ALG_API const char* ALG_CALL algui_hyperlink_text(alg_widget widget);` |

### icon（9）

| 函数 | 原型 |
|---|---|
| `algui_icon_button_activations` | `ALG_API int32_t ALG_CALL algui_icon_button_activations(alg_widget widget);` |
| `algui_icon_button_set_bg` | `ALG_API void ALG_CALL algui_icon_button_set_bg(alg_widget widget, int32_t state, alg_color color);` |
| `algui_icon_button_set_fg` | `ALG_API void ALG_CALL algui_icon_button_set_fg(alg_widget widget, int32_t state, alg_color color);` |
| `algui_icon_button_set_gap` | `ALG_API void ALG_CALL algui_icon_button_set_gap(alg_widget widget, float gap);` |
| `algui_icon_button_set_icon` | `ALG_API void ALG_CALL algui_icon_button_set_icon(alg_widget widget, alg_image icon);` |
| `algui_icon_button_set_icon_align` | `ALG_API void ALG_CALL algui_icon_button_set_icon_align(alg_widget widget, int32_t align);` |
| `algui_icon_button_set_icon_size` | `ALG_API void ALG_CALL algui_icon_button_set_icon_size(alg_widget widget, float side);` |
| `algui_icon_button_set_padding` | `ALG_API void ALG_CALL algui_icon_button_set_padding(alg_widget widget, float padding_x);` |
| `algui_icon_button_set_radius` | `ALG_API void ALG_CALL algui_icon_button_set_radius(alg_widget widget, float radius);` |

### image（9）

| 函数 | 原型 |
|---|---|
| `algui_image_button_activations` | `ALG_API int32_t ALG_CALL algui_image_button_activations(alg_widget widget);` |
| `algui_image_button_cell_for_state` | `ALG_API int32_t ALG_CALL algui_image_button_cell_for_state(alg_widget widget, int32_t state);` |
| `algui_image_button_image_for_state` | `ALG_API alg_image ALG_CALL algui_image_button_image_for_state(alg_widget widget, int32_t state);` |
| `algui_image_button_mode` | `ALG_API int32_t ALG_CALL algui_image_button_mode(alg_widget widget);` |
| `algui_image_button_set_image` | `ALG_API void ALG_CALL algui_image_button_set_image(alg_widget widget, int32_t state, alg_image image);` |
| `algui_image_button_set_mode` | `ALG_API void ALG_CALL algui_image_button_set_mode(alg_widget widget, int32_t mode);` |
| `algui_image_button_set_nine_margins` | `ALG_API void ALG_CALL algui_image_button_set_nine_margins(alg_widget widget, float left, float top, float right, float bottom);` |
| `algui_image_button_set_states_in_row` | `ALG_API void ALG_CALL algui_image_button_set_states_in_row(alg_widget widget, int32_t count);` |
| `algui_image_button_set_text_color` | `ALG_API void ALG_CALL algui_image_button_set_text_color(alg_widget widget, alg_color normal, alg_color disabled);` |

### progress（2）

| 函数 | 原型 |
|---|---|
| `algui_progress_bar_progress` | `ALG_API float ALG_CALL algui_progress_bar_progress(alg_widget widget);` |
| `algui_progress_bar_set_progress` | `ALG_API void ALG_CALL algui_progress_bar_set_progress(alg_widget widget, float progress); /* 0..1 */` |

### radio（5）

| 函数 | 原型 |
|---|---|
| `algui_radio_checked` | `ALG_API int32_t ALG_CALL algui_radio_checked(alg_widget widget);` |
| `algui_radio_group` | `ALG_API int32_t ALG_CALL algui_radio_group(alg_widget widget);` |
| `algui_radio_on_change` | `ALG_API void ALG_CALL algui_radio_on_change(alg_widget widget, algui_radio_change_fn fn, void* user);` |
| `algui_radio_set_checked` | `ALG_API void ALG_CALL algui_radio_set_checked(alg_widget widget, int32_t checked);` |
| `algui_radio_set_group` | `ALG_API void ALG_CALL algui_radio_set_group(alg_widget widget, int32_t group);` |

### slider（4）

| 函数 | 原型 |
|---|---|
| `algui_slider_on_change` | `ALG_API void ALG_CALL algui_slider_on_change(alg_widget widget, algui_slider_change_fn fn, void* user);` |
| `algui_slider_set_range` | `ALG_API void ALG_CALL algui_slider_set_range(alg_widget widget, float min_value, float max_value);` |
| `algui_slider_set_value` | `ALG_API void ALG_CALL algui_slider_set_value(alg_widget widget, float value);` |
| `algui_slider_value` | `ALG_API float ALG_CALL algui_slider_value(alg_widget widget);` |

### switch（6）

| 函数 | 原型 |
|---|---|
| `algui_switch_anim` | `ALG_API float ALG_CALL algui_switch_anim(alg_widget widget);` |
| `algui_switch_is_on` | `ALG_API int32_t ALG_CALL algui_switch_is_on(alg_widget widget);` |
| `algui_switch_set_on` | `ALG_API void ALG_CALL algui_switch_set_on(alg_widget widget, int32_t on);` |
| `algui_switch_set_variant` | `ALG_API void ALG_CALL algui_switch_set_variant(alg_widget widget, int32_t variant);` |
| `algui_switch_snap_on` | `ALG_API void ALG_CALL algui_switch_snap_on(alg_widget widget, int32_t on);` |
| `algui_switch_variant_of` | `ALG_API int32_t ALG_CALL algui_switch_variant_of(alg_widget widget);` |

## `algui_code_editor.h`

### code（91）

| 函数 | 原型 |
|---|---|
| `algui_code_editor_active_caret_byte` | `ALG_API int32_t ALG_CALL algui_code_editor_active_caret_byte(alg_widget editor);` |
| `algui_code_editor_active_cell` | `ALG_API int32_t ALG_CALL algui_code_editor_active_cell(alg_widget editor, int32_t* out_row, int32_t* out_col);` |
| `algui_code_editor_active_text` | `ALG_API const char* ALG_CALL algui_code_editor_active_text(alg_widget editor);` |
| `algui_code_editor_add_cell` | `ALG_API int32_t ALG_CALL algui_code_editor_add_cell(alg_widget editor, int32_t row, const char* text_utf8, float width, alg_color background, int32_t editable);` |
| `algui_code_editor_add_cell_group` | `ALG_API int32_t ALG_CALL algui_code_editor_add_cell_group(alg_widget editor, int32_t rows, int32_t columns);` |
| `algui_code_editor_add_flow` | `ALG_API int32_t ALG_CALL algui_code_editor_add_flow(alg_widget editor, int32_t first, int32_t last, int32_t depth, int32_t dashed);` |
| `algui_code_editor_add_if_else` | `ALG_API int32_t ALG_CALL algui_code_editor_add_if_else(alg_widget editor, int32_t first, int32_t true_last, int32_t otherwise, int32_t last, int32_t continuation, int32_t depth);` |
| `algui_code_editor_add_loop` | `ALG_API int32_t ALG_CALL algui_code_editor_add_loop(alg_widget editor, int32_t first, int32_t last, int32_t depth, int32_t dashed);` |
| `algui_code_editor_add_row` | `ALG_API int32_t ALG_CALL algui_code_editor_add_row(alg_widget editor);` |
| `algui_code_editor_can_exec_action` | `ALG_API int32_t ALG_CALL algui_code_editor_can_exec_action( alg_widget editor, int32_t action, int32_t param);` |
| `algui_code_editor_can_expand_params` | `ALG_API int32_t ALG_CALL algui_code_editor_can_expand_params(alg_widget editor, int32_t row);` |
| `algui_code_editor_caret_rect` | `ALG_API int32_t ALG_CALL algui_code_editor_caret_rect(alg_widget editor, alg_rect* out_rect);` |
| `algui_code_editor_cell_text` | `ALG_API const char* ALG_CALL algui_code_editor_cell_text(alg_widget editor, int32_t row, int32_t column);` |
| `algui_code_editor_clear_selection` | `ALG_API void ALG_CALL algui_code_editor_clear_selection(alg_widget editor);` |
| `algui_code_editor_color_span` | `ALG_API void ALG_CALL algui_code_editor_color_span(alg_widget editor, int32_t row, int32_t column, int32_t start_byte, int32_t end_byte, alg_color color);` |
| `algui_code_editor_copy_selection` | `ALG_API int32_t ALG_CALL algui_code_editor_copy_selection(alg_widget editor);` |
| `algui_code_editor_cut_selection` | `ALG_API int32_t ALG_CALL algui_code_editor_cut_selection(alg_widget editor);` |
| `algui_code_editor_decl_insert_defaults` | `ALG_API int32_t ALG_CALL algui_code_editor_decl_insert_defaults(alg_widget widget);` |
| `algui_code_editor_delete_selection` | `ALG_API int32_t ALG_CALL algui_code_editor_delete_selection(alg_widget editor);` |
| `algui_code_editor_edit_state` | `ALG_API int32_t ALG_CALL algui_code_editor_edit_state(alg_widget editor);` |
| `algui_code_editor_exec_action` | `ALG_API int32_t ALG_CALL algui_code_editor_exec_action( alg_widget editor, int32_t action, int32_t param);` |
| `algui_code_editor_export_source` | `ALG_API size_t ALG_CALL algui_code_editor_export_source(alg_widget editor, char* buffer, size_t capacity);` |
| `algui_code_editor_flow_range` | `ALG_API int32_t ALG_CALL algui_code_editor_flow_range(alg_widget editor, int32_t index, int32_t* first, int32_t* otherwise, int32_t* last);` |
| `algui_code_editor_focus_cell` | `ALG_API int32_t ALG_CALL algui_code_editor_focus_cell(alg_widget editor, int32_t row, int32_t column, int32_t start_edit);` |
| `algui_code_editor_focus_param_cell` | `ALG_API int32_t ALG_CALL algui_code_editor_focus_param_cell(alg_widget editor, int32_t row, int32_t param_index, int32_t start_edit);` |
| `algui_code_editor_focus_param_path_cell` | `ALG_API int32_t ALG_CALL algui_code_editor_focus_param_path_cell(alg_widget editor, int32_t row, const int32_t* path, int32_t depth, int32_t start_edit);` |
| `algui_code_editor_fold_all` | `ALG_API void ALG_CALL algui_code_editor_fold_all(alg_widget editor, int32_t folded);` |
| `algui_code_editor_get_param_item` | `ALG_API int32_t ALG_CALL algui_code_editor_get_param_item(alg_widget editor, int32_t row, int32_t param_index, algui_code_param_meta* out_meta, char* value_buf, int32_t value_cap);` |
| `algui_code_editor_has_row_selection` | `ALG_API int32_t ALG_CALL algui_code_editor_has_row_selection(alg_widget editor);` |
| `algui_code_editor_hit_test` | `ALG_API int32_t ALG_CALL algui_code_editor_hit_test( alg_widget editor, float window_x, float window_y, algui_code_hover_info* out_info);` |
| `algui_code_editor_is_param_expanded` | `ALG_API int32_t ALG_CALL algui_code_editor_is_param_expanded(alg_widget editor, int32_t row);` |
| `algui_code_editor_is_param_path_expanded` | `ALG_API int32_t ALG_CALL algui_code_editor_is_param_path_expanded(alg_widget editor, int32_t row, const int32_t* path, int32_t depth);` |
| `algui_code_editor_is_row_selected` | `ALG_API int32_t ALG_CALL algui_code_editor_is_row_selected(alg_widget editor, int32_t row);` |
| `algui_code_editor_load_source` | `ALG_API int32_t ALG_CALL algui_code_editor_load_source(alg_widget editor, const char* utf8, int32_t* error_line);` |
| `algui_code_editor_merge_cells` | `ALG_API int32_t ALG_CALL algui_code_editor_merge_cells(alg_widget editor, int32_t row, int32_t column, int32_t rows, int32_t columns);` |
| `algui_code_editor_on_before_commit` | `ALG_API void ALG_CALL algui_code_editor_on_before_commit(alg_widget editor, algui_code_editor_before_commit_fn fn, void* user);` |
| `algui_code_editor_on_caret_change` | `ALG_API void ALG_CALL algui_code_editor_on_caret_change(alg_widget editor, algui_code_editor_caret_fn fn, void* user);` |
| `algui_code_editor_on_cell_activate` | `ALG_API void ALG_CALL algui_code_editor_on_cell_activate(alg_widget editor, algui_code_editor_cell_activate_fn fn, void* user);` |
| `algui_code_editor_on_change` | `ALG_API void ALG_CALL algui_code_editor_on_change(alg_widget editor, algui_code_editor_change_fn fn, void* user);` |
| `algui_code_editor_on_context_menu` | `ALG_API void ALG_CALL algui_code_editor_on_context_menu( alg_widget editor, algui_code_editor_context_menu_fn fn, void* user);` |
| `algui_code_editor_on_ctrl_click` | `ALG_API void ALG_CALL algui_code_editor_on_ctrl_click( alg_widget editor, algui_code_editor_ctrl_click_fn fn, void* user);` |
| `algui_code_editor_on_ctrl_probe` | `ALG_API void ALG_CALL algui_code_editor_on_ctrl_probe( alg_widget editor, algui_code_editor_ctrl_click_fn fn, void* user);` |
| `algui_code_editor_on_draft` | `ALG_API void ALG_CALL algui_code_editor_on_draft(alg_widget editor, algui_code_editor_change_fn fn, void* user);` |
| `algui_code_editor_on_draw` | `ALG_API void ALG_CALL algui_code_editor_on_draw(alg_widget editor, algui_code_editor_draw_fn fn, void* user);` |
| `algui_code_editor_on_edit_end` | `ALG_API void ALG_CALL algui_code_editor_on_edit_end(alg_widget editor, alg_click_fn fn, void* user);` |
| `algui_code_editor_on_gutter_click` | `ALG_API void ALG_CALL algui_code_editor_on_gutter_click(alg_widget editor, algui_code_editor_gutter_fn fn, void* user);` |
| `algui_code_editor_on_hover` | `ALG_API void ALG_CALL algui_code_editor_on_hover( alg_widget editor, algui_code_editor_hover_fn fn, void* user);` |
| `algui_code_editor_on_key_code_preview` | `ALG_API void ALG_CALL algui_code_editor_on_key_code_preview(alg_widget editor, algui_code_editor_key_code_fn fn, void* user);` |
| `algui_code_editor_on_key_preview` | `ALG_API void ALG_CALL algui_code_editor_on_key_preview(alg_widget editor, algui_code_editor_key_fn fn, void* user);` |
| `algui_code_editor_on_source_preview` | `ALG_API void ALG_CALL algui_code_editor_on_source_preview(alg_widget editor, algui_code_editor_source_preview_fn fn, void* user);` |
| `algui_code_editor_param_count` | `ALG_API int32_t ALG_CALL algui_code_editor_param_count(alg_widget editor, int32_t row);` |
| `algui_code_editor_param_path_toggle_rect` | `ALG_API int32_t ALG_CALL algui_code_editor_param_path_toggle_rect(alg_widget editor, int32_t row, const int32_t* path, int32_t depth, alg_rect* out_rect);` |
| `algui_code_editor_param_toggle_rect` | `ALG_API int32_t ALG_CALL algui_code_editor_param_toggle_rect(alg_widget editor, int32_t row, alg_rect* out_rect);` |
| `algui_code_editor_paste_selection` | `ALG_API int32_t ALG_CALL algui_code_editor_paste_selection(alg_widget editor);` |
| `algui_code_editor_readonly` | `ALG_API int32_t ALG_CALL algui_code_editor_readonly(alg_widget editor);` |
| `algui_code_editor_redo` | `ALG_API int32_t ALG_CALL algui_code_editor_redo(alg_widget editor);` |
| `algui_code_editor_register_block` | `ALG_API int32_t ALG_CALL algui_code_editor_register_block(alg_widget editor, int32_t kind, const char* start, const char* end, const char* branch, const char* fallback);` |
| `algui_code_editor_replace_source_undoable` | `ALG_API int32_t ALG_CALL algui_code_editor_replace_source_undoable(alg_widget editor, const char* utf8, int32_t* error_line);` |
| `algui_code_editor_row_count` | `ALG_API int32_t ALG_CALL algui_code_editor_row_count(alg_widget editor);` |
| `algui_code_editor_row_decl_kind` | `ALG_API int32_t ALG_CALL algui_code_editor_row_decl_kind(alg_widget editor, int32_t row);` |
| `algui_code_editor_row_flags` | `ALG_API uint32_t ALG_CALL algui_code_editor_row_flags(alg_widget editor, int32_t row);` |
| `algui_code_editor_scroll_to_row` | `ALG_API void ALG_CALL algui_code_editor_scroll_to_row(alg_widget editor, int32_t row);` |
| `algui_code_editor_select_all` | `ALG_API void ALG_CALL algui_code_editor_select_all(alg_widget editor);` |
| `algui_code_editor_select_cell_range` | `ALG_API int32_t ALG_CALL algui_code_editor_select_cell_range( alg_widget widget, int32_t row, int32_t col, int32_t byte_start, int32_t byte_len);` |
| `algui_code_editor_selected_row_count` | `ALG_API int32_t ALG_CALL algui_code_editor_selected_row_count(alg_widget editor);` |
| `algui_code_editor_set_active_text` | `ALG_API int32_t ALG_CALL algui_code_editor_set_active_text(alg_widget editor, const char* text_utf8);` |
| `algui_code_editor_set_active_text_ex` | `ALG_API int32_t ALG_CALL algui_code_editor_set_active_text_ex(alg_widget editor, const char* text_utf8, int32_t caret_byte);` |
| `algui_code_editor_set_cell` | `ALG_API int32_t ALG_CALL algui_code_editor_set_cell(alg_widget editor, int32_t row, int32_t column, const char* text_utf8, int32_t editable);` |
| `algui_code_editor_set_cell_background` | `ALG_API void ALG_CALL algui_code_editor_set_cell_background(alg_widget editor, int32_t row, int32_t column, alg_color background);` |
| `algui_code_editor_set_condition_words` | `ALG_API void ALG_CALL algui_code_editor_set_condition_words(alg_widget editor, const char* if_true_utf8, const char* if_else_utf8);` |
| `algui_code_editor_set_decl_insert_defaults` | `ALG_API void ALG_CALL algui_code_editor_set_decl_insert_defaults(alg_widget widget, int32_t enable);` |
| `algui_code_editor_set_diag_focus` | `ALG_API void ALG_CALL algui_code_editor_set_diag_focus(alg_widget editor, int32_t row);` |
| `algui_code_editor_set_else_folded` | `ALG_API void ALG_CALL algui_code_editor_set_else_folded(alg_widget editor, int32_t flow, int32_t folded);` |
| `algui_code_editor_set_flow_attachment` | `ALG_API void ALG_CALL algui_code_editor_set_flow_attachment(alg_widget editor, int32_t flow, int32_t arrival, float start_y_offset, float end_y_offset);` |
| `algui_code_editor_set_folded` | `ALG_API void ALG_CALL algui_code_editor_set_folded(alg_widget editor, int32_t flow, int32_t folded);` |
| `algui_code_editor_set_group_column_weight` | `ALG_API int32_t ALG_CALL algui_code_editor_set_group_column_weight(alg_widget editor, int32_t group_row, int32_t column, float weight);` |
| `algui_code_editor_set_palette` | `ALG_API void ALG_CALL algui_code_editor_set_palette(alg_widget editor, int32_t brackets, const alg_color* colors, int32_t count);` |
| `algui_code_editor_set_param_expanded` | `ALG_API int32_t ALG_CALL algui_code_editor_set_param_expanded(alg_widget editor, int32_t row, int32_t expanded);` |
| `algui_code_editor_set_param_path_expanded` | `ALG_API int32_t ALG_CALL algui_code_editor_set_param_path_expanded(alg_widget editor, int32_t row, const int32_t* path, int32_t depth, int32_t expanded);` |
| `algui_code_editor_set_param_provider` | `ALG_API void ALG_CALL algui_code_editor_set_param_provider(alg_widget editor, algui_code_editor_param_provider_fn fn, void* user);` |
| `algui_code_editor_set_param_value` | `ALG_API int32_t ALG_CALL algui_code_editor_set_param_value(alg_widget editor, int32_t row, int32_t param_index, const char* value_utf8);` |
| `algui_code_editor_set_readonly` | `ALG_API void ALG_CALL algui_code_editor_set_readonly(alg_widget editor, int32_t readonly);` |
| `algui_code_editor_set_row_flags` | `ALG_API void ALG_CALL algui_code_editor_set_row_flags(alg_widget editor, int32_t row, uint32_t flags);` |
| `algui_code_editor_set_row_indent` | `ALG_API void ALG_CALL algui_code_editor_set_row_indent(alg_widget editor, int32_t row, int32_t level);` |
| `algui_code_editor_set_search_highlight` | `ALG_API void ALG_CALL algui_code_editor_set_search_highlight( alg_widget widget, const char* query_utf8, int32_t match_case, int32_t whole_word, int32_t cur_row, int32_t cur_col, int32_t cur_byte_start, int32_t cur_byte_len);` |
| `algui_code_editor_set_words` | `ALG_API void ALG_CALL algui_code_editor_set_words(alg_widget editor, int32_t functions, const char* const* words, int32_t count);` |
| `algui_code_editor_toggle_fold` | `ALG_API int32_t ALG_CALL algui_code_editor_toggle_fold(alg_widget editor, int32_t row);` |
| `algui_code_editor_toggle_param_expand` | `ALG_API int32_t ALG_CALL algui_code_editor_toggle_param_expand(alg_widget editor, int32_t row);` |
| `algui_code_editor_undo` | `ALG_API int32_t ALG_CALL algui_code_editor_undo(alg_widget editor);` |
| `algui_code_editor_unmerge_cells` | `ALG_API int32_t ALG_CALL algui_code_editor_unmerge_cells(alg_widget editor, int32_t row, int32_t column);` |
| `algui_code_editor_visible_row_count` | `ALG_API int32_t ALG_CALL algui_code_editor_visible_row_count(alg_widget editor);` |

## `algui_color.h`

### color（38）

| 函数 | 原型 |
|---|---|
| `algui_color_format` | `ALG_API int32_t ALG_CALL algui_color_format(alg_color c, char* buf, int32_t cap);` |
| `algui_color_hsv_at_xy` | `ALG_API int32_t ALG_CALL algui_color_hsv_at_xy(const alg_rect* area, float x, float y, float value, alg_color* out_color);` |
| `algui_color_hsv_marker_xy` | `ALG_API int32_t ALG_CALL algui_color_hsv_marker_xy(const alg_rect* area, float h, float s, float* out_x, float* out_y);` |
| `algui_color_hsv_to_rgb` | `ALG_API int32_t ALG_CALL algui_color_hsv_to_rgb(float h, float s, float v, alg_color* out);` |
| `algui_color_palette_cell_rect` | `ALG_API int32_t ALG_CALL algui_color_palette_cell_rect(float origin_x, float origin_y, int32_t cols, float swatch_w, float swatch_h, float gap, int32_t index, alg_rect* out_rect);` |
| `algui_color_palette_color` | `ALG_API alg_color ALG_CALL algui_color_palette_color(alg_widget widget);` |
| `algui_color_palette_count` | `ALG_API int32_t ALG_CALL algui_color_palette_count(alg_widget widget);` |
| `algui_color_palette_create` | `ALG_API alg_widget ALG_CALL algui_color_palette_create(alg_widget parent, const alg_rect* rect);` |
| `algui_color_palette_default` | `ALG_API int32_t ALG_CALL algui_color_palette_default(alg_color* out, int32_t cap);` |
| `algui_color_palette_hit` | `ALG_API int32_t ALG_CALL algui_color_palette_hit(float origin_x, float origin_y, int32_t cols, float swatch_w, float swatch_h, float gap, int32_t count, float x, float y);` |
| `algui_color_palette_hit_at` | `ALG_API int32_t ALG_CALL algui_color_palette_hit_at(alg_widget widget, float x, float y);` |
| `algui_color_palette_hsv_hit` | `ALG_API int32_t ALG_CALL algui_color_palette_hsv_hit(alg_widget widget, float x, float y, alg_color* out_color);` |
| `algui_color_palette_hsv_rect` | `ALG_API int32_t ALG_CALL algui_color_palette_hsv_rect(alg_widget widget, alg_rect* out_rect);` |
| `algui_color_palette_index` | `ALG_API int32_t ALG_CALL algui_color_palette_index(alg_widget widget);` |
| `algui_color_palette_on_change` | `ALG_API void ALG_CALL algui_color_palette_on_change(alg_widget widget, algui_color_palette_fn fn, void* user);` |
| `algui_color_palette_set_color` | `ALG_API int32_t ALG_CALL algui_color_palette_set_color(alg_widget widget, alg_color color);` |
| `algui_color_palette_set_colors` | `ALG_API int32_t ALG_CALL algui_color_palette_set_colors(alg_widget widget, const alg_color* colors, int32_t n);` |
| `algui_color_palette_set_index` | `ALG_API int32_t ALG_CALL algui_color_palette_set_index(alg_widget widget, int32_t index);` |
| `algui_color_palette_set_value` | `ALG_API int32_t ALG_CALL algui_color_palette_set_value(alg_widget widget, float value);` |
| `algui_color_palette_swatch_rect` | `ALG_API int32_t ALG_CALL algui_color_palette_swatch_rect(alg_widget widget, int32_t index, alg_rect* out_rect);` |
| `algui_color_palette_value` | `ALG_API float ALG_CALL algui_color_palette_value(alg_widget widget);` |
| `algui_color_palette_value_rect` | `ALG_API int32_t ALG_CALL algui_color_palette_value_rect(alg_widget widget, alg_rect* out_rect);` |
| `algui_color_parse` | `ALG_API int32_t ALG_CALL algui_color_parse(const char* text, alg_color* out);` |
| `algui_color_picker_close` | `ALG_API int32_t ALG_CALL algui_color_picker_close(alg_widget widget, int32_t cancel);` |
| `algui_color_picker_color` | `ALG_API alg_color ALG_CALL algui_color_picker_color(alg_widget widget);` |
| `algui_color_picker_create` | `ALG_API alg_widget ALG_CALL algui_color_picker_create(alg_widget parent, const alg_rect* rect);` |
| `algui_color_picker_is_none` | `ALG_API int32_t ALG_CALL algui_color_picker_is_none(alg_widget widget);` |
| `algui_color_picker_is_open` | `ALG_API int32_t ALG_CALL algui_color_picker_is_open(alg_widget widget);` |
| `algui_color_picker_on_change` | `ALG_API void ALG_CALL algui_color_picker_on_change(alg_widget widget, algui_color_picker_fn fn, void* user);` |
| `algui_color_picker_on_commit` | `ALG_API void ALG_CALL algui_color_picker_on_commit(alg_widget widget, algui_color_picker_fn fn, void* user);` |
| `algui_color_picker_open` | `ALG_API int32_t ALG_CALL algui_color_picker_open(alg_widget widget);` |
| `algui_color_picker_palette` | `ALG_API alg_widget ALG_CALL algui_color_picker_palette(alg_widget widget);` |
| `algui_color_picker_set_allow_none` | `ALG_API int32_t ALG_CALL algui_color_picker_set_allow_none(alg_widget widget, int32_t allow);` |
| `algui_color_picker_set_color` | `ALG_API int32_t ALG_CALL algui_color_picker_set_color(alg_widget widget, alg_color color);` |
| `algui_color_picker_set_none` | `ALG_API int32_t ALG_CALL algui_color_picker_set_none(alg_widget widget, int32_t none);` |
| `algui_color_rgb_to_hsv` | `ALG_API int32_t ALG_CALL algui_color_rgb_to_hsv(alg_color in, float* h, float* s, float* v);` |
| `algui_color_value_at_y` | `ALG_API float ALG_CALL algui_color_value_at_y(const alg_rect* bar, float y);` |
| `algui_color_value_marker_y` | `ALG_API float ALG_CALL algui_color_value_marker_y(const alg_rect* bar, float value);` |

## `algui_console.h`

### console（34）

| 函数 | 原型 |
|---|---|
| `algui_console_add` | `ALG_API int32_t ALG_CALL algui_console_add(alg_widget widget, int32_t level, const char* time_utf8, const char* text_utf8);` |
| `algui_console_add_ex` | `ALG_API int32_t ALG_CALL algui_console_add_ex(alg_widget widget, int32_t side, const char* sender_utf8, const char* time_utf8, const char* text_utf8);` |
| `algui_console_add_separator` | `ALG_API int32_t ALG_CALL algui_console_add_separator(alg_widget widget, const char* text_utf8);` |
| `algui_console_at_bottom` | `ALG_API int32_t ALG_CALL algui_console_at_bottom(alg_widget widget);` |
| `algui_console_clear` | `ALG_API void ALG_CALL algui_console_clear(alg_widget widget);` |
| `algui_console_copy` | `ALG_API int32_t ALG_CALL algui_console_copy(alg_widget widget);` |
| `algui_console_copy_rect` | `ALG_API int32_t ALG_CALL algui_console_copy_rect(alg_widget widget, int32_t index, alg_rect* out_rect);` |
| `algui_console_input` | `ALG_API alg_widget ALG_CALL algui_console_input(alg_widget widget);` |
| `algui_console_line_at` | `ALG_API int32_t ALG_CALL algui_console_line_at(alg_widget widget, float x, float y);` |
| `algui_console_line_count` | `ALG_API int32_t ALG_CALL algui_console_line_count(alg_widget widget);` |
| `algui_console_line_rect` | `ALG_API int32_t ALG_CALL algui_console_line_rect(alg_widget widget, int32_t index, alg_rect* out_rect);` |
| `algui_console_line_sender` | `ALG_API int32_t ALG_CALL algui_console_line_sender(alg_widget widget, int32_t index, char* buf, int32_t cap);` |
| `algui_console_line_side` | `ALG_API int32_t ALG_CALL algui_console_line_side(alg_widget widget, int32_t index);` |
| `algui_console_line_text` | `ALG_API int32_t ALG_CALL algui_console_line_text(alg_widget widget, int32_t index, char* buf, int32_t cap);` |
| `algui_console_line_time` | `ALG_API int32_t ALG_CALL algui_console_line_time(alg_widget widget, int32_t index, char* buf, int32_t cap);` |
| `algui_console_link_at` | `ALG_API int32_t ALG_CALL algui_console_link_at(alg_widget widget, float x, float y, char* buf, int32_t cap);` |
| `algui_console_msg_rect` | `ALG_API int32_t ALG_CALL algui_console_msg_rect(alg_widget widget, int32_t index, alg_rect* out_rect);` |
| `algui_console_on_activate` | `ALG_API void ALG_CALL algui_console_on_activate(alg_widget widget, algui_console_activate_fn fn, void* user);` |
| `algui_console_on_context_menu` | `ALG_API void ALG_CALL algui_console_on_context_menu(alg_widget widget, algui_console_context_menu_fn fn, void* user);` |
| `algui_console_on_link` | `ALG_API void ALG_CALL algui_console_on_link(alg_widget widget, algui_console_link_fn fn, void* user);` |
| `algui_console_on_stick_change` | `ALG_API void ALG_CALL algui_console_on_stick_change(alg_widget widget, algui_console_stick_fn fn, void* user);` |
| `algui_console_on_submit` | `ALG_API void ALG_CALL algui_console_on_submit(alg_widget widget, algui_console_submit_fn fn, void* user);` |
| `algui_console_scroll` | `ALG_API float ALG_CALL algui_console_scroll(alg_widget widget);` |
| `algui_console_scroll_to_bottom` | `ALG_API void ALG_CALL algui_console_scroll_to_bottom(alg_widget widget);` |
| `algui_console_select_all` | `ALG_API void ALG_CALL algui_console_select_all(alg_widget widget);` |
| `algui_console_selected` | `ALG_API int32_t ALG_CALL algui_console_selected(alg_widget widget);` |
| `algui_console_selection` | `ALG_API void ALG_CALL algui_console_selection(alg_widget widget, int32_t* lo, int32_t* hi);` |
| `algui_console_set_scroll` | `ALG_API void ALG_CALL algui_console_set_scroll(alg_widget widget, float offset);` |
| `algui_console_set_selected` | `ALG_API void ALG_CALL algui_console_set_selected(alg_widget widget, int32_t index);` |
| `algui_console_submit` | `ALG_API int32_t ALG_CALL algui_console_submit(alg_widget widget);` |
| `algui_console_text` | `ALG_API int32_t ALG_CALL algui_console_text(alg_widget widget, char* buf, int32_t cap);` |
| `algui_console_trimmed` | `ALG_API int32_t ALG_CALL algui_console_trimmed(alg_widget widget);` |
| `algui_console_visible_count` | `ALG_API int32_t ALG_CALL algui_console_visible_count(alg_widget widget);` |
| `algui_console_visible_first` | `ALG_API int32_t ALG_CALL algui_console_visible_first(alg_widget widget);` |

## `algui_controls.h`

### extras（1）

| 函数 | 原型 |
|---|---|
| `algui_extras_register` | `ALG_API int32_t ALG_CALL algui_extras_register(alg_engine engine);` |

## `algui_decl.h`

### decl（13）

| 函数 | 原型 |
|---|---|
| `alg_decl_bind_commands` | `ALG_API int32_t ALG_CALL alg_decl_bind_commands(alg_decl_doc* doc, alg_decl_command_fn fn, void* user);` |
| `alg_decl_build` | `ALG_API alg_decl_doc* ALG_CALL alg_decl_build(alg_engine engine, alg_widget parent, const char* json_utf8);` |
| `alg_decl_command` | `ALG_API const char* ALG_CALL alg_decl_command(const alg_decl_doc* doc, const char* id_utf8);` |
| `alg_decl_destroy` | `ALG_API void ALG_CALL alg_decl_destroy(alg_decl_doc* doc);` |
| `alg_decl_diagnostics` | `ALG_API const char* ALG_CALL alg_decl_diagnostics(const alg_decl_doc* doc);` |
| `alg_decl_error_count` | `ALG_API int32_t ALG_CALL alg_decl_error_count(const alg_decl_doc* doc);` |
| `alg_decl_find` | `ALG_API alg_widget ALG_CALL alg_decl_find(const alg_decl_doc* doc, const char* id_utf8);` |
| `alg_decl_node_count` | `ALG_API int32_t ALG_CALL alg_decl_node_count(const alg_decl_doc* doc);` |
| `alg_decl_ok` | `ALG_API int32_t ALG_CALL alg_decl_ok(const alg_decl_doc* doc);` |
| `alg_decl_reapply_css` | `ALG_API int32_t ALG_CALL alg_decl_reapply_css(alg_decl_doc* doc, const char* css_utf8);` |
| `alg_decl_root` | `ALG_API alg_widget ALG_CALL alg_decl_root(const alg_decl_doc* doc);` |
| `alg_decl_type` | `ALG_API const char* ALG_CALL alg_decl_type(const alg_decl_doc* doc, const char* id_utf8);` |
| `alg_decl_warning_count` | `ALG_API int32_t ALG_CALL alg_decl_warning_count(const alg_decl_doc* doc);` |

## `algui_desktop.h`

### window（7）

| 函数 | 原型 |
|---|---|
| `alg_window_get_bounds_px` | `ALG_API int32_t ALG_CALL alg_window_get_bounds_px(alg_window window, alg_desktop_rect* out);` |
| `alg_window_monitors` | `ALG_API int32_t ALG_CALL alg_window_monitors(alg_window window, alg_monitor_info* out, int32_t capacity);` |
| `alg_window_on_desktop_event` | `ALG_API int32_t ALG_CALL alg_window_on_desktop_event(alg_window window, alg_desktop_event_fn fn, void* user);` |
| `alg_window_remove_tray_icon` | `ALG_API void ALG_CALL alg_window_remove_tray_icon(alg_window window);` |
| `alg_window_restore_bounds` | `ALG_API int32_t ALG_CALL alg_window_restore_bounds(alg_window window, const alg_desktop_rect* saved);` |
| `alg_window_set_tray_icon` | `ALG_API int32_t ALG_CALL alg_window_set_tray_icon(alg_window window, const void* bgra, int32_t width, int32_t height, const char* tooltip_utf8);` |
| `alg_window_system_theme` | `ALG_API int32_t ALG_CALL alg_window_system_theme(alg_window window);` |

## `algui_dialogs.h`

### edit（12）

| 函数 | 原型 |
|---|---|
| `algui_edit_file_browse` | `ALG_API void ALG_CALL algui_edit_file_browse(alg_widget widget);` |
| `algui_edit_file_create` | `ALG_API alg_widget ALG_CALL algui_edit_file_create(alg_widget parent, const alg_rect* bounds);` |
| `algui_edit_file_edit_part` | `ALG_API alg_widget ALG_CALL algui_edit_file_edit_part(alg_widget widget);` |
| `algui_edit_file_editable` | `ALG_API int32_t ALG_CALL algui_edit_file_editable(alg_widget widget);` |
| `algui_edit_file_on_change` | `ALG_API void ALG_CALL algui_edit_file_on_change(alg_widget widget, algui_edit_file_change_fn fn, void* user);` |
| `algui_edit_file_path` | `ALG_API int32_t ALG_CALL algui_edit_file_path(alg_widget widget, char* buf, int32_t cap);` |
| `algui_edit_file_set_default_dir` | `ALG_API void ALG_CALL algui_edit_file_set_default_dir(alg_widget widget, const char* dir_utf8);` |
| `algui_edit_file_set_editable` | `ALG_API void ALG_CALL algui_edit_file_set_editable(alg_widget widget, int32_t editable);` |
| `algui_edit_file_set_filters` | `ALG_API void ALG_CALL algui_edit_file_set_filters(alg_widget widget, const char* filters_utf8, int32_t filter_index);` |
| `algui_edit_file_set_mode` | `ALG_API void ALG_CALL algui_edit_file_set_mode(alg_widget widget, int32_t mode);` |
| `algui_edit_file_set_path` | `ALG_API void ALG_CALL algui_edit_file_set_path(alg_widget widget, const char* path_utf8);` |
| `algui_edit_file_set_relative_dir` | `ALG_API void ALG_CALL algui_edit_file_set_relative_dir(alg_widget widget, const char* base_dir_utf8);` |

### file（17）

| 函数 | 原型 |
|---|---|
| `algui_file_dialog_accept` | `ALG_API void ALG_CALL algui_file_dialog_accept(alg_widget dialog);` |
| `algui_file_dialog_cancel` | `ALG_API void ALG_CALL algui_file_dialog_cancel(alg_widget dialog);` |
| `algui_file_dialog_create` | `ALG_API alg_widget ALG_CALL algui_file_dialog_create(alg_widget parent, const alg_file_dialog_desc* desc, algui_file_dialog_done_fn on_done, void* user);` |
| `algui_file_dialog_directory` | `ALG_API int32_t ALG_CALL algui_file_dialog_directory(alg_widget dialog, char* buf, int32_t cap);` |
| `algui_file_dialog_go_back` | `ALG_API int32_t ALG_CALL algui_file_dialog_go_back(alg_widget dialog);` |
| `algui_file_dialog_go_up` | `ALG_API int32_t ALG_CALL algui_file_dialog_go_up(alg_widget dialog);` |
| `algui_file_dialog_has_confirm` | `ALG_API int32_t ALG_CALL algui_file_dialog_has_confirm(alg_widget dialog);` |
| `algui_file_dialog_measure` | `ALG_API void ALG_CALL algui_file_dialog_measure(uint32_t flags, int32_t* out_w, int32_t* out_h);` |
| `algui_file_dialog_navigate` | `ALG_API int32_t ALG_CALL algui_file_dialog_navigate(alg_widget dialog, const char* dir_utf8);` |
| `algui_file_dialog_part` | `ALG_API alg_widget ALG_CALL algui_file_dialog_part(alg_widget dialog, int32_t part);` |
| `algui_file_dialog_result` | `ALG_API int32_t ALG_CALL algui_file_dialog_result(alg_widget dialog, alg_file_dialog_result* out_result);` |
| `algui_file_dialog_selected_count` | `ALG_API int32_t ALG_CALL algui_file_dialog_selected_count(alg_widget dialog);` |
| `algui_file_dialog_selected_path` | `ALG_API int32_t ALG_CALL algui_file_dialog_selected_path(alg_widget dialog, int32_t index, char* buf, int32_t cap);` |
| `algui_file_dialog_set_filter_index` | `ALG_API int32_t ALG_CALL algui_file_dialog_set_filter_index(alg_widget dialog, int32_t index);` |
| `algui_file_dialog_set_view_mode` | `ALG_API void ALG_CALL algui_file_dialog_set_view_mode(alg_widget dialog, int32_t view_mode);` |
| `algui_file_dialog_view_mode` | `ALG_API int32_t ALG_CALL algui_file_dialog_view_mode(alg_widget dialog);` |
| `algui_file_pattern_match` | `ALG_API int32_t ALG_CALL algui_file_pattern_match(const char* filename_utf8, const char* pattern_utf8);` |

### find（9）

| 函数 | 原型 |
|---|---|
| `algui_find_replace_close` | `ALG_API void ALG_CALL algui_find_replace_close(alg_widget dialog);` |
| `algui_find_replace_create` | `ALG_API alg_widget ALG_CALL algui_find_replace_create(alg_widget parent, const alg_find_replace_desc* initial, algui_find_replace_fn on_action, void* user);` |
| `algui_find_replace_measure` | `ALG_API void ALG_CALL algui_find_replace_measure(int32_t mode, int32_t* out_w, int32_t* out_h);` |
| `algui_find_replace_part` | `ALG_API alg_widget ALG_CALL algui_find_replace_part(alg_widget dialog, int32_t part);` |
| `algui_find_replace_resize_to_content` | `ALG_API int32_t ALG_CALL algui_find_replace_resize_to_content(alg_widget dialog);` |
| `algui_find_replace_set_find_text` | `ALG_API void ALG_CALL algui_find_replace_set_find_text(alg_widget dialog, const char* text_utf8);` |
| `algui_find_replace_set_replace_text` | `ALG_API void ALG_CALL algui_find_replace_set_replace_text(alg_widget dialog, const char* text_utf8);` |
| `algui_find_replace_state` | `ALG_API int32_t ALG_CALL algui_find_replace_state(alg_widget dialog, alg_find_replace_desc* out_state);` |
| `algui_find_text_utf8` | `ALG_API int32_t ALG_CALL algui_find_text_utf8(const char* haystack_utf8, int32_t start_byte, const char* needle_utf8, uint32_t flags, int32_t* out_start_byte, int32_t* out_end_byte);` |

### font（6）

| 函数 | 原型 |
|---|---|
| `algui_font_dialog_close` | `ALG_API void ALG_CALL algui_font_dialog_close(alg_widget dialog, int32_t event);` |
| `algui_font_dialog_create` | `ALG_API alg_widget ALG_CALL algui_font_dialog_create(alg_widget parent, const alg_font_desc* initial, algui_font_dialog_fn on_result, void* user);` |
| `algui_font_dialog_measure` | `ALG_API void ALG_CALL algui_font_dialog_measure(int32_t* out_w, int32_t* out_h);` |
| `algui_font_dialog_part` | `ALG_API alg_widget ALG_CALL algui_font_dialog_part(alg_widget dialog, int32_t part);` |
| `algui_font_dialog_resize_to_content` | `ALG_API int32_t ALG_CALL algui_font_dialog_resize_to_content(alg_widget dialog);` |
| `algui_font_dialog_result` | `ALG_API int32_t ALG_CALL algui_font_dialog_result(alg_widget dialog, alg_font_desc* out_result);` |

### message（17）

| 函数 | 原型 |
|---|---|
| `algui_message_dialog_button_count` | `ALG_API int32_t ALG_CALL algui_message_dialog_button_count(alg_widget dialog);` |
| `algui_message_dialog_button_id` | `ALG_API int32_t ALG_CALL algui_message_dialog_button_id(alg_widget dialog, int32_t index);` |
| `algui_message_dialog_button_rect` | `ALG_API int32_t ALG_CALL algui_message_dialog_button_rect(alg_widget dialog, int32_t index, alg_rect* out_rect);` |
| `algui_message_dialog_close` | `ALG_API void ALG_CALL algui_message_dialog_close(alg_widget dialog, int32_t button_id);` |
| `algui_message_dialog_create` | `ALG_API alg_widget ALG_CALL algui_message_dialog_create(alg_widget parent, const alg_message_dialog_desc* desc);` |
| `algui_message_dialog_expando_open` | `ALG_API int32_t ALG_CALL algui_message_dialog_expando_open(alg_widget dialog);` |
| `algui_message_dialog_hit_button` | `ALG_API int32_t ALG_CALL algui_message_dialog_hit_button(alg_widget dialog, float x, float y);` |
| `algui_message_dialog_hover_button` | `ALG_API int32_t ALG_CALL algui_message_dialog_hover_button(alg_widget dialog);` |
| `algui_message_dialog_on_result` | `ALG_API void ALG_CALL algui_message_dialog_on_result(alg_widget dialog, algui_message_dialog_fn fn, void* user);` |
| `algui_message_dialog_progress` | `ALG_API alg_widget ALG_CALL algui_message_dialog_progress(alg_widget dialog);` |
| `algui_message_dialog_radio_index` | `ALG_API int32_t ALG_CALL algui_message_dialog_radio_index(alg_widget dialog);` |
| `algui_message_dialog_resize_to_content` | `ALG_API int32_t ALG_CALL algui_message_dialog_resize_to_content(alg_widget dialog);` |
| `algui_message_dialog_set_expando_open` | `ALG_API int32_t ALG_CALL algui_message_dialog_set_expando_open(alg_widget dialog, int32_t open);` |
| `algui_message_dialog_set_radio_index` | `ALG_API int32_t ALG_CALL algui_message_dialog_set_radio_index(alg_widget dialog, int32_t index);` |
| `algui_message_dialog_set_verification_checked` | `ALG_API int32_t ALG_CALL algui_message_dialog_set_verification_checked(alg_widget dialog, int32_t checked);` |
| `algui_message_dialog_verification_checked` | `ALG_API int32_t ALG_CALL algui_message_dialog_verification_checked(alg_widget dialog);` |
| `algui_message_dialog_verification_rect` | `ALG_API int32_t ALG_CALL algui_message_dialog_verification_rect(alg_widget dialog, alg_rect* out_rect);` |

## `algui_dock.h`

### dock（14）

| 函数 | 原型 |
|---|---|
| `algui_dock_add` | `ALG_API alg_widget ALG_CALL algui_dock_add(alg_widget host, const char* title_utf8, alg_widget relative_body, int32_t side);` |
| `algui_dock_create` | `ALG_API alg_widget ALG_CALL algui_dock_create(alg_widget parent, const alg_rect* rect);` |
| `algui_dock_export_layout` | `ALG_API const char* ALG_CALL algui_dock_export_layout(alg_widget host);` |
| `algui_dock_import_layout` | `ALG_API int32_t ALG_CALL algui_dock_import_layout(alg_widget host, const char* layout_utf8);` |
| `algui_dock_indicator_rect` | `ALG_API int32_t ALG_CALL algui_dock_indicator_rect(alg_widget host, int32_t side, int32_t outer, alg_rect* out);` |
| `algui_dock_pane_rect` | `ALG_API int32_t ALG_CALL algui_dock_pane_rect(alg_widget host, alg_widget body, alg_rect* out);` |
| `algui_dock_preview_rect` | `ALG_API int32_t ALG_CALL algui_dock_preview_rect(alg_widget host, alg_rect* out);` |
| `algui_dock_select` | `ALG_API int32_t ALG_CALL algui_dock_select(alg_widget host, alg_widget body);` |
| `algui_dock_selected` | `ALG_API alg_widget ALG_CALL algui_dock_selected(alg_widget host, alg_widget body);` |
| `algui_dock_set_arrange_listener` | `ALG_API void ALG_CALL algui_dock_set_arrange_listener(alg_widget host, algui_dock_arrange_fn cb, void* user);` |
| `algui_dock_set_pane_key` | `ALG_API int32_t ALG_CALL algui_dock_set_pane_key(alg_widget host, alg_widget body, const char* key_utf8);` |
| `algui_dock_set_pane_visible` | `ALG_API int32_t ALG_CALL algui_dock_set_pane_visible(alg_widget host, alg_widget body, int32_t visible);` |
| `algui_dock_splitter_rect` | `ALG_API int32_t ALG_CALL algui_dock_splitter_rect(alg_widget host, alg_widget body, alg_rect* out);` |
| `algui_dock_tab_rect` | `ALG_API int32_t ALG_CALL algui_dock_tab_rect(alg_widget host, alg_widget body, alg_rect* out);` |

## `algui_edit.h`

### edit（32）

| 函数 | 原型 |
|---|---|
| `algui_edit_box_can_redo` | `ALG_API int32_t ALG_CALL algui_edit_box_can_redo(alg_widget widget);` |
| `algui_edit_box_can_undo` | `ALG_API int32_t ALG_CALL algui_edit_box_can_undo(alg_widget widget);` |
| `algui_edit_box_caret` | `ALG_API int32_t ALG_CALL algui_edit_box_caret(alg_widget widget);` |
| `algui_edit_box_caret_rect` | `ALG_API int32_t ALG_CALL algui_edit_box_caret_rect(alg_widget widget, alg_rect* out);` |
| `algui_edit_box_caret_visible` | `ALG_API int32_t ALG_CALL algui_edit_box_caret_visible(alg_widget widget);` |
| `algui_edit_box_clear_selection` | `ALG_API void ALG_CALL algui_edit_box_clear_selection(alg_widget widget);` |
| `algui_edit_box_copy` | `ALG_API int32_t ALG_CALL algui_edit_box_copy(alg_widget widget);` |
| `algui_edit_box_cut` | `ALG_API int32_t ALG_CALL algui_edit_box_cut(alg_widget widget);` |
| `algui_edit_box_delete` | `ALG_API int32_t ALG_CALL algui_edit_box_delete(alg_widget widget);` |
| `algui_edit_box_edit_count` | `ALG_API int32_t ALG_CALL algui_edit_box_edit_count(alg_widget widget);` |
| `algui_edit_box_empty_undo` | `ALG_API void ALG_CALL algui_edit_box_empty_undo(alg_widget widget);` |
| `algui_edit_box_focus` | `ALG_API void ALG_CALL algui_edit_box_focus(alg_widget widget);` |
| `algui_edit_box_length` | `ALG_API int32_t ALG_CALL algui_edit_box_length(alg_widget widget);` |
| `algui_edit_box_on_change` | `ALG_API void ALG_CALL algui_edit_box_on_change(alg_widget widget, alg_click_fn fn, void* user);` |
| `algui_edit_box_on_context_menu` | `ALG_API void ALG_CALL algui_edit_box_on_context_menu(alg_widget widget, algui_edit_box_context_menu_fn fn, void* user);` |
| `algui_edit_box_paste` | `ALG_API int32_t ALG_CALL algui_edit_box_paste(alg_widget widget);` |
| `algui_edit_box_preedit` | `ALG_API int32_t ALG_CALL algui_edit_box_preedit(alg_widget widget, char* out, int32_t capacity);` |
| `algui_edit_box_redo` | `ALG_API int32_t ALG_CALL algui_edit_box_redo(alg_widget widget);` |
| `algui_edit_box_select_all` | `ALG_API int32_t ALG_CALL algui_edit_box_select_all(alg_widget widget);` |
| `algui_edit_box_selection` | `ALG_API void ALG_CALL algui_edit_box_selection(alg_widget widget, int32_t* start, int32_t* end);` |
| `algui_edit_box_selection_start` | `ALG_API int32_t ALG_CALL algui_edit_box_selection_start(alg_widget widget);` |
| `algui_edit_box_selection_utf8` | `ALG_API int32_t ALG_CALL algui_edit_box_selection_utf8(alg_widget widget, int32_t* anchor, int32_t* caret);` |
| `algui_edit_box_set_caret` | `ALG_API void ALG_CALL algui_edit_box_set_caret(alg_widget widget, int32_t cluster_index);` |
| `algui_edit_box_set_max_length` | `ALG_API void ALG_CALL algui_edit_box_set_max_length(alg_widget widget, int32_t clusters);` |
| `algui_edit_box_set_multiline` | `ALG_API void ALG_CALL algui_edit_box_set_multiline(alg_widget widget, int32_t multiline);` |
| `algui_edit_box_set_password` | `ALG_API void ALG_CALL algui_edit_box_set_password(alg_widget widget, int32_t password);` |
| `algui_edit_box_set_placeholder` | `ALG_API void ALG_CALL algui_edit_box_set_placeholder(alg_widget widget, const char* text_utf8);` |
| `algui_edit_box_set_readonly` | `ALG_API void ALG_CALL algui_edit_box_set_readonly(alg_widget widget, int32_t readonly);` |
| `algui_edit_box_set_selection` | `ALG_API void ALG_CALL algui_edit_box_set_selection(alg_widget widget, int32_t start, int32_t end);` |
| `algui_edit_box_set_selection_utf8` | `ALG_API int32_t ALG_CALL algui_edit_box_set_selection_utf8(alg_widget widget, int32_t anchor, int32_t caret);` |
| `algui_edit_box_shake` | `ALG_API void ALG_CALL algui_edit_box_shake(alg_widget widget);` |
| `algui_edit_box_undo` | `ALG_API int32_t ALG_CALL algui_edit_box_undo(alg_widget widget);` |

## `algui_fields.h`

### calendar（13）

| 函数 | 原型 |
|---|---|
| `algui_calendar_cell_rect` | `ALG_API int32_t ALG_CALL algui_calendar_cell_rect(alg_widget widget, int32_t year, int32_t month, int32_t day, alg_rect* out_rect);` |
| `algui_calendar_date` | `ALG_API int32_t ALG_CALL algui_calendar_date(alg_widget widget, int32_t* year, int32_t* month, int32_t* day);` |
| `algui_calendar_format_text` | `ALG_API int32_t ALG_CALL algui_calendar_format_text(alg_widget widget, char* buf, int32_t cap);` |
| `algui_calendar_goto_today` | `ALG_API void ALG_CALL algui_calendar_goto_today(alg_widget widget); /* 视图 + 选中都到今天 */` |
| `algui_calendar_on_change` | `ALG_API void ALG_CALL algui_calendar_on_change(alg_widget widget, algui_calendar_change_fn fn, void* user);` |
| `algui_calendar_on_pick` | `ALG_API void ALG_CALL algui_calendar_on_pick(alg_widget widget, algui_calendar_pick_fn fn, void* user);` |
| `algui_calendar_set_cursor` | `ALG_API void ALG_CALL algui_calendar_set_cursor(alg_widget widget, int32_t year, int32_t month, int32_t day);` |
| `algui_calendar_set_date` | `ALG_API void ALG_CALL algui_calendar_set_date(alg_widget widget, int32_t year, int32_t month, int32_t day);` |
| `algui_calendar_set_format_text` | `ALG_API void ALG_CALL algui_calendar_set_format_text(alg_widget widget, const char* fmt_utf8);` |
| `algui_calendar_set_show_lunar` | `ALG_API void ALG_CALL algui_calendar_set_show_lunar(alg_widget widget, int32_t show);` |
| `algui_calendar_set_view` | `ALG_API void ALG_CALL algui_calendar_set_view(alg_widget widget, int32_t year, int32_t month);` |
| `algui_calendar_show_lunar` | `ALG_API int32_t ALG_CALL algui_calendar_show_lunar(alg_widget widget);` |
| `algui_calendar_view` | `ALG_API void ALG_CALL algui_calendar_view(alg_widget widget, int32_t* year, int32_t* month);` |

### date（21）

| 函数 | 原型 |
|---|---|
| `algui_date_add_days` | `ALG_API int32_t ALG_CALL algui_date_add_days(int32_t year, int32_t month, int32_t day, int32_t n, int32_t* out_year, int32_t* out_month, int32_t* out_day);` |
| `algui_date_add_months` | `ALG_API int32_t ALG_CALL algui_date_add_months(int32_t year, int32_t month, int32_t day, int32_t n, int32_t* out_year, int32_t* out_month, int32_t* out_day);` |
| `algui_date_box_date` | `ALG_API int32_t ALG_CALL algui_date_box_date(alg_widget widget, int32_t* year, int32_t* month, int32_t* day);` |
| `algui_date_box_format` | `ALG_API int32_t ALG_CALL algui_date_box_format(alg_widget widget);` |
| `algui_date_box_format_text` | `ALG_API int32_t ALG_CALL algui_date_box_format_text(alg_widget widget, char* buf, int32_t cap);` |
| `algui_date_box_is_open` | `ALG_API int32_t ALG_CALL algui_date_box_is_open(alg_widget widget);` |
| `algui_date_box_on_change` | `ALG_API void ALG_CALL algui_date_box_on_change(alg_widget widget, algui_date_box_change_fn fn, void* user);` |
| `algui_date_box_popup` | `ALG_API alg_widget ALG_CALL algui_date_box_popup(alg_widget widget);` |
| `algui_date_box_set_date` | `ALG_API void ALG_CALL algui_date_box_set_date(alg_widget widget, int32_t year, int32_t month, int32_t day);` |
| `algui_date_box_set_format` | `ALG_API void ALG_CALL algui_date_box_set_format(alg_widget widget, int32_t format);` |
| `algui_date_box_set_format_text` | `ALG_API void ALG_CALL algui_date_box_set_format_text(alg_widget widget, const char* fmt_utf8);` |
| `algui_date_box_set_open` | `ALG_API void ALG_CALL algui_date_box_set_open(alg_widget widget, int32_t open);` |
| `algui_date_box_set_show_lunar` | `ALG_API void ALG_CALL algui_date_box_set_show_lunar(alg_widget widget, int32_t show);` |
| `algui_date_box_show_lunar` | `ALG_API int32_t ALG_CALL algui_date_box_show_lunar(alg_widget widget);` |
| `algui_date_box_text` | `ALG_API int32_t ALG_CALL algui_date_box_text(alg_widget widget, char* buf, int32_t cap);` |
| `algui_date_days_in_month` | `ALG_API int32_t ALG_CALL algui_date_days_in_month(int32_t year, int32_t month); /* 0 = 非法 */` |
| `algui_date_format_lunar` | `ALG_API int32_t ALG_CALL algui_date_format_lunar(int32_t year, int32_t month, int32_t day, const char* fmt_utf8, char* buf, int32_t cap);` |
| `algui_date_is_leap` | `ALG_API int32_t ALG_CALL algui_date_is_leap(int32_t year);` |
| `algui_date_to_lunar` | `ALG_API int32_t ALG_CALL algui_date_to_lunar(int32_t year, int32_t month, int32_t day, alg_lunar_date* out);` |
| `algui_date_today` | `ALG_API int32_t ALG_CALL algui_date_today(int32_t* year, int32_t* month, int32_t* day);` |
| `algui_date_weekday` | `ALG_API int32_t ALG_CALL algui_date_weekday(int32_t year, int32_t month, int32_t day); /* 0 = 非法 */` |

### hotkey（13）

| 函数 | 原型 |
|---|---|
| `algui_hotkey_box_clear` | `ALG_API void ALG_CALL algui_hotkey_box_clear(alg_widget widget);` |
| `algui_hotkey_box_create` | `ALG_API alg_widget ALG_CALL algui_hotkey_box_create(alg_widget parent, const alg_rect* rect);` |
| `algui_hotkey_box_default_mods` | `ALG_API int32_t ALG_CALL algui_hotkey_box_default_mods(alg_widget widget);` |
| `algui_hotkey_box_hotkey` | `ALG_API int32_t ALG_CALL algui_hotkey_box_hotkey(alg_widget widget);` |
| `algui_hotkey_box_invalid_mods` | `ALG_API int32_t ALG_CALL algui_hotkey_box_invalid_mods(alg_widget widget);` |
| `algui_hotkey_box_is_set` | `ALG_API int32_t ALG_CALL algui_hotkey_box_is_set(alg_widget widget);` |
| `algui_hotkey_box_key_code` | `ALG_API int32_t ALG_CALL algui_hotkey_box_key_code(alg_widget widget);` |
| `algui_hotkey_box_key_name` | `ALG_API int32_t ALG_CALL algui_hotkey_box_key_name(int32_t key_code, char* buf, int32_t cap);` |
| `algui_hotkey_box_mods` | `ALG_API int32_t ALG_CALL algui_hotkey_box_mods(alg_widget widget);` |
| `algui_hotkey_box_on_change` | `ALG_API void ALG_CALL algui_hotkey_box_on_change(alg_widget widget, algui_hotkey_box_change_fn fn, void* user);` |
| `algui_hotkey_box_set` | `ALG_API void ALG_CALL algui_hotkey_box_set(alg_widget widget, int32_t mods, int32_t key_code);` |
| `algui_hotkey_box_set_rules` | `ALG_API void ALG_CALL algui_hotkey_box_set_rules(alg_widget widget, int32_t invalid_mods, int32_t default_mods);` |
| `algui_hotkey_box_text` | `ALG_API int32_t ALG_CALL algui_hotkey_box_text(alg_widget widget, char* buf, int32_t cap);` |

### ip（16）

| 函数 | 原型 |
|---|---|
| `algui_ip_address_clear` | `ALG_API void ALG_CALL algui_ip_address_clear(alg_widget widget);` |
| `algui_ip_address_create` | `ALG_API alg_widget ALG_CALL algui_ip_address_create(alg_widget parent, const alg_rect* rect);` |
| `algui_ip_address_dot_rect` | `ALG_API int32_t ALG_CALL algui_ip_address_dot_rect(alg_widget widget, int32_t index, alg_rect* out_rect);` |
| `algui_ip_address_field` | `ALG_API int32_t ALG_CALL algui_ip_address_field(alg_widget widget, int32_t index);` |
| `algui_ip_address_field_high` | `ALG_API int32_t ALG_CALL algui_ip_address_field_high(alg_widget widget, int32_t index);` |
| `algui_ip_address_field_low` | `ALG_API int32_t ALG_CALL algui_ip_address_field_low(alg_widget widget, int32_t index);` |
| `algui_ip_address_field_rect` | `ALG_API int32_t ALG_CALL algui_ip_address_field_rect(alg_widget widget, int32_t index, alg_rect* out_rect);` |
| `algui_ip_address_field_widget` | `ALG_API alg_widget ALG_CALL algui_ip_address_field_widget(alg_widget widget, int32_t index);` |
| `algui_ip_address_focus_field` | `ALG_API int32_t ALG_CALL algui_ip_address_focus_field(alg_widget widget);` |
| `algui_ip_address_get` | `ALG_API int32_t ALG_CALL algui_ip_address_get(alg_widget widget, int32_t* out4);` |
| `algui_ip_address_is_blank` | `ALG_API int32_t ALG_CALL algui_ip_address_is_blank(alg_widget widget);` |
| `algui_ip_address_on_change` | `ALG_API void ALG_CALL algui_ip_address_on_change(alg_widget widget, algui_ip_address_change_fn fn, void* user);` |
| `algui_ip_address_set` | `ALG_API void ALG_CALL algui_ip_address_set(alg_widget widget, const int32_t* in4);` |
| `algui_ip_address_set_field` | `ALG_API void ALG_CALL algui_ip_address_set_field(alg_widget widget, int32_t index, int32_t value);` |
| `algui_ip_address_set_field_range` | `ALG_API void ALG_CALL algui_ip_address_set_field_range(alg_widget widget, int32_t index, int32_t low, int32_t high);` |
| `algui_ip_address_set_focus_field` | `ALG_API int32_t ALG_CALL algui_ip_address_set_focus_field(alg_widget widget, int32_t index);` |

### lunar（4）

| 函数 | 原型 |
|---|---|
| `algui_lunar_leap_month` | `ALG_API int32_t ALG_CALL algui_lunar_leap_month(int32_t lunar_year);` |
| `algui_lunar_month_days` | `ALG_API int32_t ALG_CALL algui_lunar_month_days(int32_t lunar_year, int32_t lunar_month, int32_t is_leap);` |
| `algui_lunar_to_date` | `ALG_API int32_t ALG_CALL algui_lunar_to_date(int32_t lunar_year, int32_t lunar_month, int32_t lunar_day, int32_t is_leap, int32_t* out_year, int32_t* out_month, int32_t* out_day);` |
| `algui_lunar_year_days` | `ALG_API int32_t ALG_CALL algui_lunar_year_days(int32_t lunar_year);` |

### number（14）

| 函数 | 原型 |
|---|---|
| `algui_number_box_arrow_rect` | `ALG_API int32_t ALG_CALL algui_number_box_arrow_rect(alg_widget widget, int32_t which, alg_rect* out_rect);` |
| `algui_number_box_create` | `ALG_API alg_widget ALG_CALL algui_number_box_create(alg_widget parent, const alg_rect* rect);` |
| `algui_number_box_edit` | `ALG_API alg_widget ALG_CALL algui_number_box_edit(alg_widget widget);` |
| `algui_number_box_get` | `ALG_API int32_t ALG_CALL algui_number_box_get(alg_widget widget);` |
| `algui_number_box_max` | `ALG_API int32_t ALG_CALL algui_number_box_max(alg_widget widget);` |
| `algui_number_box_min` | `ALG_API int32_t ALG_CALL algui_number_box_min(alg_widget widget);` |
| `algui_number_box_on_change` | `ALG_API void ALG_CALL algui_number_box_on_change(alg_widget widget, algui_number_box_change_fn fn, void* user);` |
| `algui_number_box_on_delta` | `ALG_API void ALG_CALL algui_number_box_on_delta(alg_widget widget, algui_number_box_delta_fn fn, void* user);` |
| `algui_number_box_set` | `ALG_API void ALG_CALL algui_number_box_set(alg_widget widget, int32_t value);` |
| `algui_number_box_set_range` | `ALG_API void ALG_CALL algui_number_box_set_range(alg_widget widget, int32_t min_value, int32_t max_value);` |
| `algui_number_box_set_step` | `ALG_API void ALG_CALL algui_number_box_set_step(alg_widget widget, int32_t step);` |
| `algui_number_box_set_wrap` | `ALG_API void ALG_CALL algui_number_box_set_wrap(alg_widget widget, int32_t wrap);` |
| `algui_number_box_step` | `ALG_API int32_t ALG_CALL algui_number_box_step(alg_widget widget);` |
| `algui_number_box_wrap` | `ALG_API int32_t ALG_CALL algui_number_box_wrap(alg_widget widget);` |

## `algui_host_api.h`

### host（1）

| 函数 | 原型 |
|---|---|
| `alg_host_api_get` | `ALG_API const alg_host_api* ALG_CALL alg_host_api_get(void);` |

## `algui_layout.h`

### accordion（18）

| 函数 | 原型 |
|---|---|
| `algui_accordion_add_group` | `ALG_API int32_t ALG_CALL algui_accordion_add_group(alg_widget widget, const char* title_utf8, alg_widget content);` |
| `algui_accordion_clear` | `ALG_API void ALG_CALL algui_accordion_clear(alg_widget widget);` |
| `algui_accordion_collapse_all` | `ALG_API void ALG_CALL algui_accordion_collapse_all(alg_widget widget);` |
| `algui_accordion_content_rect` | `ALG_API int32_t ALG_CALL algui_accordion_content_rect(alg_widget widget, int32_t index, alg_rect* out_rect);` |
| `algui_accordion_create` | `ALG_API alg_widget ALG_CALL algui_accordion_create(alg_widget parent, const alg_rect* rect);` |
| `algui_accordion_expand_all` | `ALG_API void ALG_CALL algui_accordion_expand_all(alg_widget widget);` |
| `algui_accordion_group_count` | `ALG_API int32_t ALG_CALL algui_accordion_group_count(alg_widget widget);` |
| `algui_accordion_group_rect` | `ALG_API int32_t ALG_CALL algui_accordion_group_rect(alg_widget widget, int32_t index, alg_rect* out_rect);` |
| `algui_accordion_header_rect` | `ALG_API int32_t ALG_CALL algui_accordion_header_rect(alg_widget widget, int32_t index, alg_rect* out_rect);` |
| `algui_accordion_hit` | `ALG_API int32_t ALG_CALL algui_accordion_hit(alg_widget widget, float x, float y);` |
| `algui_accordion_is_expanded` | `ALG_API int32_t ALG_CALL algui_accordion_is_expanded(alg_widget widget, int32_t index);` |
| `algui_accordion_on_change` | `ALG_API void ALG_CALL algui_accordion_on_change(alg_widget widget, algui_accordion_fn fn, void* user);` |
| `algui_accordion_remove_group` | `ALG_API int32_t ALG_CALL algui_accordion_remove_group(alg_widget widget, int32_t index);` |
| `algui_accordion_selected` | `ALG_API int32_t ALG_CALL algui_accordion_selected(alg_widget widget);` |
| `algui_accordion_set_expanded` | `ALG_API int32_t ALG_CALL algui_accordion_set_expanded(alg_widget widget, int32_t index, int32_t expanded);` |
| `algui_accordion_set_selected` | `ALG_API int32_t ALG_CALL algui_accordion_set_selected(alg_widget widget, int32_t index);` |
| `algui_accordion_set_title` | `ALG_API int32_t ALG_CALL algui_accordion_set_title(alg_widget widget, int32_t index, const char* title_utf8);` |
| `algui_accordion_title` | `ALG_API const char* ALG_CALL algui_accordion_title(alg_widget widget, int32_t index);` |

### layout（1）

| 函数 | 原型 |
|---|---|
| `algui_layout_apply` | `ALG_API void ALG_CALL algui_layout_apply(alg_widget widget);` |

### roll（47）

| 函数 | 原型 |
|---|---|
| `algui_roll_menu_add_group` | `ALG_API int32_t ALG_CALL algui_roll_menu_add_group(alg_widget widget, const char* title_utf8, int32_t expanded);` |
| `algui_roll_menu_add_item` | `ALG_API int32_t ALG_CALL algui_roll_menu_add_item(alg_widget widget, int32_t group_id, const char* title_utf8);` |
| `algui_roll_menu_clear` | `ALG_API void ALG_CALL algui_roll_menu_clear(alg_widget widget);` |
| `algui_roll_menu_clear_selection` | `ALG_API void ALG_CALL algui_roll_menu_clear_selection(alg_widget widget);` |
| `algui_roll_menu_collapse_all` | `ALG_API void ALG_CALL algui_roll_menu_collapse_all(alg_widget widget);` |
| `algui_roll_menu_content_height` | `ALG_API float ALG_CALL algui_roll_menu_content_height(alg_widget widget);` |
| `algui_roll_menu_create` | `ALG_API alg_widget ALG_CALL algui_roll_menu_create(alg_widget parent, const alg_rect* rect);` |
| `algui_roll_menu_expand_all` | `ALG_API void ALG_CALL algui_roll_menu_expand_all(alg_widget widget);` |
| `algui_roll_menu_focus_row` | `ALG_API int32_t ALG_CALL algui_roll_menu_focus_row(alg_widget widget, int32_t* out_is_group, int32_t* out_group_id, int32_t* out_item_id);` |
| `algui_roll_menu_get_selection` | `ALG_API int32_t ALG_CALL algui_roll_menu_get_selection(alg_widget widget, int32_t* out_group_id, int32_t* out_item_id);` |
| `algui_roll_menu_group_body_rect` | `ALG_API int32_t ALG_CALL algui_roll_menu_group_body_rect(alg_widget widget, int32_t group_id, alg_rect* out_rect);` |
| `algui_roll_menu_group_count` | `ALG_API int32_t ALG_CALL algui_roll_menu_group_count(alg_widget widget);` |
| `algui_roll_menu_group_header_rect` | `ALG_API int32_t ALG_CALL algui_roll_menu_group_header_rect(alg_widget widget, int32_t group_id, alg_rect* out_rect);` |
| `algui_roll_menu_group_id_at` | `ALG_API int32_t ALG_CALL algui_roll_menu_group_id_at(alg_widget widget, int32_t index);` |
| `algui_roll_menu_group_index_of` | `ALG_API int32_t ALG_CALL algui_roll_menu_group_index_of(alg_widget widget, int32_t group_id);` |
| `algui_roll_menu_group_title` | `ALG_API const char* ALG_CALL algui_roll_menu_group_title(alg_widget widget, int32_t group_id);` |
| `algui_roll_menu_insert_group` | `ALG_API int32_t ALG_CALL algui_roll_menu_insert_group(alg_widget widget, int32_t index, const char* title_utf8, int32_t expanded);` |
| `algui_roll_menu_insert_item` | `ALG_API int32_t ALG_CALL algui_roll_menu_insert_item(alg_widget widget, int32_t group_id, int32_t index, const char* title_utf8);` |
| `algui_roll_menu_is_group_expanded` | `ALG_API int32_t ALG_CALL algui_roll_menu_is_group_expanded(alg_widget widget, int32_t group_id);` |
| `algui_roll_menu_item_badge` | `ALG_API const char* ALG_CALL algui_roll_menu_item_badge(alg_widget widget, int32_t item_id);` |
| `algui_roll_menu_item_count` | `ALG_API int32_t ALG_CALL algui_roll_menu_item_count(alg_widget widget, int32_t group_id);` |
| `algui_roll_menu_item_group` | `ALG_API int32_t ALG_CALL algui_roll_menu_item_group(alg_widget widget, int32_t item_id);` |
| `algui_roll_menu_item_id_at` | `ALG_API int32_t ALG_CALL algui_roll_menu_item_id_at(alg_widget widget, int32_t group_id, int32_t index);` |
| `algui_roll_menu_item_index_of` | `ALG_API int32_t ALG_CALL algui_roll_menu_item_index_of(alg_widget widget, int32_t group_id, int32_t item_id);` |
| `algui_roll_menu_item_rect` | `ALG_API int32_t ALG_CALL algui_roll_menu_item_rect(alg_widget widget, int32_t item_id, alg_rect* out_rect);` |
| `algui_roll_menu_item_title` | `ALG_API const char* ALG_CALL algui_roll_menu_item_title(alg_widget widget, int32_t item_id);` |
| `algui_roll_menu_layout_mode` | `ALG_API int32_t ALG_CALL algui_roll_menu_layout_mode(alg_widget widget);` |
| `algui_roll_menu_max_scroll` | `ALG_API float ALG_CALL algui_roll_menu_max_scroll(alg_widget widget);` |
| `algui_roll_menu_on_group_change` | `ALG_API void ALG_CALL algui_roll_menu_on_group_change(alg_widget widget, algui_roll_group_fn fn, void* user);` |
| `algui_roll_menu_on_item_click` | `ALG_API void ALG_CALL algui_roll_menu_on_item_click(alg_widget widget, algui_roll_item_fn fn, void* user);` |
| `algui_roll_menu_on_item_select` | `ALG_API void ALG_CALL algui_roll_menu_on_item_select(alg_widget widget, algui_roll_item_fn fn, void* user);` |
| `algui_roll_menu_remove_group` | `ALG_API int32_t ALG_CALL algui_roll_menu_remove_group(alg_widget widget, int32_t group_id);` |
| `algui_roll_menu_remove_item` | `ALG_API int32_t ALG_CALL algui_roll_menu_remove_item(alg_widget widget, int32_t group_id, int32_t item_id);` |
| `algui_roll_menu_scroll` | `ALG_API float ALG_CALL algui_roll_menu_scroll(alg_widget widget);` |
| `algui_roll_menu_scroll_to_item` | `ALG_API int32_t ALG_CALL algui_roll_menu_scroll_to_item(alg_widget widget, int32_t item_id);` |
| `algui_roll_menu_select_item` | `ALG_API int32_t ALG_CALL algui_roll_menu_select_item(alg_widget widget, int32_t group_id, int32_t item_id);` |
| `algui_roll_menu_selected_group` | `ALG_API int32_t ALG_CALL algui_roll_menu_selected_group(alg_widget widget);` |
| `algui_roll_menu_selected_item` | `ALG_API int32_t ALG_CALL algui_roll_menu_selected_item(alg_widget widget);` |
| `algui_roll_menu_set_group_expanded` | `ALG_API int32_t ALG_CALL algui_roll_menu_set_group_expanded(alg_widget widget, int32_t group_id, int32_t expanded);` |
| `algui_roll_menu_set_group_title` | `ALG_API int32_t ALG_CALL algui_roll_menu_set_group_title(alg_widget widget, int32_t group_id, const char* title_utf8);` |
| `algui_roll_menu_set_item_badge` | `ALG_API int32_t ALG_CALL algui_roll_menu_set_item_badge(alg_widget widget, int32_t item_id, const char* badge_utf8);` |
| `algui_roll_menu_set_item_icon` | `ALG_API int32_t ALG_CALL algui_roll_menu_set_item_icon(alg_widget widget, int32_t item_id, alg_image icon);` |
| `algui_roll_menu_set_item_title` | `ALG_API int32_t ALG_CALL algui_roll_menu_set_item_title(alg_widget widget, int32_t item_id, const char* title_utf8);` |
| `algui_roll_menu_set_layout_mode` | `ALG_API void ALG_CALL algui_roll_menu_set_layout_mode(alg_widget widget, int32_t mode);` |
| `algui_roll_menu_set_scroll` | `ALG_API void ALG_CALL algui_roll_menu_set_scroll(alg_widget widget, float offset);` |
| `algui_roll_menu_set_single_expand` | `ALG_API void ALG_CALL algui_roll_menu_set_single_expand(alg_widget widget, int32_t single);` |
| `algui_roll_menu_single_expand` | `ALG_API int32_t ALG_CALL algui_roll_menu_single_expand(alg_widget widget);` |

### splitter（16）

| 函数 | 原型 |
|---|---|
| `algui_splitter_add` | `ALG_API int32_t ALG_CALL algui_splitter_add(alg_widget widget, alg_widget pane);` |
| `algui_splitter_count` | `ALG_API int32_t ALG_CALL algui_splitter_count(alg_widget widget);` |
| `algui_splitter_create` | `ALG_API alg_widget ALG_CALL algui_splitter_create(alg_widget parent, const alg_rect* rect);` |
| `algui_splitter_get_sizes` | `ALG_API int32_t ALG_CALL algui_splitter_get_sizes(alg_widget widget, float* out, int32_t cap);` |
| `algui_splitter_handle_locked` | `ALG_API int32_t ALG_CALL algui_splitter_handle_locked(alg_widget widget, int32_t handle);` |
| `algui_splitter_handle_pos` | `ALG_API float ALG_CALL algui_splitter_handle_pos(alg_widget widget, int32_t handle);` |
| `algui_splitter_handle_rect` | `ALG_API int32_t ALG_CALL algui_splitter_handle_rect(alg_widget widget, int32_t handle, alg_rect* out_rect);` |
| `algui_splitter_orientation` | `ALG_API int32_t ALG_CALL algui_splitter_orientation(alg_widget widget);` |
| `algui_splitter_pane` | `ALG_API alg_widget ALG_CALL algui_splitter_pane(alg_widget widget, int32_t index);` |
| `algui_splitter_set_handle_locked` | `ALG_API int32_t ALG_CALL algui_splitter_set_handle_locked(alg_widget widget, int32_t handle, int32_t locked);` |
| `algui_splitter_set_handle_pos` | `ALG_API int32_t ALG_CALL algui_splitter_set_handle_pos(alg_widget widget, int32_t handle, float px);` |
| `algui_splitter_set_max` | `ALG_API int32_t ALG_CALL algui_splitter_set_max(alg_widget widget, int32_t index, float px);` |
| `algui_splitter_set_min` | `ALG_API int32_t ALG_CALL algui_splitter_set_min(alg_widget widget, int32_t index, float px);` |
| `algui_splitter_set_orientation` | `ALG_API int32_t ALG_CALL algui_splitter_set_orientation(alg_widget widget, int32_t orientation);` |
| `algui_splitter_set_sizes` | `ALG_API int32_t ALG_CALL algui_splitter_set_sizes(alg_widget widget, const float* sizes, int32_t count);` |
| `algui_splitter_set_stretch` | `ALG_API int32_t ALG_CALL algui_splitter_set_stretch(alg_widget widget, int32_t index, float factor);` |

## `algui_list_view.h`

### list（73）

| 函数 | 原型 |
|---|---|
| `algui_list_view_add_group` | `ALG_API int32_t ALG_CALL algui_list_view_add_group(alg_widget widget, const char* title_utf8);` |
| `algui_list_view_add_row` | `ALG_API int32_t ALG_CALL algui_list_view_add_row(alg_widget widget, const char* const* cells, int32_t count);` |
| `algui_list_view_cell_at` | `ALG_API int32_t ALG_CALL algui_list_view_cell_at(alg_widget widget, float x, float y, int32_t* out_display, int32_t* out_column);` |
| `algui_list_view_cell_mode` | `ALG_API int32_t ALG_CALL algui_list_view_cell_mode(alg_widget widget);` |
| `algui_list_view_cell_rect` | `ALG_API int32_t ALG_CALL algui_list_view_cell_rect(alg_widget widget, int32_t display, int32_t column, alg_rect* out_rect);` |
| `algui_list_view_checkboxes` | `ALG_API int32_t ALG_CALL algui_list_view_checkboxes(alg_widget widget);` |
| `algui_list_view_clear_rows` | `ALG_API void ALG_CALL algui_list_view_clear_rows(alg_widget widget);` |
| `algui_list_view_clear_selection` | `ALG_API void ALG_CALL algui_list_view_clear_selection(alg_widget widget);` |
| `algui_list_view_column_choice_count` | `ALG_API int32_t ALG_CALL algui_list_view_column_choice_count(alg_widget widget, int32_t column);` |
| `algui_list_view_column_editor` | `ALG_API int32_t ALG_CALL algui_list_view_column_editor(alg_widget widget, int32_t column);` |
| `algui_list_view_column_rect` | `ALG_API int32_t ALG_CALL algui_list_view_column_rect(alg_widget widget, int32_t column, alg_rect* out_rect);` |
| `algui_list_view_column_width` | `ALG_API float ALG_CALL algui_list_view_column_width(alg_widget widget, int32_t column);` |
| `algui_list_view_edit_active` | `ALG_API int32_t ALG_CALL algui_list_view_edit_active(alg_widget widget);` |
| `algui_list_view_edit_cell` | `ALG_API int32_t ALG_CALL algui_list_view_edit_cell(alg_widget widget, int32_t display, int32_t column);` |
| `algui_list_view_editing_widget` | `ALG_API alg_widget ALG_CALL algui_list_view_editing_widget(alg_widget widget);` |
| `algui_list_view_group_count` | `ALG_API int32_t ALG_CALL algui_list_view_group_count(alg_widget widget);` |
| `algui_list_view_is_group_expanded` | `ALG_API int32_t ALG_CALL algui_list_view_is_group_expanded(alg_widget widget, int32_t group);` |
| `algui_list_view_is_selected` | `ALG_API int32_t ALG_CALL algui_list_view_is_selected(alg_widget widget, int32_t id);` |
| `algui_list_view_lead_is_group` | `ALG_API int32_t ALG_CALL algui_list_view_lead_is_group(alg_widget widget);` |
| `algui_list_view_model_row` | `ALG_API int32_t ALG_CALL algui_list_view_model_row(alg_widget widget, int32_t display);` |
| `algui_list_view_notify` | `ALG_API void ALG_CALL algui_list_view_notify(alg_widget widget, int32_t first, int32_t count);` |
| `algui_list_view_on_activate` | `ALG_API void ALG_CALL algui_list_view_on_activate(alg_widget widget, algui_list_select_fn fn, void* user);` |
| `algui_list_view_on_cell_edit` | `ALG_API void ALG_CALL algui_list_view_on_cell_edit(alg_widget widget, algui_list_edit_fn fn, void* user);` |
| `algui_list_view_on_cell_select` | `ALG_API void ALG_CALL algui_list_view_on_cell_select(alg_widget widget, algui_list_view_cell_select_fn fn, void* user);` |
| `algui_list_view_on_context_menu` | `ALG_API void ALG_CALL algui_list_view_on_context_menu(alg_widget widget, algui_list_view_context_menu_fn fn, void* user);` |
| `algui_list_view_on_draw_cell` | `ALG_API void ALG_CALL algui_list_view_on_draw_cell(alg_widget widget, algui_list_draw_cell_fn fn, void* user);` |
| `algui_list_view_on_draw_row` | `ALG_API void ALG_CALL algui_list_view_on_draw_row(alg_widget widget, algui_list_draw_row_fn fn, void* user);` |
| `algui_list_view_on_select` | `ALG_API void ALG_CALL algui_list_view_on_select(alg_widget widget, algui_list_select_fn fn, void* user);` |
| `algui_list_view_resize_hint` | `ALG_API int32_t ALG_CALL algui_list_view_resize_hint(alg_widget widget, float* out_x);` |
| `algui_list_view_row_checked` | `ALG_API int32_t ALG_CALL algui_list_view_row_checked(alg_widget widget, int32_t row);` |
| `algui_list_view_row_count` | `ALG_API int32_t ALG_CALL algui_list_view_row_count(alg_widget widget);` |
| `algui_list_view_row_data` | `ALG_API void* ALG_CALL algui_list_view_row_data(alg_widget widget, int32_t model_row);` |
| `algui_list_view_row_indent` | `ALG_API float ALG_CALL algui_list_view_row_indent(alg_widget widget, int32_t display);` |
| `algui_list_view_row_rect` | `ALG_API int32_t ALG_CALL algui_list_view_row_rect(alg_widget widget, int32_t display, alg_rect* out_rect);` |
| `algui_list_view_scroll` | `ALG_API float ALG_CALL algui_list_view_scroll(alg_widget widget);` |
| `algui_list_view_scroll_to_column` | `ALG_API int32_t ALG_CALL algui_list_view_scroll_to_column(alg_widget widget, int32_t column);` |
| `algui_list_view_scroll_to_row` | `ALG_API void ALG_CALL algui_list_view_scroll_to_row(alg_widget widget, int32_t index);` |
| `algui_list_view_scroll_x` | `ALG_API float ALG_CALL algui_list_view_scroll_x(alg_widget widget);` |
| `algui_list_view_select_all` | `ALG_API void ALG_CALL algui_list_view_select_all(alg_widget widget);` |
| `algui_list_view_select_cell` | `ALG_API int32_t ALG_CALL algui_list_view_select_cell(alg_widget widget, int32_t display, int32_t column);` |
| `algui_list_view_selected` | `ALG_API int32_t ALG_CALL algui_list_view_selected(alg_widget widget);` |
| `algui_list_view_selected_at` | `ALG_API int32_t ALG_CALL algui_list_view_selected_at(alg_widget widget, int32_t nth);` |
| `algui_list_view_selected_cell` | `ALG_API int32_t ALG_CALL algui_list_view_selected_cell(alg_widget widget, int32_t* out_display, int32_t* out_column);` |
| `algui_list_view_selected_count` | `ALG_API int32_t ALG_CALL algui_list_view_selected_count(alg_widget widget);` |
| `algui_list_view_selection_anchor` | `ALG_API int32_t ALG_CALL algui_list_view_selection_anchor(alg_widget widget);` |
| `algui_list_view_selection_mode` | `ALG_API int32_t ALG_CALL algui_list_view_selection_mode(alg_widget widget);` |
| `algui_list_view_set_cell_color` | `ALG_API void ALG_CALL algui_list_view_set_cell_color(alg_widget widget, int32_t row, int32_t column, alg_color color);` |
| `algui_list_view_set_cell_mode` | `ALG_API void ALG_CALL algui_list_view_set_cell_mode(alg_widget widget, int32_t on);` |
| `algui_list_view_set_cell_text` | `ALG_API void ALG_CALL algui_list_view_set_cell_text(alg_widget widget, int32_t row, int32_t column, const char* text_utf8);` |
| `algui_list_view_set_checkboxes` | `ALG_API void ALG_CALL algui_list_view_set_checkboxes(alg_widget widget, int32_t enable);` |
| `algui_list_view_set_column_align` | `ALG_API void ALG_CALL algui_list_view_set_column_align(alg_widget widget, int32_t column, int32_t align);` |
| `algui_list_view_set_column_choices` | `ALG_API void ALG_CALL algui_list_view_set_column_choices(alg_widget widget, int32_t column, const char* const* items, int32_t count);` |
| `algui_list_view_set_column_defs` | `ALG_API void ALG_CALL algui_list_view_set_column_defs(alg_widget widget, const alg_list_column* columns, int32_t count);` |
| `algui_list_view_set_column_editor` | `ALG_API void ALG_CALL algui_list_view_set_column_editor(alg_widget widget, int32_t column, int32_t kind);` |
| `algui_list_view_set_columns` | `ALG_API void ALG_CALL algui_list_view_set_columns(alg_widget widget, const float* widths, const char* const* titles, int32_t count);` |
| `algui_list_view_set_group_expanded` | `ALG_API void ALG_CALL algui_list_view_set_group_expanded(alg_widget widget, int32_t group, int32_t on);` |
| `algui_list_view_set_group_header_full_toggle` | `ALG_API void ALG_CALL algui_list_view_set_group_header_full_toggle(alg_widget widget, int32_t enable);` |
| `algui_list_view_set_model` | `ALG_API void ALG_CALL algui_list_view_set_model(alg_widget widget, const alg_item_model* model);` |
| `algui_list_view_set_row_checked` | `ALG_API void ALG_CALL algui_list_view_set_row_checked(alg_widget widget, int32_t row, int32_t checked);` |
| `algui_list_view_set_row_depth` | `ALG_API void ALG_CALL algui_list_view_set_row_depth(alg_widget widget, int32_t id, int32_t depth);` |
| `algui_list_view_set_row_group` | `ALG_API void ALG_CALL algui_list_view_set_row_group(alg_widget widget, int32_t id, int32_t group);` |
| `algui_list_view_set_row_icon` | `ALG_API void ALG_CALL algui_list_view_set_row_icon(alg_widget widget, int32_t row, alg_image icon);` |
| `algui_list_view_set_scroll` | `ALG_API void ALG_CALL algui_list_view_set_scroll(alg_widget widget, float offset);` |
| `algui_list_view_set_scroll_x` | `ALG_API void ALG_CALL algui_list_view_set_scroll_x(alg_widget widget, float offset);` |
| `algui_list_view_set_selected` | `ALG_API void ALG_CALL algui_list_view_set_selected(alg_widget widget, int32_t index);` |
| `algui_list_view_set_selection_mode` | `ALG_API void ALG_CALL algui_list_view_set_selection_mode(alg_widget widget, int32_t mode);` |
| `algui_list_view_set_sort` | `ALG_API void ALG_CALL algui_list_view_set_sort(alg_widget widget, int32_t col, int32_t ascending);` |
| `algui_list_view_set_view_mode` | `ALG_API void ALG_CALL algui_list_view_set_view_mode(alg_widget widget, int32_t mode);` |
| `algui_list_view_sort_ascending` | `ALG_API int32_t ALG_CALL algui_list_view_sort_ascending(alg_widget widget);` |
| `algui_list_view_sort_column` | `ALG_API int32_t ALG_CALL algui_list_view_sort_column(alg_widget widget); /* -1 = 未排序 */` |
| `algui_list_view_toggle_selected` | `ALG_API void ALG_CALL algui_list_view_toggle_selected(alg_widget widget, int32_t id);` |
| `algui_list_view_view_mode` | `ALG_API int32_t ALG_CALL algui_list_view_view_mode(alg_widget widget);` |
| `algui_list_view_visible_count` | `ALG_API int32_t ALG_CALL algui_list_view_visible_count(alg_widget widget);` |

## `algui_mdi.h`

### mdi（11）

| 函数 | 原型 |
|---|---|
| `algui_mdi_activate` | `ALG_API void ALG_CALL algui_mdi_activate(alg_widget child);` |
| `algui_mdi_active` | `ALG_API alg_widget ALG_CALL algui_mdi_active(alg_widget workspace);` |
| `algui_mdi_add_child` | `ALG_API alg_widget ALG_CALL algui_mdi_add_child(alg_widget workspace, const char* title_utf8, const alg_rect* normal_rect);` |
| `algui_mdi_close` | `ALG_API void ALG_CALL algui_mdi_close(alg_widget child);` |
| `algui_mdi_content` | `ALG_API alg_widget ALG_CALL algui_mdi_content(alg_widget child);` |
| `algui_mdi_create` | `ALG_API alg_widget ALG_CALL algui_mdi_create(alg_widget parent, const alg_rect* rect);` |
| `algui_mdi_deploy_native_client` | `ALG_API alg_widget ALG_CALL algui_mdi_deploy_native_client(alg_widget child);` |
| `algui_mdi_is_maximized` | `ALG_API int32_t ALG_CALL algui_mdi_is_maximized(alg_widget child);` |
| `algui_mdi_native_client_handle` | `ALG_API alg_native_handle ALG_CALL algui_mdi_native_client_handle(alg_widget child);` |
| `algui_mdi_native_host` | `ALG_API alg_widget ALG_CALL algui_mdi_native_host(alg_widget child);` |
| `algui_mdi_set_maximized` | `ALG_API void ALG_CALL algui_mdi_set_maximized(alg_widget child, int32_t maximized);` |

## `algui_navigation.h`

### page（5）

| 函数 | 原型 |
|---|---|
| `algui_page_host_add` | `ALG_API alg_widget ALG_CALL algui_page_host_add(alg_widget host);` |
| `algui_page_host_on_back` | `ALG_API void ALG_CALL algui_page_host_on_back(alg_widget host, int swipe_enabled, alg_click_fn callback, void* user);` |
| `algui_page_host_on_shown` | `ALG_API void ALG_CALL algui_page_host_on_shown(alg_widget host, alg_click_fn callback, void* user);` |
| `algui_page_host_remove` | `ALG_API void ALG_CALL algui_page_host_remove(alg_widget host, alg_widget page);` |
| `algui_page_host_show` | `ALG_API int ALG_CALL algui_page_host_show(alg_widget host, alg_widget page, int transition, int duration_ms, int back);` |

### status（21）

| 函数 | 原型 |
|---|---|
| `algui_status_bar_add_panel` | `ALG_API int32_t ALG_CALL algui_status_bar_add_panel(alg_widget widget, const char* text_utf8, float width);` |
| `algui_status_bar_add_spring` | `ALG_API int32_t ALG_CALL algui_status_bar_add_spring(alg_widget widget, const char* text_utf8);` |
| `algui_status_bar_clear` | `ALG_API void ALG_CALL algui_status_bar_clear(alg_widget widget);` |
| `algui_status_bar_grip_rect` | `ALG_API int32_t ALG_CALL algui_status_bar_grip_rect(alg_widget widget, alg_rect* out_rect);` |
| `algui_status_bar_hit_test` | `ALG_API int32_t ALG_CALL algui_status_bar_hit_test(alg_widget widget, float local_x, float local_y);` |
| `algui_status_bar_is_simple` | `ALG_API int32_t ALG_CALL algui_status_bar_is_simple(alg_widget widget);` |
| `algui_status_bar_on_click` | `ALG_API void ALG_CALL algui_status_bar_on_click(alg_widget widget, algui_status_bar_click_fn fn, void* user);` |
| `algui_status_bar_panel_count` | `ALG_API int32_t ALG_CALL algui_status_bar_panel_count(alg_widget widget);` |
| `algui_status_bar_panel_flags` | `ALG_API uint32_t ALG_CALL algui_status_bar_panel_flags(alg_widget widget, int32_t index);` |
| `algui_status_bar_panel_rect` | `ALG_API int32_t ALG_CALL algui_status_bar_panel_rect(alg_widget widget, int32_t index, alg_rect* out_rect);` |
| `algui_status_bar_panel_text` | `ALG_API const char* ALG_CALL algui_status_bar_panel_text(alg_widget widget, int32_t index);` |
| `algui_status_bar_panel_tooltip` | `ALG_API const char* ALG_CALL algui_status_bar_panel_tooltip(alg_widget widget, int32_t index);` |
| `algui_status_bar_set_min_height` | `ALG_API void ALG_CALL algui_status_bar_set_min_height(alg_widget widget, float min_height);` |
| `algui_status_bar_set_panel_flags` | `ALG_API void ALG_CALL algui_status_bar_set_panel_flags(alg_widget widget, int32_t index, uint32_t flags);` |
| `algui_status_bar_set_panel_icon` | `ALG_API void ALG_CALL algui_status_bar_set_panel_icon(alg_widget widget, int32_t index, alg_image icon);` |
| `algui_status_bar_set_panel_text` | `ALG_API void ALG_CALL algui_status_bar_set_panel_text(alg_widget widget, int32_t index, const char* text_utf8);` |
| `algui_status_bar_set_panel_tooltip` | `ALG_API void ALG_CALL algui_status_bar_set_panel_tooltip(alg_widget widget, int32_t index, const char* tip_utf8);` |
| `algui_status_bar_set_panel_width` | `ALG_API void ALG_CALL algui_status_bar_set_panel_width(alg_widget widget, int32_t index, float width);` |
| `algui_status_bar_set_simple` | `ALG_API void ALG_CALL algui_status_bar_set_simple(alg_widget widget, int32_t simple);` |
| `algui_status_bar_set_simple_text` | `ALG_API void ALG_CALL algui_status_bar_set_simple_text(alg_widget widget, const char* text_utf8);` |
| `algui_status_bar_simple_text` | `ALG_API const char* ALG_CALL algui_status_bar_simple_text(alg_widget widget);` |

### tab（35）

| 函数 | 原型 |
|---|---|
| `algui_tab_add_page` | `ALG_API alg_widget ALG_CALL algui_tab_add_page(alg_widget widget, const char* title_utf8);` |
| `algui_tab_anim` | `ALG_API float ALG_CALL algui_tab_anim(alg_widget widget);` |
| `algui_tab_close_hit` | `ALG_API int32_t ALG_CALL algui_tab_close_hit(alg_widget widget, float x, float y);` |
| `algui_tab_close_page` | `ALG_API int32_t ALG_CALL algui_tab_close_page(alg_widget widget, int32_t index);` |
| `algui_tab_close_rect` | `ALG_API int32_t ALG_CALL algui_tab_close_rect(alg_widget widget, int32_t index, alg_rect* out_rect);` |
| `algui_tab_count` | `ALG_API int32_t ALG_CALL algui_tab_count(alg_widget widget);` |
| `algui_tab_first_visible` | `ALG_API int32_t ALG_CALL algui_tab_first_visible(alg_widget widget);` |
| `algui_tab_hit_test` | `ALG_API int32_t ALG_CALL algui_tab_hit_test(alg_widget widget, float x, float y, uint32_t* out_flags);` |
| `algui_tab_insert_page` | `ALG_API alg_widget ALG_CALL algui_tab_insert_page(alg_widget widget, int32_t index, const char* title_utf8);` |
| `algui_tab_move_page` | `ALG_API int32_t ALG_CALL algui_tab_move_page(alg_widget widget, int32_t from_index, int32_t to_index);` |
| `algui_tab_on_change` | `ALG_API void ALG_CALL algui_tab_on_change(alg_widget widget, algui_tab_change_fn fn, void* user);` |
| `algui_tab_on_changing` | `ALG_API void ALG_CALL algui_tab_on_changing(alg_widget widget, algui_tab_changing_fn fn, void* user);` |
| `algui_tab_on_closing` | `ALG_API void ALG_CALL algui_tab_on_closing(alg_widget widget, algui_tab_closing_fn fn, void* user);` |
| `algui_tab_on_context` | `ALG_API void ALG_CALL algui_tab_on_context(alg_widget widget, algui_tab_context_fn fn, void* user);` |
| `algui_tab_on_reorder` | `ALG_API void ALG_CALL algui_tab_on_reorder(alg_widget widget, algui_tab_reorder_fn fn, void* user);` |
| `algui_tab_page` | `ALG_API alg_widget ALG_CALL algui_tab_page(alg_widget widget, int32_t index);` |
| `algui_tab_page_data` | `ALG_API void* ALG_CALL algui_tab_page_data(alg_widget widget, int32_t index);` |
| `algui_tab_page_flags` | `ALG_API uint32_t ALG_CALL algui_tab_page_flags(alg_widget widget, int32_t index);` |
| `algui_tab_page_icon` | `ALG_API alg_image ALG_CALL algui_tab_page_icon(alg_widget widget, int32_t index);` |
| `algui_tab_page_rect` | `ALG_API int32_t ALG_CALL algui_tab_page_rect(alg_widget widget, int32_t index, alg_rect* out_rect);` |
| `algui_tab_page_title` | `ALG_API const char* ALG_CALL algui_tab_page_title(alg_widget widget, int32_t index);` |
| `algui_tab_remove_page` | `ALG_API int32_t ALG_CALL algui_tab_remove_page(alg_widget widget, int32_t index);` |
| `algui_tab_row_count` | `ALG_API int32_t ALG_CALL algui_tab_row_count(alg_widget widget);` |
| `algui_tab_scroll_button_rect` | `ALG_API int32_t ALG_CALL algui_tab_scroll_button_rect(alg_widget widget, int32_t which, alg_rect* out_rect);` |
| `algui_tab_scroll_to` | `ALG_API void ALG_CALL algui_tab_scroll_to(alg_widget widget, int32_t index);` |
| `algui_tab_selected` | `ALG_API int32_t ALG_CALL algui_tab_selected(alg_widget widget);` |
| `algui_tab_set_anim_ms` | `ALG_API void ALG_CALL algui_tab_set_anim_ms(alg_widget widget, float ms);` |
| `algui_tab_set_page_data` | `ALG_API void ALG_CALL algui_tab_set_page_data(alg_widget widget, int32_t index, void* data);` |
| `algui_tab_set_page_flags` | `ALG_API void ALG_CALL algui_tab_set_page_flags(alg_widget widget, int32_t index, uint32_t flags);` |
| `algui_tab_set_page_icon` | `ALG_API void ALG_CALL algui_tab_set_page_icon(alg_widget widget, int32_t index, alg_image image);` |
| `algui_tab_set_page_title` | `ALG_API void ALG_CALL algui_tab_set_page_title(alg_widget widget, int32_t index, const char* title_utf8);` |
| `algui_tab_set_selected` | `ALG_API void ALG_CALL algui_tab_set_selected(alg_widget widget, int32_t index);` |
| `algui_tab_strip_height` | `ALG_API float ALG_CALL algui_tab_strip_height(alg_widget widget);` |
| `algui_tab_strip_rect` | `ALG_API int32_t ALG_CALL algui_tab_strip_rect(alg_widget widget, alg_rect* out_rect);` |
| `algui_tab_tab_rect` | `ALG_API int32_t ALG_CALL algui_tab_tab_rect(alg_widget widget, int32_t index, alg_rect* out_rect);` |

### toolbar（25）

| 函数 | 原型 |
|---|---|
| `algui_toolbar_add_item` | `ALG_API int32_t ALG_CALL algui_toolbar_add_item(alg_widget widget, alg_image icon, const char* text_utf8, int32_t command);` |
| `algui_toolbar_add_separator` | `ALG_API int32_t ALG_CALL algui_toolbar_add_separator(alg_widget widget);` |
| `algui_toolbar_add_spacer` | `ALG_API int32_t ALG_CALL algui_toolbar_add_spacer(alg_widget widget, float width);` |
| `algui_toolbar_clear` | `ALG_API void ALG_CALL algui_toolbar_clear(alg_widget widget);` |
| `algui_toolbar_count` | `ALG_API int32_t ALG_CALL algui_toolbar_count(alg_widget widget);` |
| `algui_toolbar_hidden_count` | `ALG_API int32_t ALG_CALL algui_toolbar_hidden_count(alg_widget widget);` |
| `algui_toolbar_hot` | `ALG_API int32_t ALG_CALL algui_toolbar_hot(alg_widget widget);` |
| `algui_toolbar_item_checked` | `ALG_API int32_t ALG_CALL algui_toolbar_item_checked(alg_widget widget, int32_t index);` |
| `algui_toolbar_item_command` | `ALG_API int32_t ALG_CALL algui_toolbar_item_command(alg_widget widget, int32_t index);` |
| `algui_toolbar_item_dropdown_rect` | `ALG_API int32_t ALG_CALL algui_toolbar_item_dropdown_rect(alg_widget widget, int32_t index, alg_rect* out_rect);` |
| `algui_toolbar_item_flags` | `ALG_API int32_t ALG_CALL algui_toolbar_item_flags(alg_widget widget, int32_t index);` |
| `algui_toolbar_item_icon` | `ALG_API alg_image ALG_CALL algui_toolbar_item_icon(alg_widget widget, int32_t index);` |
| `algui_toolbar_item_kind` | `ALG_API int32_t ALG_CALL algui_toolbar_item_kind(alg_widget widget, int32_t index);` |
| `algui_toolbar_item_menu` | `ALG_API alg_widget ALG_CALL algui_toolbar_item_menu(alg_widget widget, int32_t index);` |
| `algui_toolbar_item_rect` | `ALG_API int32_t ALG_CALL algui_toolbar_item_rect(alg_widget widget, int32_t index, alg_rect* out_rect);` |
| `algui_toolbar_item_text` | `ALG_API const char* ALG_CALL algui_toolbar_item_text(alg_widget widget, int32_t index);` |
| `algui_toolbar_keep_editor_focus` | `ALG_API void ALG_CALL algui_toolbar_keep_editor_focus(alg_widget toolbar, int32_t keep);` |
| `algui_toolbar_on_command` | `ALG_API void ALG_CALL algui_toolbar_on_command(alg_widget widget, algui_toolbar_command_fn fn, void* user);` |
| `algui_toolbar_on_dropdown` | `ALG_API void ALG_CALL algui_toolbar_on_dropdown(alg_widget widget, algui_toolbar_dropdown_fn fn, void* user);` |
| `algui_toolbar_set_item_command` | `ALG_API void ALG_CALL algui_toolbar_set_item_command(alg_widget widget, int32_t index, int32_t command);` |
| `algui_toolbar_set_item_flags` | `ALG_API void ALG_CALL algui_toolbar_set_item_flags(alg_widget widget, int32_t index, int32_t flags);` |
| `algui_toolbar_set_item_icon` | `ALG_API void ALG_CALL algui_toolbar_set_item_icon(alg_widget widget, int32_t index, alg_image icon);` |
| `algui_toolbar_set_item_icon_region` | `ALG_API void ALG_CALL algui_toolbar_set_item_icon_region(alg_widget widget, int32_t index, const alg_rect* region);` |
| `algui_toolbar_set_item_menu` | `ALG_API void ALG_CALL algui_toolbar_set_item_menu(alg_widget widget, int32_t index, alg_widget menu);` |
| `algui_toolbar_set_item_text` | `ALG_API void ALG_CALL algui_toolbar_set_item_text(alg_widget widget, int32_t index, const char* text_utf8);` |

## `algui_office.h`

### art（4）

| 函数 | 原型 |
|---|---|
| `algui_art_text_create` | `ALG_API alg_widget ALG_CALL algui_art_text_create(alg_widget parent, const alg_rect* rect);` |
| `algui_art_text_set_arc_span` | `ALG_API void ALG_CALL algui_art_text_set_arc_span(alg_widget w, float span_deg);` |
| `algui_art_text_set_effect` | `ALG_API void ALG_CALL algui_art_text_set_effect(alg_widget w, const alg_text_effect_desc* desc);` |
| `algui_art_text_set_text` | `ALG_API void ALG_CALL algui_art_text_set_text(alg_widget w, const char* text_utf8);` |

### bar（8）

| 函数 | 原型 |
|---|---|
| `algui_bar_chart_add_series` | `ALG_API int32_t ALG_CALL algui_bar_chart_add_series(alg_widget w, const char* name_utf8, const float* values, int32_t count, alg_color color);` |
| `algui_bar_chart_clear` | `ALG_API void ALG_CALL algui_bar_chart_clear(alg_widget w);` |
| `algui_bar_chart_create` | `ALG_API alg_widget ALG_CALL algui_bar_chart_create(alg_widget parent, const alg_rect* rect);` |
| `algui_bar_chart_set_categories` | `ALG_API void ALG_CALL algui_bar_chart_set_categories(alg_widget w, const char* const* labels_utf8, int32_t count);` |
| `algui_bar_chart_set_depth_3d` | `ALG_API void ALG_CALL algui_bar_chart_set_depth_3d(alg_widget w, float depth_px);` |
| `algui_bar_chart_set_show_legend` | `ALG_API void ALG_CALL algui_bar_chart_set_show_legend(alg_widget w, int32_t show);` |
| `algui_bar_chart_set_show_values` | `ALG_API void ALG_CALL algui_bar_chart_set_show_values(alg_widget w, int32_t show);` |
| `algui_bar_chart_set_stacked` | `ALG_API void ALG_CALL algui_bar_chart_set_stacked(alg_widget w, int32_t stacked);` |

### cell（5）

| 函数 | 原型 |
|---|---|
| `algui_cell_tip_create` | `ALG_API alg_widget ALG_CALL algui_cell_tip_create(alg_widget parent);` |
| `algui_cell_tip_hide` | `ALG_API void ALG_CALL algui_cell_tip_hide(alg_widget tip);` |
| `algui_cell_tip_is_visible` | `ALG_API int32_t ALG_CALL algui_cell_tip_is_visible(alg_widget tip);` |
| `algui_cell_tip_show` | `ALG_API void ALG_CALL algui_cell_tip_show(alg_widget tip, const alg_rect* anchor_rect, const char* text_utf8);` |
| `algui_cell_tip_show_if_overflow` | `ALG_API int32_t ALG_CALL algui_cell_tip_show_if_overflow(alg_widget tip, alg_widget owner, const alg_rect* anchor_rect, const char* text_utf8, float pad_x);` |

### draw（6）

| 函数 | 原型 |
|---|---|
| `algui_draw_arc_text` | `ALG_API void ALG_CALL algui_draw_arc_text(alg_canvas* canvas, alg_widget owner, const char* text_utf8, float cx, float cy, float rx, float ry, float center_deg, float span_deg, int32_t inward_bottom, float font_size, alg_color color);` |
| `algui_draw_arrow_line` | `ALG_API void ALG_CALL algui_draw_arrow_line(alg_canvas* canvas, float x0, float y0, float x1, float y1, float width, int32_t line_style, int32_t start_arrow, int32_t end_arrow, alg_color color);` |
| `algui_draw_compound_border` | `ALG_API void ALG_CALL algui_draw_compound_border(alg_canvas* canvas, const alg_rect* rect, const algui_border_side* top, const algui_border_side* right, const algui_border_side* bottom, const algui_border_side* left);` |
| `algui_draw_diagonal_header` | `ALG_API void ALG_CALL algui_draw_diagonal_header(alg_canvas* canvas, alg_widget owner, const alg_rect* rect, int32_t mode, const char* const* labels_utf8, int32_t count, alg_color line_color, alg_color text_color, alg_color bg_color, float font_size);` |
| `algui_draw_hatch_rect` | `ALG_API void ALG_CALL algui_draw_hatch_rect(alg_canvas* canvas, const alg_rect* rect, int32_t hatch_style, alg_color fg, alg_color bg, float spacing);` |
| `algui_draw_styled_line` | `ALG_API void ALG_CALL algui_draw_styled_line(alg_canvas* canvas, float x0, float y0, float x1, float y1, float width, int32_t line_style, alg_color color);` |

### list（26）

| 函数 | 原型 |
|---|---|
| `algui_list_view_auto_fill` | `ALG_API int32_t ALG_CALL algui_list_view_auto_fill(alg_widget widget, int32_t target_r0, int32_t target_c0, int32_t target_r1, int32_t target_c1);` |
| `algui_list_view_can_redo` | `ALG_API int32_t ALG_CALL algui_list_view_can_redo(alg_widget widget);` |
| `algui_list_view_can_undo` | `ALG_API int32_t ALG_CALL algui_list_view_can_undo(alg_widget widget);` |
| `algui_list_view_cell_range_at` | `ALG_API int32_t ALG_CALL algui_list_view_cell_range_at(alg_widget widget, int32_t index, algui_cell_range* out_range);` |
| `algui_list_view_cell_range_count` | `ALG_API int32_t ALG_CALL algui_list_view_cell_range_count(alg_widget widget);` |
| `algui_list_view_clear_cell_ranges` | `ALG_API void ALG_CALL algui_list_view_clear_cell_ranges(alg_widget widget);` |
| `algui_list_view_clear_undo` | `ALG_API void ALG_CALL algui_list_view_clear_undo(alg_widget widget);` |
| `algui_list_view_copy_cells` | `ALG_API int32_t ALG_CALL algui_list_view_copy_cells(alg_widget widget);` |
| `algui_list_view_cut_cells` | `ALG_API int32_t ALG_CALL algui_list_view_cut_cells(alg_widget widget);` |
| `algui_list_view_export_tsv` | `ALG_API int32_t ALG_CALL algui_list_view_export_tsv(alg_widget widget, char* buf, int32_t cap);` |
| `algui_list_view_fill_handle` | `ALG_API int32_t ALG_CALL algui_list_view_fill_handle(alg_widget widget);` |
| `algui_list_view_frozen_columns` | `ALG_API int32_t ALG_CALL algui_list_view_frozen_columns(alg_widget widget);` |
| `algui_list_view_is_cell_selected` | `ALG_API int32_t ALG_CALL algui_list_view_is_cell_selected(alg_widget widget, int32_t display, int32_t column);` |
| `algui_list_view_on_cells_paste` | `ALG_API void ALG_CALL algui_list_view_on_cells_paste(alg_widget widget, algui_list_cells_paste_fn fn, void* user);` |
| `algui_list_view_paste_cells` | `ALG_API int32_t ALG_CALL algui_list_view_paste_cells(alg_widget widget);` |
| `algui_list_view_paste_tsv` | `ALG_API int32_t ALG_CALL algui_list_view_paste_tsv(alg_widget widget, const char* tsv_utf8);` |
| `algui_list_view_redo` | `ALG_API int32_t ALG_CALL algui_list_view_redo(alg_widget widget);` |
| `algui_list_view_select_cell_range` | `ALG_API int32_t ALG_CALL algui_list_view_select_cell_range(alg_widget widget, int32_t r0, int32_t c0, int32_t r1, int32_t c1, int32_t additive);` |
| `algui_list_view_set_cell_tip` | `ALG_API void ALG_CALL algui_list_view_set_cell_tip(alg_widget widget, alg_widget cell_tip);` |
| `algui_list_view_set_fill_handle` | `ALG_API void ALG_CALL algui_list_view_set_fill_handle(alg_widget widget, int32_t on);` |
| `algui_list_view_set_frozen_columns` | `ALG_API void ALG_CALL algui_list_view_set_frozen_columns(alg_widget widget, int32_t count);` |
| `algui_list_view_set_tab_enter_edit` | `ALG_API void ALG_CALL algui_list_view_set_tab_enter_edit(alg_widget widget, int32_t on);` |
| `algui_list_view_set_undo_enabled` | `ALG_API void ALG_CALL algui_list_view_set_undo_enabled(alg_widget widget, int32_t on);` |
| `algui_list_view_tab_enter_edit` | `ALG_API int32_t ALG_CALL algui_list_view_tab_enter_edit(alg_widget widget);` |
| `algui_list_view_undo` | `ALG_API int32_t ALG_CALL algui_list_view_undo(alg_widget widget);` |
| `algui_list_view_undo_enabled` | `ALG_API int32_t ALG_CALL algui_list_view_undo_enabled(alg_widget widget);` |

### matrix（5）

| 函数 | 原型 |
|---|---|
| `algui_matrix_picker_create` | `ALG_API alg_widget ALG_CALL algui_matrix_picker_create(alg_widget parent, const alg_rect* rect);` |
| `algui_matrix_picker_get_selection` | `ALG_API void ALG_CALL algui_matrix_picker_get_selection(alg_widget w, int32_t* rows, int32_t* cols);` |
| `algui_matrix_picker_on_pick` | `ALG_API void ALG_CALL algui_matrix_picker_on_pick(alg_widget w, algui_matrix_pick_fn fn, void* user);` |
| `algui_matrix_picker_set_hover` | `ALG_API void ALG_CALL algui_matrix_picker_set_hover(alg_widget w, int32_t rows, int32_t cols);` |
| `algui_matrix_picker_set_limits` | `ALG_API void ALG_CALL algui_matrix_picker_set_limits(alg_widget w, int32_t init_rows, int32_t init_cols, int32_t max_rows, int32_t max_cols);` |

### pie（8）

| 函数 | 原型 |
|---|---|
| `algui_pie_chart_add_slice` | `ALG_API int32_t ALG_CALL algui_pie_chart_add_slice(alg_widget w, const char* label_utf8, float value, alg_color color);` |
| `algui_pie_chart_clear` | `ALG_API void ALG_CALL algui_pie_chart_clear(alg_widget w);` |
| `algui_pie_chart_create` | `ALG_API alg_widget ALG_CALL algui_pie_chart_create(alg_widget parent, const alg_rect* rect);` |
| `algui_pie_chart_set_depth_3d` | `ALG_API void ALG_CALL algui_pie_chart_set_depth_3d(alg_widget w, float depth_px);` |
| `algui_pie_chart_set_donut_ratio` | `ALG_API void ALG_CALL algui_pie_chart_set_donut_ratio(alg_widget w, float ratio);` |
| `algui_pie_chart_set_explode` | `ALG_API void ALG_CALL algui_pie_chart_set_explode(alg_widget w, int32_t slice_index, float offset_px);` |
| `algui_pie_chart_set_label_mode` | `ALG_API void ALG_CALL algui_pie_chart_set_label_mode(alg_widget w, int32_t mode);` |
| `algui_pie_chart_set_show_legend` | `ALG_API void ALG_CALL algui_pie_chart_set_show_legend(alg_widget w, int32_t show);` |

### ruler（10）

| 函数 | 原型 |
|---|---|
| `algui_ruler_create` | `ALG_API alg_widget ALG_CALL algui_ruler_create(alg_widget parent, const alg_rect* rect);` |
| `algui_ruler_on_marker_change` | `ALG_API void ALG_CALL algui_ruler_on_marker_change(alg_widget w, algui_ruler_marker_fn fn, void* user);` |
| `algui_ruler_set_cursor_pos` | `ALG_API void ALG_CALL algui_ruler_set_cursor_pos(alg_widget w, float pos_px);` |
| `algui_ruler_set_indents` | `ALG_API void ALG_CALL algui_ruler_set_indents(alg_widget w, float first_line_px, float hanging_px, float right_indent_px);` |
| `algui_ruler_set_margins` | `ALG_API void ALG_CALL algui_ruler_set_margins(alg_widget w, float start_px, float end_px);` |
| `algui_ruler_set_orientation` | `ALG_API void ALG_CALL algui_ruler_set_orientation(alg_widget w, int32_t orientation);` |
| `algui_ruler_set_origin` | `ALG_API void ALG_CALL algui_ruler_set_origin(alg_widget w, float origin_px);` |
| `algui_ruler_set_scale` | `ALG_API void ALG_CALL algui_ruler_set_scale(alg_widget w, float scale);` |
| `algui_ruler_set_selection_band` | `ALG_API void ALG_CALL algui_ruler_set_selection_band(alg_widget w, float start_px, float end_px);` |
| `algui_ruler_set_unit` | `ALG_API void ALG_CALL algui_ruler_set_unit(alg_widget w, int32_t unit);` |

### scroll（4）

| 函数 | 原型 |
|---|---|
| `algui_scroll_badge_create` | `ALG_API alg_widget ALG_CALL algui_scroll_badge_create(alg_widget parent);` |
| `algui_scroll_badge_hide` | `ALG_API void ALG_CALL algui_scroll_badge_hide(alg_widget badge);` |
| `algui_scroll_badge_is_visible` | `ALG_API int32_t ALG_CALL algui_scroll_badge_is_visible(alg_widget badge);` |
| `algui_scroll_badge_update` | `ALG_API void ALG_CALL algui_scroll_badge_update(alg_widget badge, const alg_rect* thumb_rect, const char* text_utf8, int32_t side, int32_t visible);` |

### scrollbar（2）

| 函数 | 原型 |
|---|---|
| `algui_scrollbar_set_badge_host` | `ALG_API void ALG_CALL algui_scrollbar_set_badge_host(alg_widget bar, alg_widget badge, algui_scrollbar_badge_fn fmt_fn, void* user);` |
| `algui_scrollbar_set_badge_pinned` | `ALG_API void ALG_CALL algui_scrollbar_set_badge_pinned(alg_widget bar, int32_t pinned);` |

### seal（9）

| 函数 | 原型 |
|---|---|
| `algui_seal_stamp_create` | `ALG_API alg_widget ALG_CALL algui_seal_stamp_create(alg_widget parent, const alg_rect* rect);` |
| `algui_seal_stamp_set_bottom_text` | `ALG_API void ALG_CALL algui_seal_stamp_set_bottom_text(alg_widget w, const char* text_utf8);` |
| `algui_seal_stamp_set_center_text` | `ALG_API void ALG_CALL algui_seal_stamp_set_center_text(alg_widget w, const char* text_utf8);` |
| `algui_seal_stamp_set_color` | `ALG_API void ALG_CALL algui_seal_stamp_set_color(alg_widget w, alg_color color);` |
| `algui_seal_stamp_set_ring_widths` | `ALG_API void ALG_CALL algui_seal_stamp_set_ring_widths(alg_widget w, float outer_w, float inner_w);` |
| `algui_seal_stamp_set_shape` | `ALG_API void ALG_CALL algui_seal_stamp_set_shape(alg_widget w, int32_t shape);` |
| `algui_seal_stamp_set_show_star` | `ALG_API void ALG_CALL algui_seal_stamp_set_show_star(alg_widget w, int32_t show);` |
| `algui_seal_stamp_set_top_arc_deg` | `ALG_API void ALG_CALL algui_seal_stamp_set_top_arc_deg(alg_widget w, float span_deg);` |
| `algui_seal_stamp_set_top_text` | `ALG_API void ALG_CALL algui_seal_stamp_set_top_text(alg_widget w, const char* text_utf8);` |

### sheet（10）

| 函数 | 原型 |
|---|---|
| `algui_sheet_tabs_active` | `ALG_API int32_t ALG_CALL algui_sheet_tabs_active(alg_widget w);` |
| `algui_sheet_tabs_add` | `ALG_API int32_t ALG_CALL algui_sheet_tabs_add(alg_widget w, const char* name_utf8, alg_color accent_color);` |
| `algui_sheet_tabs_count` | `ALG_API int32_t ALG_CALL algui_sheet_tabs_count(alg_widget w);` |
| `algui_sheet_tabs_create` | `ALG_API alg_widget ALG_CALL algui_sheet_tabs_create(alg_widget parent, const alg_rect* rect);` |
| `algui_sheet_tabs_on_add` | `ALG_API void ALG_CALL algui_sheet_tabs_on_add(alg_widget w, algui_split_btn_fn fn, void* user);` |
| `algui_sheet_tabs_on_change` | `ALG_API void ALG_CALL algui_sheet_tabs_on_change(alg_widget w, algui_sheet_tab_fn fn, void* user);` |
| `algui_sheet_tabs_on_split` | `ALG_API void ALG_CALL algui_sheet_tabs_on_split(alg_widget w, algui_sheet_split_fn fn, void* user);` |
| `algui_sheet_tabs_set_active` | `ALG_API void ALG_CALL algui_sheet_tabs_set_active(alg_widget w, int32_t index);` |
| `algui_sheet_tabs_set_hscroll` | `ALG_API void ALG_CALL algui_sheet_tabs_set_hscroll(alg_widget w, float pos_ratio, float page_ratio);` |
| `algui_sheet_tabs_set_split_ratio` | `ALG_API void ALG_CALL algui_sheet_tabs_set_split_ratio(alg_widget w, float ratio);` |

### slash（12）

| 函数 | 原型 |
|---|---|
| `algui_slash_table_cell_rect` | `ALG_API int32_t ALG_CALL algui_slash_table_cell_rect(alg_widget w, int32_t row, int32_t col, alg_rect* out_rect);` |
| `algui_slash_table_create` | `ALG_API alg_widget ALG_CALL algui_slash_table_create(alg_widget parent, const alg_rect* rect);` |
| `algui_slash_table_set_cell_bg` | `ALG_API int32_t ALG_CALL algui_slash_table_set_cell_bg(alg_widget w, int32_t row, int32_t col, alg_color bg, int32_t hatch_style, alg_color hatch_fg);` |
| `algui_slash_table_set_cell_text` | `ALG_API int32_t ALG_CALL algui_slash_table_set_cell_text(alg_widget w, int32_t row, int32_t col, const char* text_utf8);` |
| `algui_slash_table_set_cell_tip` | `ALG_API void ALG_CALL algui_slash_table_set_cell_tip(alg_widget w, alg_widget cell_tip);` |
| `algui_slash_table_set_col_width` | `ALG_API int32_t ALG_CALL algui_slash_table_set_col_width(alg_widget w, int32_t col, float width);` |
| `algui_slash_table_set_diagonal_header` | `ALG_API int32_t ALG_CALL algui_slash_table_set_diagonal_header(alg_widget w, int32_t mode, const char* const* labels_utf8, int32_t count);` |
| `algui_slash_table_set_grid_border` | `ALG_API int32_t ALG_CALL algui_slash_table_set_grid_border(alg_widget w, int32_t style, float width, alg_color color);` |
| `algui_slash_table_set_header_border` | `ALG_API int32_t ALG_CALL algui_slash_table_set_header_border(alg_widget w, int32_t style, float width, alg_color color);` |
| `algui_slash_table_set_outer_border` | `ALG_API int32_t ALG_CALL algui_slash_table_set_outer_border(alg_widget w, int32_t style, float width, alg_color color);` |
| `algui_slash_table_set_row_height` | `ALG_API int32_t ALG_CALL algui_slash_table_set_row_height(alg_widget w, int32_t row, float height);` |
| `algui_slash_table_set_size` | `ALG_API int32_t ALG_CALL algui_slash_table_set_size(alg_widget w, int32_t rows, int32_t cols);` |

### split（6）

| 函数 | 原型 |
|---|---|
| `algui_split_button_create` | `ALG_API alg_widget ALG_CALL algui_split_button_create(alg_widget parent, const alg_rect* rect);` |
| `algui_split_button_on_click` | `ALG_API void ALG_CALL algui_split_button_on_click(alg_widget w, algui_split_btn_fn fn, void* user);` |
| `algui_split_button_on_dropdown` | `ALG_API void ALG_CALL algui_split_button_on_dropdown(alg_widget w, algui_split_btn_fn fn, void* user);` |
| `algui_split_button_set_dropdown_open` | `ALG_API void ALG_CALL algui_split_button_set_dropdown_open(alg_widget w, int32_t open);` |
| `algui_split_button_set_indicator` | `ALG_API void ALG_CALL algui_split_button_set_indicator(alg_widget w, alg_color color, int32_t line_style);` |
| `algui_split_button_set_text` | `ALG_API void ALG_CALL algui_split_button_set_text(alg_widget w, const char* text_utf8);` |

### style（6）

| 函数 | 原型 |
|---|---|
| `algui_style_picker_create` | `ALG_API alg_widget ALG_CALL algui_style_picker_create(alg_widget parent, const alg_rect* rect);` |
| `algui_style_picker_on_change` | `ALG_API void ALG_CALL algui_style_picker_on_change(alg_widget w, algui_style_pick_fn fn, void* user);` |
| `algui_style_picker_set_kind` | `ALG_API void ALG_CALL algui_style_picker_set_kind(alg_widget w, int32_t kind);` |
| `algui_style_picker_set_preview_color` | `ALG_API void ALG_CALL algui_style_picker_set_preview_color(alg_widget w, alg_color color);` |
| `algui_style_picker_set_value` | `ALG_API void ALG_CALL algui_style_picker_set_value(alg_widget w, int32_t value);` |
| `algui_style_picker_value` | `ALG_API int32_t ALG_CALL algui_style_picker_value(alg_widget w);` |

### vector（11）

| 函数 | 原型 |
|---|---|
| `algui_vector_canvas_add_shape` | `ALG_API int32_t ALG_CALL algui_vector_canvas_add_shape(alg_widget w, const algui_vector_shape* shape);` |
| `algui_vector_canvas_clear` | `ALG_API void ALG_CALL algui_vector_canvas_clear(alg_widget w);` |
| `algui_vector_canvas_clear_selection` | `ALG_API void ALG_CALL algui_vector_canvas_clear_selection(alg_widget w);` |
| `algui_vector_canvas_count` | `ALG_API int32_t ALG_CALL algui_vector_canvas_count(alg_widget w);` |
| `algui_vector_canvas_create` | `ALG_API alg_widget ALG_CALL algui_vector_canvas_create(alg_widget parent, const alg_rect* rect);` |
| `algui_vector_canvas_get_shape` | `ALG_API int32_t ALG_CALL algui_vector_canvas_get_shape(alg_widget w, int32_t index, algui_vector_shape* out);` |
| `algui_vector_canvas_on_change` | `ALG_API void ALG_CALL algui_vector_canvas_on_change(alg_widget w, algui_vector_change_fn fn, void* user);` |
| `algui_vector_canvas_select` | `ALG_API void ALG_CALL algui_vector_canvas_select(alg_widget w, int32_t index, int32_t additive);` |
| `algui_vector_canvas_set_marquee` | `ALG_API void ALG_CALL algui_vector_canvas_set_marquee(alg_widget w, const alg_rect* rect, int32_t active);` |
| `algui_vector_canvas_set_show_grid` | `ALG_API void ALG_CALL algui_vector_canvas_set_show_grid(alg_widget w, int32_t show, float step_px);` |
| `algui_vector_canvas_set_snap` | `ALG_API void ALG_CALL algui_vector_canvas_set_snap(alg_widget w, int32_t enabled, float threshold_px);` |

## `algui_paint_box.h`

### paint（7）

| 函数 | 原型 |
|---|---|
| `algui_paint_box_create` | `ALG_API alg_widget ALG_CALL algui_paint_box_create(alg_widget parent, const alg_rect* rect);` |
| `algui_paint_box_pointer_state_get` | `ALG_API int32_t ALG_CALL algui_paint_box_pointer_state_get(alg_widget widget, algui_paint_box_pointer_state* out_state);` |
| `algui_paint_box_set_event_cb` | `ALG_API void ALG_CALL algui_paint_box_set_event_cb(alg_widget widget, int32_t event_kind, alg_click_fn fn, void* user);` |
| `algui_paint_box_set_paint_cb` | `ALG_API void ALG_CALL algui_paint_box_set_paint_cb(alg_widget widget, algui_paint_box_paint_fn fn, void* user);` |
| `algui_paint_box_set_placeholder` | `ALG_API void ALG_CALL algui_paint_box_set_placeholder(alg_widget widget, const char* text_utf8);` |
| `algui_paint_box_set_pointer_cb` | `ALG_API void ALG_CALL algui_paint_box_set_pointer_cb(alg_widget widget, algui_paint_box_pointer_fn fn, void* user);` |
| `algui_paint_box_set_tick_cb` | `ALG_API void ALG_CALL algui_paint_box_set_tick_cb(alg_widget widget, algui_paint_box_tick_fn fn, void* user);` |

## `algui_popup.h`

### combo（19）

| 函数 | 原型 |
|---|---|
| `algui_combo_box_add_item` | `ALG_API int32_t ALG_CALL algui_combo_box_add_item(alg_widget widget, const char* text_utf8);` |
| `algui_combo_box_close` | `ALG_API void ALG_CALL algui_combo_box_close(alg_widget widget);` |
| `algui_combo_box_count` | `ALG_API int32_t ALG_CALL algui_combo_box_count(alg_widget widget);` |
| `algui_combo_box_edit_part` | `ALG_API alg_widget ALG_CALL algui_combo_box_edit_part(alg_widget widget);` |
| `algui_combo_box_editable` | `ALG_API int32_t ALG_CALL algui_combo_box_editable(alg_widget widget);` |
| `algui_combo_box_find` | `ALG_API int32_t ALG_CALL algui_combo_box_find(alg_widget widget, const char* prefix_utf8, int32_t from);` |
| `algui_combo_box_is_open` | `ALG_API int32_t ALG_CALL algui_combo_box_is_open(alg_widget widget);` |
| `algui_combo_box_on_change` | `ALG_API void ALG_CALL algui_combo_box_on_change(alg_widget widget, algui_combo_box_change_fn fn, void* user);` |
| `algui_combo_box_on_dropdown` | `ALG_API void ALG_CALL algui_combo_box_on_dropdown(alg_widget widget, algui_combo_box_dropdown_fn fn, void* user);` |
| `algui_combo_box_on_text_change` | `ALG_API void ALG_CALL algui_combo_box_on_text_change(alg_widget widget, algui_combo_box_text_fn fn, void* user);` |
| `algui_combo_box_popup` | `ALG_API alg_widget ALG_CALL algui_combo_box_popup(alg_widget widget);` |
| `algui_combo_box_selected` | `ALG_API int32_t ALG_CALL algui_combo_box_selected(alg_widget widget);` |
| `algui_combo_box_selected_text` | `ALG_API int32_t ALG_CALL algui_combo_box_selected_text(alg_widget widget, char* buf, int32_t cap);` |
| `algui_combo_box_set_editable` | `ALG_API void ALG_CALL algui_combo_box_set_editable(alg_widget widget, int32_t editable);` |
| `algui_combo_box_set_model` | `ALG_API void ALG_CALL algui_combo_box_set_model(alg_widget widget, const alg_item_model* model);` |
| `algui_combo_box_set_open` | `ALG_API void ALG_CALL algui_combo_box_set_open(alg_widget widget, int32_t open);` |
| `algui_combo_box_set_selected` | `ALG_API void ALG_CALL algui_combo_box_set_selected(alg_widget widget, int32_t id);` |
| `algui_combo_box_set_text` | `ALG_API void ALG_CALL algui_combo_box_set_text(alg_widget widget, const char* text_utf8);` |
| `algui_combo_box_text` | `ALG_API int32_t ALG_CALL algui_combo_box_text(alg_widget widget, char* buf, int32_t cap);` |

### list（1）

| 函数 | 原型 |
|---|---|
| `algui_list_view_cell_editor` | `ALG_API int32_t ALG_CALL algui_list_view_cell_editor(alg_widget widget, int32_t display, int32_t column);` |

### menu（24）

| 函数 | 原型 |
|---|---|
| `algui_menu_add_item` | `ALG_API int32_t ALG_CALL algui_menu_add_item(alg_widget menu, int32_t parent_id, const char* text_utf8, int32_t flags);` |
| `algui_menu_add_separator` | `ALG_API int32_t ALG_CALL algui_menu_add_separator(alg_widget menu, int32_t parent_id);` |
| `algui_menu_bar_add` | `ALG_API int32_t ALG_CALL algui_menu_bar_add(alg_widget bar, const char* text_utf8, alg_widget menu);` |
| `algui_menu_bar_clear` | `ALG_API void ALG_CALL algui_menu_bar_clear(alg_widget bar);` |
| `algui_menu_bar_count` | `ALG_API int32_t ALG_CALL algui_menu_bar_count(alg_widget bar);` |
| `algui_menu_bar_item_rect` | `ALG_API int32_t ALG_CALL algui_menu_bar_item_rect(alg_widget bar, int32_t index, alg_rect* out_rect);` |
| `algui_menu_bar_menu` | `ALG_API alg_widget ALG_CALL algui_menu_bar_menu(alg_widget bar, int32_t index);` |
| `algui_menu_bar_open` | `ALG_API int32_t ALG_CALL algui_menu_bar_open(alg_widget bar);` |
| `algui_menu_bar_set_open` | `ALG_API int32_t ALG_CALL algui_menu_bar_set_open(alg_widget bar, int32_t index);` |
| `algui_menu_clear` | `ALG_API void ALG_CALL algui_menu_clear(alg_widget menu);` |
| `algui_menu_close` | `ALG_API void ALG_CALL algui_menu_close(alg_widget menu);` |
| `algui_menu_is_item_check` | `ALG_API int32_t ALG_CALL algui_menu_is_item_check(alg_widget menu, int32_t id);` |
| `algui_menu_item_count` | `ALG_API int32_t ALG_CALL algui_menu_item_count(alg_widget menu);` |
| `algui_menu_item_flags` | `ALG_API int32_t ALG_CALL algui_menu_item_flags(alg_widget menu, int32_t id);` |
| `algui_menu_item_text` | `ALG_API const char* ALG_CALL algui_menu_item_text(alg_widget menu, int32_t id);` |
| `algui_menu_levels` | `ALG_API int32_t ALG_CALL algui_menu_levels(alg_widget menu);` |
| `algui_menu_on_pick` | `ALG_API void ALG_CALL algui_menu_on_pick(alg_widget menu, algui_menu_pick_fn fn, void* user);` |
| `algui_menu_popup` | `ALG_API int32_t ALG_CALL algui_menu_popup(alg_widget menu, float x, float y);` |
| `algui_menu_popup_widget` | `ALG_API alg_widget ALG_CALL algui_menu_popup_widget(alg_widget menu);` |
| `algui_menu_set_item_check` | `ALG_API void ALG_CALL algui_menu_set_item_check(alg_widget menu, int32_t id, int32_t checked);` |
| `algui_menu_set_item_flags` | `ALG_API void ALG_CALL algui_menu_set_item_flags(alg_widget menu, int32_t id, int32_t flags);` |
| `algui_menu_set_item_icon` | `ALG_API void ALG_CALL algui_menu_set_item_icon(alg_widget menu, int32_t id, alg_image icon);` |
| `algui_menu_set_item_shortcut` | `ALG_API void ALG_CALL algui_menu_set_item_shortcut(alg_widget menu, int32_t id, const char* shortcut_utf8);` |
| `algui_menu_set_item_text` | `ALG_API void ALG_CALL algui_menu_set_item_text(alg_widget menu, int32_t id, const char* text_utf8);` |

### popup（7）

| 函数 | 原型 |
|---|---|
| `algui_popup_close` | `ALG_API void ALG_CALL algui_popup_close(alg_widget popup);` |
| `algui_popup_is_open` | `ALG_API int32_t ALG_CALL algui_popup_is_open(alg_widget owner);` |
| `algui_popup_is_os_window` | `ALG_API int32_t ALG_CALL algui_popup_is_os_window(alg_widget popup);` |
| `algui_popup_open` | `ALG_API alg_widget ALG_CALL algui_popup_open(const alg_popup_desc* desc);` |
| `algui_popup_parent` | `ALG_API alg_widget ALG_CALL algui_popup_parent(alg_widget popup);` |
| `algui_popup_top` | `ALG_API alg_widget ALG_CALL algui_popup_top(void);` |
| `algui_popup_window` | `ALG_API alg_window ALG_CALL algui_popup_window(alg_widget popup);` |

### tooltip（8）

| 函数 | 原型 |
|---|---|
| `algui_tooltip_attach` | `ALG_API alg_widget ALG_CALL algui_tooltip_attach(alg_widget target, const char* text_utf8);` |
| `algui_tooltip_detach` | `ALG_API int32_t ALG_CALL algui_tooltip_detach(alg_widget target);` |
| `algui_tooltip_hide` | `ALG_API void ALG_CALL algui_tooltip_hide(alg_widget target);` |
| `algui_tooltip_set_text` | `ALG_API int32_t ALG_CALL algui_tooltip_set_text(alg_widget target, const char* text_utf8);` |
| `algui_tooltip_show` | `ALG_API void ALG_CALL algui_tooltip_show(alg_widget target);` |
| `algui_tooltip_text` | `ALG_API const char* ALG_CALL algui_tooltip_text(alg_widget target);` |
| `algui_tooltip_visible` | `ALG_API int32_t ALG_CALL algui_tooltip_visible(alg_widget target);` |
| `algui_tooltip_widget` | `ALG_API alg_widget ALG_CALL algui_tooltip_widget(alg_widget target);` |

## `algui_property_grid.h`

### prop（34）

| 函数 | 原型 |
|---|---|
| `algui_prop_grid_add_row` | `ALG_API int32_t ALG_CALL algui_prop_grid_add_row(alg_widget grid, const algui_prop_row_desc* desc);` |
| `algui_prop_grid_begin_edit` | `ALG_API int32_t ALG_CALL algui_prop_grid_begin_edit(alg_widget grid, int32_t row);` |
| `algui_prop_grid_button_rect` | `ALG_API int32_t ALG_CALL algui_prop_grid_button_rect(alg_widget grid, int32_t row, alg_rect* out_rect);` |
| `algui_prop_grid_cancel_edit` | `ALG_API void ALG_CALL algui_prop_grid_cancel_edit(alg_widget grid);` |
| `algui_prop_grid_category_collapsed` | `ALG_API int32_t ALG_CALL algui_prop_grid_category_collapsed(alg_widget grid, int32_t row);` |
| `algui_prop_grid_clear` | `ALG_API void ALG_CALL algui_prop_grid_clear(alg_widget grid);` |
| `algui_prop_grid_color_name` | `ALG_API const char* ALG_CALL algui_prop_grid_color_name(uint32_t color_argb, int32_t transparent_default);` |
| `algui_prop_grid_commit_edit` | `ALG_API void ALG_CALL algui_prop_grid_commit_edit(alg_widget grid);` |
| `algui_prop_grid_create` | `ALG_API alg_widget ALG_CALL algui_prop_grid_create(alg_widget parent, const alg_rect* bounds);` |
| `algui_prop_grid_edit_box` | `ALG_API alg_widget ALG_CALL algui_prop_grid_edit_box(alg_widget grid);` |
| `algui_prop_grid_editing_row` | `ALG_API int32_t ALG_CALL algui_prop_grid_editing_row(alg_widget grid);` |
| `algui_prop_grid_get_color` | `ALG_API uint32_t ALG_CALL algui_prop_grid_get_color(alg_widget grid, int32_t row);` |
| `algui_prop_grid_get_flags` | `ALG_API uint32_t ALG_CALL algui_prop_grid_get_flags(alg_widget grid, int32_t row);` |
| `algui_prop_grid_get_value` | `ALG_API int32_t ALG_CALL algui_prop_grid_get_value(alg_widget grid, int32_t row, char* buf, int32_t cap);` |
| `algui_prop_grid_name_column_width` | `ALG_API float ALG_CALL algui_prop_grid_name_column_width(alg_widget grid);` |
| `algui_prop_grid_on_action` | `ALG_API void ALG_CALL algui_prop_grid_on_action(alg_widget grid, algui_prop_grid_action_fn fn, void* user);` |
| `algui_prop_grid_on_change` | `ALG_API void ALG_CALL algui_prop_grid_on_change(alg_widget grid, algui_prop_grid_change_fn fn, void* user);` |
| `algui_prop_grid_on_context_menu` | `ALG_API void ALG_CALL algui_prop_grid_on_context_menu(alg_widget grid, algui_prop_grid_context_menu_fn fn, void* user);` |
| `algui_prop_grid_on_select` | `ALG_API void ALG_CALL algui_prop_grid_on_select(alg_widget grid, algui_prop_grid_select_fn fn, void* user);` |
| `algui_prop_grid_open_popup` | `ALG_API int32_t ALG_CALL algui_prop_grid_open_popup(alg_widget grid, int32_t row);` |
| `algui_prop_grid_row_count` | `ALG_API int32_t ALG_CALL algui_prop_grid_row_count(alg_widget grid);` |
| `algui_prop_grid_row_description` | `ALG_API const char* ALG_CALL algui_prop_grid_row_description(alg_widget grid, int32_t row);` |
| `algui_prop_grid_row_name` | `ALG_API const char* ALG_CALL algui_prop_grid_row_name(alg_widget grid, int32_t row);` |
| `algui_prop_grid_row_rect` | `ALG_API int32_t ALG_CALL algui_prop_grid_row_rect(alg_widget grid, int32_t row, alg_rect* out_rect);` |
| `algui_prop_grid_row_user_data` | `ALG_API void* ALG_CALL algui_prop_grid_row_user_data(alg_widget grid, int32_t row);` |
| `algui_prop_grid_scroll_row` | `ALG_API int32_t ALG_CALL algui_prop_grid_scroll_row(alg_widget grid);` |
| `algui_prop_grid_selected` | `ALG_API int32_t ALG_CALL algui_prop_grid_selected(alg_widget grid);` |
| `algui_prop_grid_set_category_collapsed` | `ALG_API void ALG_CALL algui_prop_grid_set_category_collapsed(alg_widget grid, int32_t row, int32_t collapsed);` |
| `algui_prop_grid_set_color` | `ALG_API void ALG_CALL algui_prop_grid_set_color(alg_widget grid, int32_t row, uint32_t color_argb);` |
| `algui_prop_grid_set_empty_text` | `ALG_API void ALG_CALL algui_prop_grid_set_empty_text(alg_widget grid, const char* text_utf8);` |
| `algui_prop_grid_set_flags` | `ALG_API void ALG_CALL algui_prop_grid_set_flags(alg_widget grid, int32_t row, uint32_t flags);` |
| `algui_prop_grid_set_scroll_row` | `ALG_API void ALG_CALL algui_prop_grid_set_scroll_row(alg_widget grid, int32_t first_row);` |
| `algui_prop_grid_set_selected` | `ALG_API void ALG_CALL algui_prop_grid_set_selected(alg_widget grid, int32_t row);` |
| `algui_prop_grid_set_value` | `ALG_API void ALG_CALL algui_prop_grid_set_value(alg_widget grid, int32_t row, const char* value_utf8);` |

## `algui_reflect.h`

### prop（2）

| 函数 | 原型 |
|---|---|
| `alg_prop_choice_to_label` | `ALG_API int32_t ALG_CALL alg_prop_choice_to_label(const char* choices_utf8, const char* input_utf8, char* out_buf, int32_t out_cap);` |
| `alg_prop_choice_to_value` | `ALG_API int32_t ALG_CALL alg_prop_choice_to_value(const char* choices_utf8, const char* input_utf8, char* out_buf, int32_t out_cap);` |

### reflect（1）

| 函数 | 原型 |
|---|---|
| `algui_reflect_register_builtins` | `ALG_API int32_t ALG_CALL algui_reflect_register_builtins(alg_engine engine);` |

### widget（20）

| 函数 | 原型 |
|---|---|
| `alg_widget_bind_event` | `ALG_API int32_t ALG_CALL alg_widget_bind_event(alg_widget widget, const char* event_utf8, alg_reflect_event_fn cb, void* cb_user);` |
| `alg_widget_bind_event_ex` | `ALG_API int32_t ALG_CALL alg_widget_bind_event_ex(alg_widget widget, const char* event_utf8, alg_reflect_event_ex_fn cb, void* cb_user);` |
| `alg_widget_class_name_of` | `ALG_API const char* ALG_CALL alg_widget_class_name_of(alg_widget widget);` |
| `alg_widget_get_prop` | `ALG_API int32_t ALG_CALL alg_widget_get_prop(alg_widget widget, const char* key_utf8, char* out_buf, int32_t out_cap);` |
| `alg_widget_meta_at` | `ALG_API int32_t ALG_CALL alg_widget_meta_at(alg_engine engine, int32_t index, alg_widget_class_meta* out_meta);` |
| `alg_widget_meta_builtin_at` | `ALG_API int32_t ALG_CALL alg_widget_meta_builtin_at(int32_t index, alg_widget_class_meta* out_meta);` |
| `alg_widget_meta_builtin_count` | `ALG_API int32_t ALG_CALL alg_widget_meta_builtin_count(void);` |
| `alg_widget_meta_builtin_find` | `ALG_API int32_t ALG_CALL alg_widget_meta_builtin_find(const char* name_utf8, alg_widget_class_meta* out_meta);` |
| `alg_widget_meta_count` | `ALG_API int32_t ALG_CALL alg_widget_meta_count(alg_engine engine);` |
| `alg_widget_meta_event_at` | `ALG_API int32_t ALG_CALL alg_widget_meta_event_at(alg_engine engine, const char* name_utf8, int32_t index, alg_event_meta* out_event);` |
| `alg_widget_meta_event_count` | `ALG_API int32_t ALG_CALL alg_widget_meta_event_count(alg_engine engine, const char* name_utf8);` |
| `alg_widget_meta_event_signature` | `ALG_API int32_t ALG_CALL alg_widget_meta_event_signature(alg_engine engine, const char* name_utf8, const char* event_utf8, alg_event_signature* out_signature);` |
| `alg_widget_meta_find` | `ALG_API int32_t ALG_CALL alg_widget_meta_find(alg_engine engine, const char* name_utf8, alg_widget_class_meta* out_meta);` |
| `alg_widget_meta_prop_at` | `ALG_API int32_t ALG_CALL alg_widget_meta_prop_at(alg_engine engine, const char* name_utf8, int32_t index, alg_prop_meta* out_prop);` |
| `alg_widget_meta_prop_count` | `ALG_API int32_t ALG_CALL alg_widget_meta_prop_count(alg_engine engine, const char* name_utf8);` |
| `alg_widget_meta_register` | `ALG_API int32_t ALG_CALL alg_widget_meta_register(alg_engine engine, const alg_widget_class_meta* meta);` |
| `alg_widget_meta_register_event_signature` | `ALG_API int32_t ALG_CALL alg_widget_meta_register_event_signature(alg_engine engine, const char* name_utf8, const char* event_utf8, const alg_event_signature* signature);` |
| `alg_widget_reflect_fire_event` | `ALG_API void ALG_CALL alg_widget_reflect_fire_event(alg_widget widget, void* event_slot);` |
| `alg_widget_reflect_fire_event_ex` | `ALG_API int32_t ALG_CALL alg_widget_reflect_fire_event_ex(alg_widget widget, void* event_slot, const alg_event_value* args, int32_t arg_count, alg_event_value* result);` |
| `alg_widget_set_prop` | `ALG_API int32_t ALG_CALL alg_widget_set_prop(alg_widget widget, const char* key_utf8, const char* value_utf8);` |

## `algui_rich_text.h`

### rich（47）

| 函数 | 原型 |
|---|---|
| `algui_rich_text_a11y_role` | `ALG_API int32_t ALG_CALL algui_rich_text_a11y_role(alg_widget widget);` |
| `algui_rich_text_a11y_state` | `ALG_API int32_t ALG_CALL algui_rich_text_a11y_state(alg_widget widget);` |
| `algui_rich_text_a11y_value` | `ALG_API int32_t ALG_CALL algui_rich_text_a11y_value(alg_widget widget, char* buf, int32_t cap);` |
| `algui_rich_text_backspace` | `ALG_API void ALG_CALL algui_rich_text_backspace(alg_widget widget, int32_t by_word);` |
| `algui_rich_text_can_redo` | `ALG_API int32_t ALG_CALL algui_rich_text_can_redo(alg_widget widget);` |
| `algui_rich_text_can_undo` | `ALG_API int32_t ALG_CALL algui_rich_text_can_undo(alg_widget widget);` |
| `algui_rich_text_capacity` | `ALG_API int32_t ALG_CALL algui_rich_text_capacity(void);` |
| `algui_rich_text_caret` | `ALG_API int32_t ALG_CALL algui_rich_text_caret(alg_widget widget);` |
| `algui_rich_text_caret_rect` | `ALG_API int32_t ALG_CALL algui_rich_text_caret_rect(alg_widget widget, alg_rect* out);` |
| `algui_rich_text_clear_undo` | `ALG_API void ALG_CALL algui_rich_text_clear_undo(alg_widget widget);` |
| `algui_rich_text_copy` | `ALG_API int32_t ALG_CALL algui_rich_text_copy(alg_widget widget);` |
| `algui_rich_text_cut` | `ALG_API int32_t ALG_CALL algui_rich_text_cut(alg_widget widget);` |
| `algui_rich_text_delete_forward` | `ALG_API void ALG_CALL algui_rich_text_delete_forward(alg_widget widget, int32_t by_word);` |
| `algui_rich_text_deserialize` | `ALG_API int32_t ALG_CALL algui_rich_text_deserialize(alg_widget widget, const char* buf, int32_t len);` |
| `algui_rich_text_focus` | `ALG_API void ALG_CALL algui_rich_text_focus(alg_widget widget);` |
| `algui_rich_text_get_text` | `ALG_API const char* ALG_CALL algui_rich_text_get_text(alg_widget widget);` |
| `algui_rich_text_ime_caret` | `ALG_API int32_t ALG_CALL algui_rich_text_ime_caret(alg_widget widget);` |
| `algui_rich_text_ime_flags` | `ALG_API int32_t ALG_CALL algui_rich_text_ime_flags(alg_widget widget);` |
| `algui_rich_text_ime_preedit` | `ALG_API int32_t ALG_CALL algui_rich_text_ime_preedit(alg_widget widget, char* buf, int32_t cap);` |
| `algui_rich_text_insert` | `ALG_API void ALG_CALL algui_rich_text_insert(alg_widget widget, const char* text_utf8);` |
| `algui_rich_text_insert_image` | `ALG_API int32_t ALG_CALL algui_rich_text_insert_image(alg_widget widget, const void* encoded, size_t size, float width, float height);` |
| `algui_rich_text_insert_paragraph` | `ALG_API void ALG_CALL algui_rich_text_insert_paragraph(alg_widget widget);` |
| `algui_rich_text_insert_rtf` | `ALG_API int32_t ALG_CALL algui_rich_text_insert_rtf(alg_widget widget, const char* rtf, size_t rtf_size);` |
| `algui_rich_text_length` | `ALG_API int32_t ALG_CALL algui_rich_text_length(alg_widget widget);` |
| `algui_rich_text_line_count` | `ALG_API int32_t ALG_CALL algui_rich_text_line_count(alg_widget widget);` |
| `algui_rich_text_measure` | `ALG_API int32_t ALG_CALL algui_rich_text_measure(alg_widget widget, alg_size* out);` |
| `algui_rich_text_paste` | `ALG_API int32_t ALG_CALL algui_rich_text_paste(alg_widget widget);` |
| `algui_rich_text_range_get_format` | `ALG_API int32_t ALG_CALL algui_rich_text_range_get_format(alg_widget widget, int32_t from, int32_t to, alg_rich_format* out);` |
| `algui_rich_text_range_get_para_format` | `ALG_API int32_t ALG_CALL algui_rich_text_range_get_para_format(alg_widget widget, int32_t from, alg_rich_para_format* out);` |
| `algui_rich_text_range_get_text` | `ALG_API int32_t ALG_CALL algui_rich_text_range_get_text(alg_widget widget, int32_t from, int32_t to, char* buf, int32_t cap);` |
| `algui_rich_text_range_set_align` | `ALG_API int32_t ALG_CALL algui_rich_text_range_set_align(alg_widget widget, int32_t from, int32_t to, int32_t align);` |
| `algui_rich_text_range_set_format` | `ALG_API int32_t ALG_CALL algui_rich_text_range_set_format(alg_widget widget, int32_t from, int32_t to, const alg_rich_format_patch* fmt, int32_t* out_from, int32_t* out_to);` |
| `algui_rich_text_readonly` | `ALG_API int32_t ALG_CALL algui_rich_text_readonly(alg_widget widget);` |
| `algui_rich_text_redo` | `ALG_API int32_t ALG_CALL algui_rich_text_redo(alg_widget widget);` |
| `algui_rich_text_revision` | `ALG_API uint32_t ALG_CALL algui_rich_text_revision(alg_widget widget);` |
| `algui_rich_text_select_all` | `ALG_API void ALG_CALL algui_rich_text_select_all(alg_widget widget);` |
| `algui_rich_text_selection` | `ALG_API void ALG_CALL algui_rich_text_selection(alg_widget widget, int32_t* out_anchor, int32_t* out_caret);` |
| `algui_rich_text_serialize` | `ALG_API int32_t ALG_CALL algui_rich_text_serialize(alg_widget widget, char* buf, int32_t cap);` |
| `algui_rich_text_set_caret` | `ALG_API void ALG_CALL algui_rich_text_set_caret(alg_widget widget, int32_t pos);` |
| `algui_rich_text_set_readonly` | `ALG_API void ALG_CALL algui_rich_text_set_readonly(alg_widget widget, int32_t on);` |
| `algui_rich_text_set_selection` | `ALG_API void ALG_CALL algui_rich_text_set_selection(alg_widget widget, int32_t cp_min, int32_t cp_max);` |
| `algui_rich_text_set_text` | `ALG_API void ALG_CALL algui_rich_text_set_text(alg_widget widget, const char* text_utf8);` |
| `algui_rich_text_sync` | `ALG_API void ALG_CALL algui_rich_text_sync(alg_widget widget);` |
| `algui_rich_text_undo` | `ALG_API int32_t ALG_CALL algui_rich_text_undo(alg_widget widget);` |
| `algui_rich_text_url_at` | `ALG_API int32_t ALG_CALL algui_rich_text_url_at(alg_widget widget, int32_t pos, int32_t* out_start, int32_t* out_end);` |
| `algui_rich_text_url_count` | `ALG_API int32_t ALG_CALL algui_rich_text_url_count(alg_widget widget);` |
| `algui_rich_text_url_enum` | `ALG_API int32_t ALG_CALL algui_rich_text_url_enum(alg_widget widget, int32_t index, int32_t* out_start, int32_t* out_end);` |

## `algui_scroll.h`

### scroll（4）

| 函数 | 原型 |
|---|---|
| `algui_scroll_view_content_height` | `ALG_API float ALG_CALL algui_scroll_view_content_height(alg_widget widget);` |
| `algui_scroll_view_offset` | `ALG_API float ALG_CALL algui_scroll_view_offset(alg_widget widget);` |
| `algui_scroll_view_scroll_to` | `ALG_API int ALG_CALL algui_scroll_view_scroll_to(alg_widget widget, alg_widget child);` |
| `algui_scroll_view_set_offset` | `ALG_API void ALG_CALL algui_scroll_view_set_offset(alg_widget widget, float offset);` |

### scrollbar（8）

| 函数 | 原型 |
|---|---|
| `algui_scrollbar_from_host` | `ALG_API alg_widget ALG_CALL algui_scrollbar_from_host(alg_widget host, int vertical);` |
| `algui_scrollbar_on_change` | `ALG_API void ALG_CALL algui_scrollbar_on_change(alg_widget bar, algui_scrollbar_change_fn fn, void* user);` |
| `algui_scrollbar_on_draw` | `ALG_API void ALG_CALL algui_scrollbar_on_draw(alg_widget bar, algui_scrollbar_draw_fn fn, void* user);` |
| `algui_scrollbar_set_range` | `ALG_API void ALG_CALL algui_scrollbar_set_range(alg_widget bar, float maximum, float page, float step);` |
| `algui_scrollbar_set_value` | `ALG_API void ALG_CALL algui_scrollbar_set_value(alg_widget bar, float value);` |
| `algui_scrollbar_set_vertical` | `ALG_API void ALG_CALL algui_scrollbar_set_vertical(alg_widget bar, int vertical);` |
| `algui_scrollbar_state` | `ALG_API int ALG_CALL algui_scrollbar_state(alg_widget widget, int vertical, alg_scrollbar_state* out);` |
| `algui_scrollbar_value` | `ALG_API float ALG_CALL algui_scrollbar_value(alg_widget bar);` |

## `algui_transfer.h`

### clipboard（2）

| 函数 | 原型 |
|---|---|
| `alg_clipboard_get_data` | `ALG_API int32_t ALG_CALL alg_clipboard_get_data(alg_window window, const char* mime, void* buf, int32_t cap);` |
| `alg_clipboard_set_data` | `ALG_API int32_t ALG_CALL alg_clipboard_set_data(alg_window window, const alg_clipboard_item* items, int32_t count);` |

### window（1）

| 函数 | 原型 |
|---|---|
| `alg_window_set_drop_files_handler` | `ALG_API int32_t ALG_CALL alg_window_set_drop_files_handler(alg_window window, alg_drop_files_fn fn, void* user);` |

## `algui_tree.h`

### tree（54）

| 函数 | 原型 |
|---|---|
| `algui_tree_begin_update` | `ALG_API void ALG_CALL algui_tree_begin_update(alg_widget widget);` |
| `algui_tree_check_rect` | `ALG_API int32_t ALG_CALL algui_tree_check_rect(alg_widget widget, int32_t id, alg_rect* out_rect);` |
| `algui_tree_child_at` | `ALG_API int32_t ALG_CALL algui_tree_child_at(alg_widget widget, int32_t id, int32_t index);` |
| `algui_tree_child_count` | `ALG_API int32_t ALG_CALL algui_tree_child_count(alg_widget widget, int32_t id);` |
| `algui_tree_clear` | `ALG_API void ALG_CALL algui_tree_clear(alg_widget widget);` |
| `algui_tree_collapse_all` | `ALG_API void ALG_CALL algui_tree_collapse_all(alg_widget widget);` |
| `algui_tree_content_height` | `ALG_API float ALG_CALL algui_tree_content_height(alg_widget widget);` |
| `algui_tree_content_width` | `ALG_API float ALG_CALL algui_tree_content_width(alg_widget widget);` |
| `algui_tree_end_update` | `ALG_API void ALG_CALL algui_tree_end_update(alg_widget widget);` |
| `algui_tree_ensure_visible` | `ALG_API void ALG_CALL algui_tree_ensure_visible(alg_widget widget, int32_t id);` |
| `algui_tree_expand` | `ALG_API int32_t ALG_CALL algui_tree_expand(alg_widget widget, int32_t id, int32_t expand);` |
| `algui_tree_expand_all` | `ALG_API void ALG_CALL algui_tree_expand_all(alg_widget widget);` |
| `algui_tree_expand_rect` | `ALG_API int32_t ALG_CALL algui_tree_expand_rect(alg_widget widget, int32_t id, alg_rect* out_rect);` |
| `algui_tree_first` | `ALG_API int32_t ALG_CALL algui_tree_first(alg_widget widget);` |
| `algui_tree_has_children` | `ALG_API int32_t ALG_CALL algui_tree_has_children(alg_widget widget, int32_t id);` |
| `algui_tree_hit_test` | `ALG_API int32_t ALG_CALL algui_tree_hit_test(alg_widget widget, float x, float y);` |
| `algui_tree_insert` | `ALG_API int32_t ALG_CALL algui_tree_insert(alg_widget widget, int32_t parent_id, int32_t index);` |
| `algui_tree_is_expanded` | `ALG_API int32_t ALG_CALL algui_tree_is_expanded(alg_widget widget, int32_t id);` |
| `algui_tree_is_visible` | `ALG_API int32_t ALG_CALL algui_tree_is_visible(alg_widget widget, int32_t id);` |
| `algui_tree_next_sibling` | `ALG_API int32_t ALG_CALL algui_tree_next_sibling(alg_widget widget, int32_t id);` |
| `algui_tree_node_check` | `ALG_API int32_t ALG_CALL algui_tree_node_check(alg_widget widget, int32_t id);` |
| `algui_tree_node_count` | `ALG_API int32_t ALG_CALL algui_tree_node_count(alg_widget widget);` |
| `algui_tree_node_data` | `ALG_API void* ALG_CALL algui_tree_node_data(alg_widget widget, int32_t id);` |
| `algui_tree_node_depth` | `ALG_API int32_t ALG_CALL algui_tree_node_depth(alg_widget widget, int32_t id);` |
| `algui_tree_node_flags` | `ALG_API int32_t ALG_CALL algui_tree_node_flags(alg_widget widget, int32_t id);` |
| `algui_tree_node_icon` | `ALG_API alg_image ALG_CALL algui_tree_node_icon(alg_widget widget, int32_t id);` |
| `algui_tree_node_icon_state` | `ALG_API alg_image ALG_CALL algui_tree_node_icon_state(alg_widget widget, int32_t id, int32_t state);` |
| `algui_tree_node_rect` | `ALG_API int32_t ALG_CALL algui_tree_node_rect(alg_widget widget, int32_t id, alg_rect* out_rect);` |
| `algui_tree_node_text` | `ALG_API const char* ALG_CALL algui_tree_node_text(alg_widget widget, int32_t id);` |
| `algui_tree_notify` | `ALG_API void ALG_CALL algui_tree_notify(alg_widget widget);` |
| `algui_tree_on_activate` | `ALG_API void ALG_CALL algui_tree_on_activate(alg_widget widget, algui_tree_activate_fn fn, void* user);` |
| `algui_tree_on_context_menu` | `ALG_API void ALG_CALL algui_tree_on_context_menu(alg_widget widget, algui_tree_context_fn fn, void* user);` |
| `algui_tree_on_double_click` | `ALG_API void ALG_CALL algui_tree_on_double_click(alg_widget widget, algui_tree_activate_fn fn, void* user);` |
| `algui_tree_on_draw_row` | `ALG_API void ALG_CALL algui_tree_on_draw_row(alg_widget widget, algui_tree_draw_row_fn fn, void* user);` |
| `algui_tree_on_expand` | `ALG_API void ALG_CALL algui_tree_on_expand(alg_widget widget, algui_tree_expand_fn fn, void* user);` |
| `algui_tree_on_select` | `ALG_API void ALG_CALL algui_tree_on_select(alg_widget widget, algui_tree_select_fn fn, void* user);` |
| `algui_tree_parent` | `ALG_API int32_t ALG_CALL algui_tree_parent(alg_widget widget, int32_t id);` |
| `algui_tree_prev_sibling` | `ALG_API int32_t ALG_CALL algui_tree_prev_sibling(alg_widget widget, int32_t id);` |
| `algui_tree_remove` | `ALG_API int32_t ALG_CALL algui_tree_remove(alg_widget widget, int32_t id);` |
| `algui_tree_scroll` | `ALG_API float ALG_CALL algui_tree_scroll(alg_widget widget);` |
| `algui_tree_scroll_x` | `ALG_API float ALG_CALL algui_tree_scroll_x(alg_widget widget);` |
| `algui_tree_selected` | `ALG_API int32_t ALG_CALL algui_tree_selected(alg_widget widget);` |
| `algui_tree_set_model` | `ALG_API void ALG_CALL algui_tree_set_model(alg_widget widget, const alg_item_model* model);` |
| `algui_tree_set_node_check` | `ALG_API void ALG_CALL algui_tree_set_node_check(alg_widget widget, int32_t id, int32_t checked, int32_t cascade);` |
| `algui_tree_set_node_data` | `ALG_API void ALG_CALL algui_tree_set_node_data(alg_widget widget, int32_t id, void* data);` |
| `algui_tree_set_node_flags` | `ALG_API void ALG_CALL algui_tree_set_node_flags(alg_widget widget, int32_t id, int32_t flags);` |
| `algui_tree_set_node_icon` | `ALG_API void ALG_CALL algui_tree_set_node_icon(alg_widget widget, int32_t id, alg_image icon);` |
| `algui_tree_set_node_icon_state` | `ALG_API void ALG_CALL algui_tree_set_node_icon_state(alg_widget widget, int32_t id, int32_t state, alg_image icon);` |
| `algui_tree_set_node_text` | `ALG_API void ALG_CALL algui_tree_set_node_text(alg_widget widget, int32_t id, const char* text_utf8);` |
| `algui_tree_set_scroll` | `ALG_API void ALG_CALL algui_tree_set_scroll(alg_widget widget, float y);` |
| `algui_tree_set_scroll_x` | `ALG_API void ALG_CALL algui_tree_set_scroll_x(alg_widget widget, float x);` |
| `algui_tree_set_selected` | `ALG_API void ALG_CALL algui_tree_set_selected(alg_widget widget, int32_t id);` |
| `algui_tree_visible_count` | `ALG_API int32_t ALG_CALL algui_tree_visible_count(alg_widget widget);` |
| `algui_tree_visible_ids` | `ALG_API int32_t ALG_CALL algui_tree_visible_ids(alg_widget widget, int32_t* out_ids, int32_t cap);` |

## `algui_visual.h`

### circle（6）

| 函数 | 原型 |
|---|---|
| `algui_circle_progress_create` | `ALG_API alg_widget ALG_CALL algui_circle_progress_create(alg_widget parent, const alg_rect* rect);` |
| `algui_circle_progress_on_change` | `ALG_API void ALG_CALL algui_circle_progress_on_change(alg_widget widget, algui_circle_progress_value_fn fn, void* user);` |
| `algui_circle_progress_range` | `ALG_API float ALG_CALL algui_circle_progress_range(alg_widget widget);` |
| `algui_circle_progress_set` | `ALG_API void ALG_CALL algui_circle_progress_set(alg_widget widget, float value);` |
| `algui_circle_progress_set_range` | `ALG_API void ALG_CALL algui_circle_progress_set_range(alg_widget widget, float range);` |
| `algui_circle_progress_value` | `ALG_API float ALG_CALL algui_circle_progress_value(alg_widget widget);` |

### image（14）

| 函数 | 原型 |
|---|---|
| `algui_image_view_arrow_rect` | `ALG_API int32_t ALG_CALL algui_image_view_arrow_rect(alg_widget widget, int32_t which, alg_rect* out_rect);` |
| `algui_image_view_count` | `ALG_API int32_t ALG_CALL algui_image_view_count(alg_widget widget);` |
| `algui_image_view_create` | `ALG_API alg_widget ALG_CALL algui_image_view_create(alg_widget parent, const alg_rect* rect);` |
| `algui_image_view_dot_rect` | `ALG_API int32_t ALG_CALL algui_image_view_dot_rect(alg_widget widget, int32_t index, alg_rect* out_rect);` |
| `algui_image_view_hit` | `ALG_API int32_t ALG_CALL algui_image_view_hit(alg_widget widget, float x, float y);` |
| `algui_image_view_image` | `ALG_API alg_image ALG_CALL algui_image_view_image(alg_widget widget);` |
| `algui_image_view_image_rect` | `ALG_API int32_t ALG_CALL algui_image_view_image_rect(alg_widget widget, alg_rect* out_rect);` |
| `algui_image_view_index` | `ALG_API int32_t ALG_CALL algui_image_view_index(alg_widget widget);` |
| `algui_image_view_next` | `ALG_API void ALG_CALL algui_image_view_next(alg_widget widget);` |
| `algui_image_view_on_change` | `ALG_API void ALG_CALL algui_image_view_on_change(alg_widget widget, algui_image_view_change_fn fn, void* user);` |
| `algui_image_view_prev` | `ALG_API void ALG_CALL algui_image_view_prev(alg_widget widget);` |
| `algui_image_view_set` | `ALG_API void ALG_CALL algui_image_view_set(alg_widget widget, alg_image image);` |
| `algui_image_view_set_images` | `ALG_API int32_t ALG_CALL algui_image_view_set_images(alg_widget widget, alg_image const* images, int32_t n);` |
| `algui_image_view_set_index` | `ALG_API void ALG_CALL algui_image_view_set_index(alg_widget widget, int32_t index);` |

### line（11）

| 函数 | 原型 |
|---|---|
| `algui_line_chart_at` | `ALG_API float ALG_CALL algui_line_chart_at(alg_widget widget, int32_t index);` |
| `algui_line_chart_count` | `ALG_API int32_t ALG_CALL algui_line_chart_count(alg_widget widget);` |
| `algui_line_chart_create` | `ALG_API alg_widget ALG_CALL algui_line_chart_create(alg_widget parent, const alg_rect* rect);` |
| `algui_line_chart_max` | `ALG_API float ALG_CALL algui_line_chart_max(alg_widget widget);` |
| `algui_line_chart_min` | `ALG_API float ALG_CALL algui_line_chart_min(alg_widget widget);` |
| `algui_line_chart_on_change` | `ALG_API void ALG_CALL algui_line_chart_on_change(alg_widget widget, algui_line_chart_change_fn fn, void* user);` |
| `algui_line_chart_point_xy` | `ALG_API int32_t ALG_CALL algui_line_chart_point_xy(alg_widget widget, int32_t index, float* out_x, float* out_y);` |
| `algui_line_chart_set_range` | `ALG_API void ALG_CALL algui_line_chart_set_range(alg_widget widget, float vmin, float vmax);` |
| `algui_line_chart_set_show_points` | `ALG_API void ALG_CALL algui_line_chart_set_show_points(alg_widget widget, int32_t show);` |
| `algui_line_chart_set_values` | `ALG_API int32_t ALG_CALL algui_line_chart_set_values(alg_widget widget, const float* values, int32_t n);` |
| `algui_line_chart_show_points` | `ALG_API int32_t ALG_CALL algui_line_chart_show_points(alg_widget widget);` |

## `ALG_*` 常量

| 常量 | 值 |
|---|---|
| `ALG_ACCEL_ALT` | `(1u << 2)` |
| `ALG_ACCEL_CTRL` | `(1u << 1)` |
| `ALG_ACCEL_FALLBACK` | `(1u << 4)` |
| `ALG_ACCEL_SHIFT` | `(1u << 0)` |
| `ALG_CAP_COLOR_EMOJI` | `0x2u` |
| `ALG_CAP_DESKTOP` | `0x40u  /* 编入多屏、系统主题、托盘等桌面服务 */` |
| `ALG_CAP_DPI_AWARE` | `0x8u` |
| `ALG_CAP_GPU` | `0x1u` |
| `ALG_CAP_HOSTED` | `0x80u  /* 由宿主视图提供尺寸、轮询并读取 BGRA 帧 */` |
| `ALG_CAP_JPEG` | `0x20u  /* 能解码 JPEG */` |
| `ALG_CAP_PNG` | `0x10u  /* 能解码 PNG */` |
| `ALG_CAP_TIMERS` | `0x4u   /* 支持动画帧调度 */` |
| `ALG_FONT_FACE_BOLD` | `0x2u` |
| `ALG_FONT_FACE_BOLD_ITALIC` | `0x8u` |
| `ALG_FONT_FACE_ITALIC` | `0x4u` |
| `ALG_FONT_FACE_REGULAR` | `0x1u` |
| `ALG_FONT_TYPE_DEVICE` | `0x0002u  /* = DEVICE_FONTTYPE */` |
| `ALG_FONT_TYPE_PS_OPENTYPE` | `0x10000u /* = PS_OPENTYPE_FONTTYPE：CFF/PostScript 轮廓 */` |
| `ALG_FONT_TYPE_RASTER` | `0x0001u  /* = RASTER_FONTTYPE：位图字体，不可缩放 */` |
| `ALG_FONT_TYPE_TRUETYPE` | `0x0004u  /* = TRUETYPE_FONTTYPE */` |
| `ALG_FONT_TYPE_TT_OPENTYPE` | `0x20000u /* = TT_OPENTYPE_FONTTYPE */` |
| `ALG_FONT_TYPE_TYPE1` | `0x40000u /* = TYPE1_FONTTYPE */` |
| `ALG_IME_SYSTEM_DRAWN` | `0x1` |
| `ALG_MOUSE_BUTTON_LEFT` | `0x1u` |
| `ALG_MOUSE_BUTTON_MIDDLE` | `0x4u` |
| `ALG_MOUSE_BUTTON_RIGHT` | `0x2u` |
| `ALG_STYLE_ANY_STATE` | `(-1)          /* 该值对所有状态生效；具体状态项优先 */` |
| `ALG_STYLE_BACKGROUND` | `"background-color"` |
| `ALG_STYLE_BACKGROUND_IMAGE` | `"background-image"` |
| `ALG_STYLE_BG_ANIM_FPS` | `"bg-anim-fps"    /* 数：逐帧背景动画帧率（默认 12 fps） */` |
| `ALG_STYLE_BG_ANIM_FRAMES` | `"bg-anim-frames" /* 数：横向精灵图帧数（>=2 启用逐帧动画） */` |
| `ALG_STYLE_BG_ANIM_MODE` | `"bg-anim-mode"   /* 串："loop" / "once" / "hover-pingpong" */` |
| `ALG_STYLE_BORDER_COLOR` | `"border-color"` |
| `ALG_STYLE_BORDER_GLOW` | `"border-glow"     /* 数：边框外辉光高斯半径（px，0 = 关闭） */` |
| `ALG_STYLE_BORDER_GRADIENT` | `"border-gradient" /* 串：linear([角度,] 色1, 色2...) 或 sweep([角度,] 色1, 色2...) */` |
| `ALG_STYLE_BORDER_RADIUS` | `"border-radius"` |
| `ALG_STYLE_BORDER_SPIN` | `"border-spin"     /* 数：流光/渐变边框旋转速度（度/秒，0 = 静止） */` |
| `ALG_STYLE_BORDER_WIDTH` | `"border-width"` |
| `ALG_STYLE_FONT_FAMILY` | `"font-family"     /* 串：字体族（UTF-8） */` |
| `ALG_STYLE_FONT_ITALIC` | `"font-italic"     /* 数：非 0 = 斜体 */` |
| `ALG_STYLE_FONT_SIZE` | `"font-size"` |
| `ALG_STYLE_FONT_WEIGHT` | `"font-weight"     /* 数：400 常规 / 600 半粗 / 700 粗 */` |
| `ALG_STYLE_GRADIENT_AXIS` | `"gradient-axis"    /* 0 = 纵向，非 0 = 横向 */` |
| `ALG_STYLE_GRADIENT_END` | `"gradient-end"` |
| `ALG_STYLE_GRADIENT_START` | `"gradient-start"` |
| `ALG_STYLE_PADDING_X` | `"padding-x"` |
| `ALG_STYLE_PADDING_Y` | `"padding-y"` |
| `ALG_STYLE_PRESS_DURATION` | `"press-duration" /* 按钮触摸释放的过渡毫秒数，默认 110，0 立即复原 */` |
| `ALG_STYLE_PRESS_OFFSET_X` | `"press-offset-x"` |
| `ALG_STYLE_PRESS_OFFSET_Y` | `"press-offset-y"` |
| `ALG_STYLE_TEXT_COLOR` | `"color"` |
| `ALG_STYLE_TEXT_ELLIPSIS` | `"text-ellipsis"   /* 数：非 0 = 超出可用宽度就省略号 */` |
| `ALG_WCF_EXPLICIT_CURSOR` | `0x4u  /* 光标查询返回 0 指定箭头，返回 -1 留给父控件 */` |
| `ALG_WCF_FOCUSABLE` | `0x2u   /* 可聚焦（Tab 导航 + 收键盘） */` |
| `ALG_WCF_INTERACTIVE` | `0x1u   /* 参与鼠标命中 */` |
| `ALG_WCF_PRESS_PREVIEW` | `0x8u` |
| `ALG_WINDOW_FIXED_SIZE` | `0x8u` |
| `ALG_WINDOW_FRAMELESS` | `0x2u` |
| `ALG_WINDOW_MODAL` | `0x10u` |
| `ALG_WINDOW_POPUP` | `0x4u` |
| `ALG_WINDOW_RESIZABLE` | `0x1u` |
| `ALG_WINDOW_TOUCH_INPUT` | `0x20u` |
| `ALG_CONSOLE_ERROR` | `3` |
| `ALG_CONSOLE_INFO` | `1` |
| `ALG_CONSOLE_NORMAL` | `0   /* 常态（用控件的 `text-color`） */` |
| `ALG_CONSOLE_SIDE_LEFT` | `0   /* 对端（左对齐气泡） */` |
| `ALG_CONSOLE_SIDE_RIGHT` | `1   /* 自己（右对齐气泡） */` |
| `ALG_CONSOLE_WARN` | `2` |
| `ALG_FONT_APPLY` | `0x0002u /* = CF_APPLY：显示「应用」按钮 */` |
| `ALG_FONT_CHINESE_SIZE` | `0x0100u` |
| `ALG_FONT_EFFECTS` | `0x0001u /* = CF_EFFECTS：显示「效果」组（删除线/下划线/颜色） */` |
| `ALG_FONT_LIMIT_SIZE` | `0x0008u /* = CF_LIMITSIZE：字号夹在 [size_min, size_max] */` |
| `ALG_FONT_NOSIMULATIONS` | `0x0010u /* = CF_NOSIMULATIONS：不合成该族缺失的字形 */` |
| `ALG_FONT_NO_FACE_SEL` | `0x0020u /* = CF_NOFACESEL：输出，字体名不在列表里 */` |
| `ALG_FONT_NO_SIZE_SEL` | `0x0080u /* = CF_NOSIZESEL：输出，字号没选中（用缺省 10 点） */` |
| `ALG_FONT_NO_STYLE_SEL` | `0x0040u /* = CF_NOSTYLESEL：输出，字形没选中 */` |
| `ALG_FONT_SHOWHELP` | `0x0004u /* = CF_SHOWHELP：显示「帮助」按钮 */` |
| `ALG_FR_DIALOGTERM` | `0x00000040u /* 输出动作：对话框关闭/取消 */` |
| `ALG_FR_DOWN` | `0x00000001u /* 向下查找（未置 = 向上） */` |
| `ALG_FR_FINDNEXT` | `0x00000008u /* 输出动作：查找下一个 */` |
| `ALG_FR_HIDEMATCHCASE` | `0x00008000u /* 隐藏并禁用「区分大小写」 */` |
| `ALG_FR_HIDEUPDOWN` | `0x00004000u /* 隐藏并禁用方向单选组 */` |
| `ALG_FR_HIDEWHOLEWORD` | `0x00010000u /* 隐藏并禁用「全字匹配」 */` |
| `ALG_FR_MATCHCASE` | `0x00000004u /* 区分大小写 */` |
| `ALG_FR_NOMATCHCASE` | `0x00000800u /* 禁用「区分大小写」 */` |
| `ALG_FR_NOUPDOWN` | `0x00000400u /* 禁用方向单选组 */` |
| `ALG_FR_NOWHOLEWORD` | `0x00001000u /* 禁用「全字匹配」 */` |
| `ALG_FR_REPLACE` | `0x00000010u /* 输出动作：替换 */` |
| `ALG_FR_REPLACEALL` | `0x00000020u /* 输出动作：全部替换 */` |
| `ALG_FR_SHOWHELP` | `0x00000080u /* 显示「帮助」按钮 */` |
| `ALG_FR_WHOLEWORD` | `0x00000002u /* 全字匹配 */` |
| `ALG_MDLG_BUTTON_CANCEL` | `0x0010` |
| `ALG_MDLG_BUTTON_CLOSE` | `0x0020` |
| `ALG_MDLG_BUTTON_NO` | `0x0004` |
| `ALG_MDLG_BUTTON_OK` | `0x0001` |
| `ALG_MDLG_BUTTON_RETRY` | `0x0008` |
| `ALG_MDLG_BUTTON_YES` | `0x0002` |
| `ALG_MDLG_EVENT_BUTTON_CLICKED` | `1  /* 点了按钮：`value` = button_id */` |
| `ALG_MDLG_EVENT_EXPANDO_BUTTON_CLICKED` | `3  /* 展开/收起（不关）：`value` = 新展开态 */` |
| `ALG_MDLG_EVENT_HYPERLINK_CLICKED` | `5  /* 正文链接被激活（不关）：`value` = 链接下标 */` |
| `ALG_MDLG_EVENT_NAVIGATED` | `4  /* 单选项变了（不关）：`value` = 新下标 */` |
| `ALG_MDLG_EVENT_VERIFICATION_CLICKED` | `2  /* 勾选项翻转（不关）：`value` = 新勾选态 */` |
| `ALG_OFN_ALLOWMULTISELECT` | `0x00000200u /* 允许列表多选（打开模式） */` |
| `ALG_OFN_CREATEPROMPT` | `0x00002000u /* 打开不存在文件时内联提示创建 */` |
| `ALG_OFN_EXTENSIONDIFFERENT` | `0x00000400u /* 输出位：最终扩展名不同于 default_ext_utf8 */` |
| `ALG_OFN_FILEMUSTEXIST` | `0x00001000u /* 打开目标文件必须存在（隐含 PATHMUSTEXIST） */` |
| `ALG_OFN_HIDEREADONLY` | `0x00000004u /* 隐藏只读复选框 */` |
| `ALG_OFN_NOPLACESBAR` | `0x00010000u /* 隐藏左侧 Places 快捷栏（OFN_EX_NOPLACESBAR） */` |
| `ALG_OFN_NOVALIDATE` | `0x00000100u /* 跳过路径/文件存在性检查 */` |
| `ALG_OFN_OVERWRITEPROMPT` | `0x00000002u /* 保存覆盖已有文件时内联确认 */` |
| `ALG_OFN_PATHMUSTEXIST` | `0x00000800u /* 目标目录必须存在 */` |
| `ALG_OFN_READONLY` | `0x00000001u /* 勾选/返回以只读方式打开 */` |
| `ALG_HOST_API_VERSION` | `2u` |
| `ALG_LIST_CELL_CHECKBOX` | `2` |
| `ALG_LIST_CELL_ICON` | `1` |
| `ALG_LIST_CELL_TEXT` | `0` |
| `ALG_LIST_COL_READONLY` | `0x4` |
| `ALG_LIST_COL_RESIZABLE` | `0x2   /* 可拖拽改宽 */` |
| `ALG_LIST_COL_SORTABLE` | `0x1   /* 点标题可排序 */` |
| `ALG_LIST_EDIT_CHECK` | `4   /* 复选框：不用子控件，点击即翻 + 直接提交 */` |
| `ALG_LIST_EDIT_CHOICE` | `2   /* algui.combo_box（下拉选项按列给一次） */` |
| `ALG_LIST_EDIT_COLOR` | `5   /* 色块与取色器 */` |
| `ALG_LIST_EDIT_DATE` | `3   /* algui.date_box（点开是月历） */` |
| `ALG_LIST_EDIT_NONE` | `0   /* 按 CELL_* 推断 */` |
| `ALG_LIST_EDIT_TEXT` | `1   /* algui.edit_box */` |
| `ALG_LIST_SEL_EXTENDED` | `2` |
| `ALG_LIST_SEL_MULTI` | `1` |
| `ALG_LIST_SEL_SINGLE` | `0` |
| `ALG_CLASS_META_CONTAINER` | `(1u << 0) /* 容器控件（可包含子组件） */` |
| `ALG_CLASS_META_DESIGNABLE` | `(1u << 1) /* 可在可视化设计器组件箱列出与拖放 */` |
| `ALG_EVENT_MAX_ARGS` | `12` |
| `ALG_PROP_FLAG_DESIGN_ONLY` | `(1u << 1) /* 仅设计时/JSON 结构字段（如 name / class / layout） */` |
| `ALG_PROP_FLAG_GROUP_START` | `(1u << 3) /* 属性面板在此项前插入分组线 */` |
| `ALG_PROP_FLAG_READONLY` | `(1u << 0)` |
| `ALG_PROP_FLAG_STYLE` | `(1u << 2) /* 映射到控件 CSS / 样式属性 */` |
| `ALG_MIME_DIB` | `"image/x-dib"` |
| `ALG_MIME_FILES` | `"application/x-algui-files"` |
| `ALG_MIME_HTML` | `"text/html"` |
| `ALG_MIME_PNG` | `"image/png"` |
| `ALG_MIME_RTF` | `"text/rtf"` |
| `ALG_MIME_TEXT` | `"text/plain"` |

