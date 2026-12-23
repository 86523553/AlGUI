// 扩展控件注册表与顶层布局入口。
#include <algui/algui.h>
#include <algui/algui_extras.h>

#include "extras_components.h"
#include "shared/scroll_layer.h"

namespace {

void resync_scroll_views_post(alg_widget widget) {
    if (widget == 0) return;
    const int32_t count = alg_widget_child_count(widget);
    for (int32_t i = 0; i < count; ++i) {
        resync_scroll_views_post(alg_widget_child_at(widget, i));
    }
    void* raw = alg_widget_user_data(widget);
    if (raw != nullptr && *static_cast<const uint32_t*>(raw) == kScrollMagic) {
        algui_layout_settle_self(widget);
    }
}

} // namespace

extern "C" {

int32_t ALG_CALL algui_extras_register(alg_engine engine) {
    if (engine == 0) return 0;
    int32_t registered = algui_scrollbar_register(engine);
    registered += algui_code_editor_register(engine);
    if (algui_icon_image_button_ctl_register_self_0(engine)) {
        ++registered;
    }
    if (algui_accordion_ctl_register_self(engine)) {
        ++registered;
    }
    if (algui_hyperlink_ctl_register_self(engine)) {
        ++registered;
    }
    if (algui_message_dialog_ctl_register_self(engine)) {
        ++registered;
    }
    if (algui_tooltip_ctl_register_self(engine)) {
        ++registered;
    }
    if (algui_icon_image_button_ctl_register_self_1(engine)) {
        ++registered;
    }
    // 编辑框由内核注册。
    if (algui_check_box_ctl_register_self(engine)) {
        ++registered;
    }
    if (algui_radio_ctl_register_self(engine)) {
        ++registered;
    }
    if (algui_switch_ctl_register_self(engine)) {
        ++registered;
    }
    if (algui_progress_bar_register_self(engine)) {
        ++registered;
    }
    if (algui_slider_ctl_register_self(engine)) {
        ++registered;
    }
    if (algui_group_box_register_self(engine)) {
        ++registered;
    }
    // 布局容器裁剪子控件，滚动区域还参与命中。
    if (algui_layout_ctl_register_self_0(engine)) {
        ++registered;
    }
    if (algui_layout_ctl_register_self_1(engine)) {
        ++registered;
    }
    if (algui_layout_ctl_register_self_2(engine)) {
        ++registered;
    }
    if (algui_layout_ctl_register_self_3(engine)) {
        ++registered;
    }
    if (algui_list_view_ctl_register_self(engine)) {
        ++registered;
    }
    if (algui_spinner_ctl_register_self(engine)) {
        ++registered;
    }
    if (algui_toast_ctl_register_self(engine)) {
        ++registered;
    }
    if (algui_overlay_ctl_register_self(engine)) {
        ++registered;
    }
    if (algui_segmented_ctl_register_self(engine)) {
        ++registered;
    }
    // 弹层保持原控件的焦点。
    if (algui_popup_ctl_register_self(engine)) {
        ++registered;
    }
    if (algui_combo_ctl_register_self(engine)) {
        ++registered;
    }
    // 菜单在弹层内绘制，数据容器不参与显示。
    if (algui_menu_ctl_register_self_0(engine)) {
        ++registered;
    }
    if (algui_menu_ctl_register_self_1(engine)) {
        ++registered;
    }
    if (algui_tree_ctl_register_self(engine)) {
        ++registered;
    }
    if (algui_tab_ctl_register_self(engine)) {
        ++registered;
    }
    if (algui_bar_ctl_register_self_0(engine)) {
        ++registered;
    }
    if (algui_bar_ctl_register_self_1(engine)) {
        ++registered;
    }
    // 月历和日期框（含农历派生类）。
    registered += algui_calendar_ctl_register_self(engine);
    if (algui_splitter_ctl_register_self(engine)) {
        ++registered;
    }
    registered += algui_color_ctl_register_self(engine);
    registered += algui_console_ctl_register_self(engine);
    if (algui_number_box_ctl_register_self(engine)) {
        ++registered;
    }
    if (algui_hotkey_box_ctl_register_self(engine)) {
        ++registered;
    }
    if (algui_ip_address_ctl_register_self(engine)) {
        ++registered;
    }
    if (algui_circle_progress_ctl_register_self(engine)) {
        ++registered;
    }
    if (algui_line_chart_ctl_register_self(engine)) {
        ++registered;
    }
    if (algui_image_view_ctl_register_self(engine)) {
        ++registered;
    }
    if (algui_font_dialog_ctl_register_self(engine)) {
        ++registered;
    }
    registered += algui_mdi_ctl_register_self(engine);
    registered += algui_dock_ctl_register_self(engine);
    registered += algui_property_grid_ctl_register_self(engine);
    if (algui_layout_ctl_register_self_4(engine)) {
        ++registered;
    }
    if (algui_find_replace_ctl_register_self(engine)) {
        ++registered;
    }
    registered += algui_file_dialog_ctl_register_self(engine);
    registered += algui_slash_table_ctl_register_self(engine);
    registered += algui_ruler_ctl_register_self(engine);
    registered += algui_cell_tip_ctl_register_self(engine);
    registered += algui_scroll_badge_ctl_register_self(engine);
    registered += algui_matrix_picker_ctl_register_self(engine);
    registered += algui_style_picker_ctl_register_self(engine);
    registered += algui_split_button_ctl_register_self(engine);
    registered += algui_pie_chart_ctl_register_self(engine);
    registered += algui_bar_chart_ctl_register_self(engine);
    registered += algui_vector_canvas_ctl_register_self(engine);
    registered += algui_sheet_tabs_ctl_register_self(engine);
    registered += algui_art_text_ctl_register_self(engine);
    registered += algui_seal_stamp_ctl_register_self(engine);
    registered += algui_paint_box_ctl_register_self(engine);
    if (algui_roll_menu_ctl_register_self(engine)) {
        ++registered;
    }
    registered += algui_page_host_register(engine);
    algui_reflect_register_builtins(engine);
    return registered;
}

void ALG_CALL algui_layout_apply(alg_widget widget) {
    // 布局事件自上而下派发。子控件排布完成后重新计算滚动内容的高度。
    if (widget == 0) return;
    alg_widget_notify_resize(widget);
    resync_scroll_views_post(widget);
    alg_widget_invalidate(widget);
}

} // extern "C"
