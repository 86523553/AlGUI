// 各控件负责定义自己的类和事件处理函数，扩展模块按顺序注册。
#pragma once
#include <algui/algui.h>

#include <cstdint>

int32_t algui_scrollbar_register(alg_engine engine);
int32_t algui_page_host_register(alg_engine engine);
struct alg_rect;
namespace algui::extras { struct Viewport; }

void algui_caption_tooltip_update(alg_widget target, const char* text, bool dismiss);
void algui_tooltip_update_part(alg_widget target, const char* text, const alg_rect* anchor_rect);

/// 注册 algui.group_box（分组框）。返回 1 = 成功，0 = 失败（重名等）。
int32_t algui_group_box_register_self(alg_engine engine);

/// 注册 algui.progress_bar（进度条）。
int32_t algui_progress_bar_register_self(alg_engine engine);

/// 注册 ALGUI_CLASS_SWITCH。
int32_t algui_switch_ctl_register_self(alg_engine engine);

/// 注册 ALGUI_CLASS_SLIDER。
int32_t algui_slider_ctl_register_self(alg_engine engine);

/// 注册 ALGUI_CLASS_CHECK_BOX。
int32_t algui_check_box_ctl_register_self(alg_engine engine);

/// 注册 ALGUI_CLASS_RADIO。
int32_t algui_radio_ctl_register_self(alg_engine engine);

/// 注册 ALGUI_CLASS_TOAST。
int32_t algui_toast_ctl_register_self(alg_engine engine);

/// 注册 ALGUI_CLASS_SPINNER。
int32_t algui_spinner_ctl_register_self(alg_engine engine);

/// 注册 ALGUI_CLASS_SEGMENTED。
int32_t algui_segmented_ctl_register_self(alg_engine engine);

/// 注册 ALGUI_CLASS_OVERLAY。
int32_t algui_overlay_ctl_register_self(alg_engine engine);

/// 选项卡的布局落定入口（分发器按 kTabMagic 路由到这里；
/// 这样分发器就不必看见 TabState / tab_settle）。
int32_t algui_tab_settle_self(alg_widget widget);

/// 注册 ALGUI_CLASS_TAB。
int32_t algui_tab_ctl_register_self(alg_engine engine);

/// 注册 kPopupClass。
int32_t algui_popup_ctl_register_self(alg_engine engine);

/// 注册 ALGUI_CLASS_TOOLBAR。
int32_t algui_bar_ctl_register_self_0(alg_engine engine);

/// 注册 ALGUI_CLASS_STATUSBAR。
int32_t algui_bar_ctl_register_self_1(alg_engine engine);

/// 注册 kMenuClass。
int32_t algui_menu_ctl_register_self_0(alg_engine engine);

/// 注册 kMenuBarClass。
int32_t algui_menu_ctl_register_self_1(alg_engine engine);

/// 注册 ALGUI_CLASS_COMBO_BOX。
int32_t algui_combo_ctl_register_self(alg_engine engine);

/// 注册 ALGUI_CLASS_ICON_BUTTON。
int32_t algui_icon_image_button_ctl_register_self_0(alg_engine engine);

/// 注册 ALGUI_CLASS_IMAGE_BUTTON。
int32_t algui_icon_image_button_ctl_register_self_1(alg_engine engine);

/// 注册 ALGUI_CLASS_TOOLTIP。
int32_t algui_tooltip_ctl_register_self(alg_engine engine);

/// 注册 ALGUI_CLASS_HYPERLINK。
int32_t algui_hyperlink_ctl_register_self(alg_engine engine);

/// 注册 ALGUI_CLASS_ACCORDION。
int32_t algui_accordion_ctl_register_self(alg_engine engine);

/// 注册 ALGUI_CLASS_ROLL_MENU 及供 algui_scrollbar_state 复用的视口查询。
int32_t algui_roll_menu_ctl_register_self(alg_engine engine);
bool algui_roll_menu_viewport_info(alg_widget widget, algui::extras::Viewport* out_vp,
                                   alg_rect* out_bar_body, bool* out_needs_v);

/// 注册 ALGUI_CLASS_MESSAGE_DIALOG。
int32_t algui_message_dialog_ctl_register_self(alg_engine engine);

/// 布局家族（column/row/grid/scroll_view）的落定入口：
/// 分发器 algui_layout_apply 对未知 magic 调它；它自己按 magic 分派，
/// 不是布局容器就返回 0（此时分发器直接 return，不重绘）。
int32_t algui_layout_settle_self(alg_widget widget);

/// 注册 ALGUI_CLASS_SCROLL_VIEW。
int32_t algui_layout_ctl_register_self_0(alg_engine engine);

/// 注册 ALGUI_CLASS_COLUMN。
int32_t algui_layout_ctl_register_self_1(alg_engine engine);

/// 注册 ALGUI_CLASS_ROW。
int32_t algui_layout_ctl_register_self_2(alg_engine engine);

/// 注册 ALGUI_CLASS_GRID。
int32_t algui_layout_ctl_register_self_3(alg_engine engine);

/// 注册 ALGUI_CLASS_ANCHOR（四边锚定 / 百分比 / 枢轴居中定位容器）。
int32_t algui_layout_ctl_register_self_4(alg_engine engine);

/// 注册 ALGUI_CLASS_SPLITTER。
int32_t algui_splitter_settle_self(alg_widget widget);
int32_t algui_splitter_ctl_register_self(alg_engine engine);

/// 注册 ALGUI_CLASS_LIST_VIEW。
int32_t algui_list_view_ctl_register_self(alg_engine engine);

/// 注册 ALGUI_CLASS_TREE。
int32_t algui_tree_ctl_register_self(alg_engine engine);

int32_t algui_number_box_ctl_register_self(alg_engine engine);

int32_t algui_hotkey_box_ctl_register_self(alg_engine engine);

int32_t algui_ip_address_ctl_register_self(alg_engine engine);

/// 注册 ALGUI_CLASS_CIRCLE_PROGRESS / ALGUI_CLASS_LINE_CHART（图表两件）。
int32_t algui_circle_progress_ctl_register_self(alg_engine engine);
int32_t algui_line_chart_ctl_register_self(alg_engine engine);

/// 注册 ALGUI_CLASS_IMAGE_VIEW（图片预览/轮播）。
int32_t algui_image_view_ctl_register_self(alg_engine engine);

int32_t algui_font_dialog_ctl_register_self(alg_engine engine);

int32_t algui_code_editor_register(alg_engine engine);
int32_t algui_mdi_ctl_register_self(alg_engine engine);
int32_t algui_dock_settle_self(alg_widget widget);
int32_t algui_dock_ctl_register_self(alg_engine engine);
int32_t algui_property_grid_ctl_register_self(alg_engine engine);
int32_t algui_find_replace_ctl_register_self(alg_engine engine);
int32_t algui_file_dialog_ctl_register_self(alg_engine engine);

/* 办公/设计器级扩展控件（13 个类） */
int32_t algui_slash_table_ctl_register_self(alg_engine engine);
int32_t algui_ruler_ctl_register_self(alg_engine engine);
int32_t algui_cell_tip_ctl_register_self(alg_engine engine);
int32_t algui_scroll_badge_ctl_register_self(alg_engine engine);
int32_t algui_matrix_picker_ctl_register_self(alg_engine engine);
int32_t algui_style_picker_ctl_register_self(alg_engine engine);
int32_t algui_split_button_ctl_register_self(alg_engine engine);
int32_t algui_pie_chart_ctl_register_self(alg_engine engine);
int32_t algui_bar_chart_ctl_register_self(alg_engine engine);
int32_t algui_vector_canvas_ctl_register_self(alg_engine engine);
int32_t algui_sheet_tabs_ctl_register_self(alg_engine engine);
int32_t algui_art_text_ctl_register_self(alg_engine engine);
int32_t algui_seal_stamp_ctl_register_self(alg_engine engine);
int32_t algui_paint_box_ctl_register_self(alg_engine engine);

/// 注册月历与日期选择框（含农历派生类）。
int32_t algui_calendar_ctl_register_self(alg_engine engine);

/// 注册色板与取色器。
int32_t algui_color_ctl_register_self(alg_engine engine);

/// 注册控制台。
int32_t algui_console_ctl_register_self(alg_engine engine);
