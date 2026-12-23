// ============================================================================
//  AlGUI 控件画廊：反馈弹窗 / 图表办公 / 高阶系统（24 个独立交互子窗）
// ============================================================================
#include "gallery_common.h"

namespace gallery {
namespace {

// ---------------------------------------------------------------------------
// 25. 进度条与环形进度条
// ---------------------------------------------------------------------------
void demo_progress(SubWindowCtx& ctx, alg_engine /*eng*/, const alg_rect& s) {
    make_label(ctx.root, s.x, s.y, s.w, 20, "线性进度条（algui.progress_bar）+ 环形进度条（algui.circle_progress）",
               12.5f, rgba(51, 65, 85), 600);
    const alg_rect pr1{s.x, s.y + 34, s.w, 24};
    alg_widget pb1 = alg_widget_create_ex(ctx.root, ALGUI_CLASS_PROGRESS_BAR, &pr1);
    style_cjk(pb1, 11.5f);
    algui_progress_bar_set_progress(pb1, 0.68f);

    const alg_rect pr2{s.x, s.y + 72, s.w, 16};
    alg_widget pb2 = alg_widget_create_ex(ctx.root, ALGUI_CLASS_PROGRESS_BAR, &pr2);
    algui_progress_bar_set_progress(pb2, 0.42f);
    alg_widget_set_style_color(pb2, ALGUI_STYLE_PROGRESS_COLOR, rgba(22, 163, 74), ALG_STYLE_ANY_STATE);
    alg_widget_set_style_number(pb2, ALGUI_STYLE_PROGRESS_TEXT, 0.0f, ALG_STYLE_ANY_STATE);

    const alg_rect cp1_r{s.x + 20, s.y + 114, 130, 130};
    alg_widget cp1 = algui_circle_progress_create(ctx.root, &cp1_r);
    style_cjk(cp1, 16.0f);
    algui_circle_progress_set_range(cp1, 100.0f);
    algui_circle_progress_set(cp1, 74.0f);

    const alg_rect cp2_r{s.x + 190, s.y + 114, 130, 130};
    alg_widget cp2 = algui_circle_progress_create(ctx.root, &cp2_r);
    style_cjk(cp2, 16.0f);
    algui_circle_progress_set_range(cp2, 100.0f);
    algui_circle_progress_set(cp2, 91.0f);
    alg_widget_set_style_color(cp2, ALGUI_STYLE_PROGRESS_COLOR, rgba(22, 163, 74), ALG_STYLE_ANY_STATE);

    make_label(ctx.root, s.x, s.y + 264, s.w, 20, "拖动下方滑块实时驱动全部进度条与环形进度：", 12.0f, rgba(71, 85, 105));
    const alg_rect slr{s.x, s.y + 290, s.w, 28};
    alg_widget sl = alg_widget_create_ex(ctx.root, ALGUI_CLASS_SLIDER, &slr);
    algui_slider_set_range(sl, 0.0f, 100.0f);
    algui_slider_set_value(sl, 68.0f);

    struct St : DemoStateBase { alg_widget pb1, pb2, cp1, cp2; };
    auto st = std::make_unique<St>();
    st->pb1 = pb1; st->pb2 = pb2; st->cp1 = cp1; st->cp2 = cp2;
    algui_slider_on_change(sl, [](alg_widget, float v, void* u) {
        auto* q = static_cast<St*>(u);
        algui_progress_bar_set_progress(q->pb1, v / 100.0f);
        algui_progress_bar_set_progress(q->pb2, std::min(1.0f, v / 100.0f * 0.8f));
        algui_circle_progress_set(q->cp1, v);
        algui_circle_progress_set(q->cp2, std::min(100.0f, v * 1.15f));
    }, st.get());

    ctx.inspector.targets = {pb1, pb2, cp1, cp2};
    ctx.inspector.add_category("进度配色");
    ctx.inspector.add_color("进度完成色", ALGUI_STYLE_PROGRESS_COLOR, rgba(37, 99, 235));
    ctx.inspector.add_color("轨道底色", ALG_STYLE_BACKGROUND, rgba(226, 232, 240));
    ctx.inspector.add_color("百分比文字色", ALG_STYLE_TEXT_COLOR, rgba(30, 41, 59));
    ctx.inspector.add_bool_style("显示百分比文字", ALGUI_STYLE_PROGRESS_TEXT, true);
    ctx.inspector.add_number("圆角半径", ALG_STYLE_BORDER_RADIUS, 8.0f, 0.0f, 16.0f);
    ctx.demo_state = std::move(st);
}

// ---------------------------------------------------------------------------
// 26. 滑块条与加载动画
// ---------------------------------------------------------------------------
void demo_slider_spinner(SubWindowCtx& ctx, alg_engine /*eng*/, const alg_rect& s) {
    make_label(ctx.root, s.x, s.y, s.w, 20, "滑块条（algui.slider）+ 旋转加载动画（algui.spinner）",
               12.5f, rgba(51, 65, 85), 600);
    const alg_rect sl1_r{s.x, s.y + 38, s.w, 28};
    alg_widget sl1 = alg_widget_create_ex(ctx.root, ALGUI_CLASS_SLIDER, &sl1_r);
    algui_slider_set_range(sl1, 0.0f, 100.0f);
    algui_slider_set_value(sl1, 55.0f);

    const alg_rect sl2_r{s.x, s.y + 82, s.w, 28};
    alg_widget sl2 = alg_widget_create_ex(ctx.root, ALGUI_CLASS_SLIDER, &sl2_r);
    algui_slider_set_range(sl2, -50.0f, 50.0f);
    algui_slider_set_value(sl2, 12.0f);
    alg_widget_set_style_color(sl2, ALGUI_STYLE_PROGRESS_COLOR, rgba(139, 92, 246), ALG_STYLE_ANY_STATE);

    alg_widget val_lbl = make_label(ctx.root, s.x, s.y + 122, s.w, 22, "当前滑块值：55.0", 12.5f,
                                    rgba(37, 99, 235), 600);
    algui_slider_on_change(sl1, [](alg_widget, float v, void* u) {
        char b[64];
        std::snprintf(b, sizeof(b), "当前滑块值：%.1f", static_cast<double>(v));
        alg_widget_set_text(alg_widget_from_user(u), b);
    }, alg_widget_to_user(val_lbl));

    make_label(ctx.root, s.x, s.y + 168, s.w, 20, "多点旋转加载动画（可在右侧调色/点数/转速/启停）：",
               12.0f, rgba(71, 85, 105));
    const alg_rect sp1_r{s.x + 20, s.y + 204, 48, 48};
    alg_widget sp1 = alg_widget_create_ex(ctx.root, ALGUI_CLASS_SPINNER, &sp1_r);
    const alg_rect sp2_r{s.x + 110, s.y + 200, 56, 56};
    alg_widget sp2 = alg_widget_create_ex(ctx.root, ALGUI_CLASS_SPINNER, &sp2_r);
    alg_widget_set_style_color(sp2, ALGUI_STYLE_SPINNER_COLOR, rgba(22, 163, 74), ALG_STYLE_ANY_STATE);
    alg_widget_set_style_number(sp2, ALGUI_STYLE_SPINNER_DOTS, 12.0f, ALG_STYLE_ANY_STATE);

    ctx.inspector.targets = {sl1, sl2, sp1, sp2};
    ctx.inspector.add_category("滑块与加载动画配色");
    ctx.inspector.add_color("滑块已完成色", ALGUI_STYLE_PROGRESS_COLOR, rgba(37, 99, 235));
    ctx.inspector.add_color("滑块手柄色", ALGUI_STYLE_THUMB_COLOR, rgba(255, 255, 255));
    ctx.inspector.add_color("加载点颜色", ALGUI_STYLE_SPINNER_COLOR, rgba(37, 99, 235));
    ctx.inspector.add_number("加载点数", ALGUI_STYLE_SPINNER_DOTS, 8.0f, 4.0f, 16.0f);
    ctx.inspector.add_bool_style("加载动画运行", ALGUI_STYLE_SPINNER_RUNNING, true);
    ctx.inspector.add_enabled(true);
}

// ---------------------------------------------------------------------------
// 27. 消息框与遮罩层
// ---------------------------------------------------------------------------
void demo_message_dialog(SubWindowCtx& ctx, alg_engine /*eng*/, const alg_rect& s) {
    make_label(ctx.root, s.x, s.y, s.w, 20, "任务对话框（命令、复选、详细信息和进度）",
               12.0f, rgba(51, 65, 85), 600);
    alg_widget out = make_label(ctx.root, s.x, s.y + 100, s.w, 26, "点击下方按钮弹出模拟模态任务对话框",
                                12.5f, rgba(37, 99, 235), 600);

    alg_widget btn = make_btn(ctx.root, s.x, s.y + 40, 210, 38, "弹出完整 TaskDialog 消息框",
                              rgba(37, 99, 235), rgba(255, 255, 255), 8.0f);
    alg_button_on_click(btn, [](alg_widget b, void* u) {
        alg_popup_desc pd{};
        pd.struct_size = sizeof(pd);
        pd.owner = b;
        pd.x = 60; pd.y = 60; pd.w = 420; pd.h = 300;
        pd.close_on_outside = 0;
        alg_widget panel = algui_popup_open(&pd);
        if (!panel) return;
        alg_message_dialog_desc md{};
        md.struct_size = sizeof(md);
        md.title = "确认部署发布";
        md.instruction = "即将把当前版本发布到生产集群？";
        md.content = "包含 Win32、Win64 与 Linux x64 三个目标产物，发布后支持一键回滚。";
        md.footer = "提示：所有构建校验已 100% 通过。";
        md.common_buttons = ALG_MDLG_BUTTON_OK | ALG_MDLG_BUTTON_CANCEL;
        md.cancel_button_id = ALG_MDLG_BUTTON_CANCEL;
        md.verification_text = "发布完成后自动发送通知邮件";
        md.verification_checked = 1;
        md.expanded_text = "变更摘要：新增卷帘导航菜单 algui.roll_menu 与全控件样式配置器。";
        md.show_progress = 1;
        alg_widget dlg = algui_message_dialog_create(panel, &md);
        if (dlg) {
            style_cjk(dlg, 12.5f);
            algui_message_dialog_resize_to_content(dlg);
            algui_message_dialog_on_result(dlg, [](alg_widget, int32_t ev, int32_t val, void* uu) {
                if (ev == ALG_MDLG_EVENT_BUTTON_CLICKED) {
                    std::string msg = (val == ALG_MDLG_BUTTON_OK) ? "用户点击了：确定发布" : "用户点击了：取消";
                    alg_widget_set_text(alg_widget_from_user(uu), msg.c_str());
                }
            }, u);
        }
    }, alg_widget_to_user(out));

    ctx.inspector.targets = {btn};
    ctx.inspector.add_common_appearance(rgba(37, 99, 235), rgba(255, 255, 255));
}

// ---------------------------------------------------------------------------
// 28. 文件对话框与字体对话框
// ---------------------------------------------------------------------------
void demo_file_font_dialogs(SubWindowCtx& ctx, alg_engine /*eng*/, const alg_rect& s) {
    make_label(ctx.root, s.x, s.y, s.w, 20, "跨平台自绘文件对话框（algui.file_dialog）与字体对话框（algui.font_dialog）",
               12.0f, rgba(51, 65, 85), 600);
    alg_widget out = make_label(ctx.root, s.x, s.y + 100, s.w, 44, "点击上方按钮在弹层中打开跨平台自绘文件/字体选择对话框",
                                12.0f, rgba(37, 99, 235), 600);

    alg_widget b_file = make_btn(ctx.root, s.x, s.y + 40, 180, 38, "打开文件对话框",
                                 rgba(37, 99, 235), rgba(255, 255, 255), 8.0f);
    alg_widget b_font = make_btn(ctx.root, s.x + 196, s.y + 40, 180, 38, "打开字体对话框",
                                 rgba(124, 58, 237), rgba(255, 255, 255), 8.0f);

    alg_button_on_click(b_file, [](alg_widget b, void* u) {
        int32_t mw = 600, mh = 400;
        algui_file_dialog_measure(0, &mw, &mh);
        alg_popup_desc pd{};
        pd.struct_size = sizeof(pd);
        pd.owner = b;
        pd.x = 30; pd.y = 30;
        pd.w = static_cast<float>(std::min(mw, 780));
        pd.h = static_cast<float>(std::min(mh, 460));
        pd.close_on_outside = 1;
        alg_widget panel = algui_popup_open(&pd);
        if (!panel) return;
        alg_file_dialog_desc fd{};
        fd.struct_size = sizeof(fd);
        fd.mode = ALGUI_FILE_DLG_OPEN;
        fd.title_utf8 = "选择源码或工程文件";
        fd.filters_utf8 = "C++ 源码|*.cpp;*.h|所有文件|*.*";
        algui_file_dialog_create(panel, &fd, [](alg_widget, const alg_file_dialog_result* r, void* uu) {
            if (r && r->accepted) {
                std::string m = std::string("已选文件：") + r->path_utf8;
                alg_widget_set_text(alg_widget_from_user(uu), m.c_str());
            }
        }, u);
    }, alg_widget_to_user(out));

    alg_button_on_click(b_font, [](alg_widget b, void* u) {
        int32_t mw = 460, mh = 340;
        algui_font_dialog_measure(&mw, &mh);
        alg_popup_desc pd{};
        pd.struct_size = sizeof(pd);
        pd.owner = b;
        pd.x = 40; pd.y = 40;
        pd.w = static_cast<float>(mw);
        pd.h = static_cast<float>(mh);
        pd.close_on_outside = 1;
        alg_widget panel = algui_popup_open(&pd);
        if (!panel) return;
        alg_font_desc init{};
        init.struct_size = sizeof(init);
        init.point_size10 = 140;
        init.flags = ALG_FONT_EFFECTS | ALG_FONT_APPLY | ALG_FONT_CHINESE_SIZE;
        algui_font_dialog_create(panel, &init, [](alg_widget, int32_t ev, const alg_font_desc* res, void* uu) {
            if (ev != ALGUI_FONT_DIALOG_CANCEL && res) {
                char b2[256];
                std::snprintf(b2, sizeof(b2), "已选字体：%s  %.1fpt  weight=%d",
                              res->family_utf8, res->point_size10 / 10.0, res->weight);
                alg_widget_set_text(alg_widget_from_user(uu), b2);
            }
        }, u);
    }, alg_widget_to_user(out));

    ctx.inspector.targets = {b_file, b_font};
    ctx.inspector.add_common_appearance(rgba(37, 99, 235), rgba(255, 255, 255));
}

// ---------------------------------------------------------------------------
// 29. 查找替换面板（algui.find_replace）
// ---------------------------------------------------------------------------
void demo_find_replace(SubWindowCtx& ctx, alg_engine /*eng*/, const alg_rect& s) {
    make_label(ctx.root, s.x, s.y, s.w, 20, "查找替换面板（algui.find_replace，支持全字/大小写/方向/一键替换）",
               12.0f, rgba(51, 65, 85), 600);
    alg_widget out = make_label(ctx.root, s.x, s.y + 224, s.w, 24, "在下方或面板内点击查找/替换按钮查看回调状态",
                                12.0f, rgba(37, 99, 235), 600);
    const alg_rect host_r{s.x, s.y + 32, s.w, 180};
    alg_widget host = make_panel(ctx.root, host_r.x, host_r.y, host_r.w, host_r.h, rgba(255, 255, 255), rgba(203, 213, 225), 8.0f);
    alg_find_replace_desc d{};
    d.struct_size = sizeof(d);
    d.mode = ALGUI_FR_MODE_REPLACE;
    d.flags = ALG_FR_DOWN;
    std::snprintf(d.find_utf8, sizeof(d.find_utf8), "algui");
    std::snprintf(d.replace_utf8, sizeof(d.replace_utf8), "AlGUI");
    alg_widget fr = algui_find_replace_create(host, &d, [](alg_widget, const alg_find_replace_desc* st, void* u) -> int32_t {
        if (!st) return 0;
        const char* act = (st->flags & ALG_FR_REPLACEALL) ? "全部替换"
                        : (st->flags & ALG_FR_REPLACE) ? "替换"
                        : (st->flags & ALG_FR_FINDNEXT) ? "查找下一个" : "更新";
        std::string msg = std::string("动作：") + act + " 「" + st->find_utf8 + "」 → 「" + st->replace_utf8 + "」";
        alg_widget_set_text(alg_widget_from_user(u), msg.c_str());
        return 1;
    }, alg_widget_to_user(out));
    if (fr) alg_widget_set_bounds(fr, &host_r);

    ctx.inspector.targets = {fr};
    ctx.inspector.add_category("查找面板主题");
    ctx.inspector.add_color("面板底色", ALGUI_STYLE_FR_SURFACE, rgba(255, 255, 255));
    ctx.inspector.add_color("按钮底色", ALGUI_STYLE_FR_BUTTON_BG, rgba(241, 245, 249));
    ctx.inspector.add_color("主题强调色", ALGUI_STYLE_FR_ACCENT, rgba(37, 99, 235));
}

// ---------------------------------------------------------------------------
// 30. 气泡提示 Tooltip / Toast / 悬浮页码胶囊 / 溢出浮层
// ---------------------------------------------------------------------------
void demo_tooltip_toast(SubWindowCtx& ctx, alg_engine /*eng*/, const alg_rect& s) {
    make_label(ctx.root, s.x, s.y, s.w, 20, "提示气泡（Tooltip）+ 轻提示（Toast）+ 滚动页码胶囊（ScrollBadge）",
               12.0f, rgba(51, 65, 85), 600);
    alg_widget b_tip = make_btn(ctx.root, s.x, s.y + 38, 170, 36, "悬停我查看 Tooltip",
                                rgba(239, 246, 255), rgba(29, 78, 216), 8.0f);
    algui_tooltip_attach(b_tip, "这是 AlGUI 公共气泡提示（algui.tooltip），支持自定义宽度与配色！");

    alg_widget b_toast = make_btn(ctx.root, s.x + 186, s.y + 38, 160, 36, "弹出 Toast 通知",
                                  rgba(22, 163, 74), rgba(255, 255, 255), 8.0f);
    alg_button_on_click(b_toast, [](alg_widget, void* u) {
        alg_widget r = alg_widget_from_user(u);
        algui_toast_show(r, "操作成功：配置已即时生效（2.4 秒后自动淡出）", 2400);
    }, alg_widget_to_user(ctx.root));

    make_label(ctx.root, s.x, s.y + 104, s.w, 20, "滚动条悬浮页码胶囊（algui.scroll_badge，办公文档长卷定位）：",
               12.0f, rgba(71, 85, 105));
    const alg_rect vbar_r{s.x + s.w - 22, s.y + 132, 14, 180};
    alg_widget vbar = alg_widget_create_ex(ctx.root, ALGUI_CLASS_SCROLLBAR, &vbar_r);
    algui_scrollbar_set_vertical(vbar, 1);
    algui_scrollbar_set_range(vbar, 4700.0f, 100.0f, 25.0f);
    algui_scrollbar_set_value(vbar, 1200.0f);
    alg_widget badge = algui_scroll_badge_create(ctx.root);
    style_cjk(badge, 11.5f);
    const alg_rect thumb_r{vbar_r.x, vbar_r.y + 52.0f, vbar_r.w, 34.0f};
    algui_scroll_badge_update(badge, &thumb_r, "第 12 / 48 页 · 跨平台样式引擎",
                              ALGUI_BADGE_SIDE_LEFT, 1);

    ctx.inspector.targets = {b_tip, b_toast};
    ctx.inspector.add_common_appearance(rgba(239, 246, 255), rgba(29, 78, 216));
}

// ---------------------------------------------------------------------------
// 31. 颜色选择器与色板（8×6 + HSV + 亮度条 + 弹层取色字段）
// ---------------------------------------------------------------------------
void demo_color_picker(SubWindowCtx& ctx, alg_engine /*eng*/, const alg_rect& s) {
    make_label(ctx.root, s.x, s.y, s.w, 20, "色板网格（8×6 + HSV 矩阵 + 亮度条）与弹层取色字段（algui.color_picker）",
               12.0f, rgba(51, 65, 85), 600);
    const alg_rect pal_r{s.x, s.y + 32, 260, 310};
    alg_widget pal = algui_color_palette_create(ctx.root, &pal_r);
    alg_widget_set_style_number(pal, ALGUI_STYLE_COLORPAL_HSV_H, 100.0f, ALG_STYLE_ANY_STATE);
    alg_widget_set_style_number(pal, ALGUI_STYLE_COLORPAL_SWATCH_W, 24.0f, ALG_STYLE_ANY_STATE);
    alg_widget_set_style_number(pal, ALGUI_STYLE_COLORPAL_SWATCH_H, 22.0f, ALG_STYLE_ANY_STATE);
    algui_color_palette_set_index(pal, 14);

    make_label(ctx.root, s.x + 284, s.y + 32, 200, 20, "取色字段（点开弹层选色）：", 12.0f, rgba(71, 85, 105));
    const alg_rect pk_r{s.x + 284, s.y + 58, 120, 34};
    alg_widget pk = algui_color_picker_create(ctx.root, &pk_r);
    algui_color_picker_set_color(pk, rgba(37, 99, 235));
    algui_color_picker_set_allow_none(pk, 1);

    alg_widget preview = make_panel(ctx.root, s.x + 284, s.y + 108, 180, 90, rgba(37, 99, 235), rgba(203, 213, 225), 8.0f);
    alg_widget hex_lbl = make_label(ctx.root, s.x + 284, s.y + 208, 200, 24, "当前色：#FF2563EB", 12.5f,
                                    rgba(30, 41, 59), 600);

    struct St : DemoStateBase { alg_widget prev, lbl, pk; };
    auto st = std::make_unique<St>();
    st->prev = preview; st->lbl = hex_lbl; st->pk = pk;
    auto on_col = [](alg_widget, alg_color c, void* u) {
        auto* q = static_cast<St*>(u);
        alg_widget_set_bg_color(q->prev, c);
        algui_color_picker_set_color(q->pk, c);
        char hex[32]{};
        algui_color_format(c, hex, sizeof(hex));
        alg_widget_set_text(q->lbl, (std::string("当前色：") + hex).c_str());
    };
    algui_color_palette_on_change(pal, on_col, st.get());
    algui_color_picker_on_change(pk, on_col, st.get());

    ctx.inspector.targets = {pal};
    ctx.inspector.add_category("色板网格参数");
    ctx.inspector.add_number("每行列数", ALGUI_STYLE_COLORPAL_COLS, 8.0f, 4.0f, 12.0f);
    ctx.inspector.add_number("色块间距", ALGUI_STYLE_COLORPAL_GAP, 2.0f, 0.0f, 8.0f);
    ctx.inspector.add_color("选中环颜色", ALGUI_STYLE_COLORPAL_RING, rgba(37, 99, 235));
    ctx.demo_state = std::move(st);
}

// ---------------------------------------------------------------------------
// 32. 月历与日期框
// ---------------------------------------------------------------------------
void demo_calendar_date(SubWindowCtx& ctx, alg_engine /*eng*/, const alg_rect& s) {
    make_label(ctx.root, s.x, s.y, s.w, 20, "月历（algui.calendar）与下拉日期框（algui.date_box）",
               12.5f, rgba(51, 65, 85), 600);
    const alg_rect cal_r{s.x, s.y + 32, 290, 260};
    alg_widget cal = alg_widget_create_ex(ctx.root, ALGUI_CLASS_CALENDAR, &cal_r);
    style_cjk(cal, 12.0f);
    algui_calendar_set_date(cal, 2026, 12, 11);

    make_label(ctx.root, s.x + 310, s.y + 32, 180, 20, "下拉日期框：", 12.0f, rgba(71, 85, 105));
    const alg_rect db_r{s.x + 310, s.y + 58, 176, 34};
    alg_widget db = alg_widget_create_ex(ctx.root, ALGUI_CLASS_DATE_BOX, &db_r);
    style_cjk(db, 12.5f);
    algui_date_box_set_date(db, 2026, 12, 11);

    alg_widget lbl = make_label(ctx.root, s.x + 310, s.y + 108, 180, 24, "选中日期：2026-12-11",
                                12.0f, rgba(37, 99, 235), 600);
    algui_calendar_on_change(cal, [](alg_widget, int32_t y, int32_t m, int32_t d, void* u) {
        char b[64];
        std::snprintf(b, sizeof(b), "选中日期：%04d-%02d-%02d", y, m, d);
        alg_widget_set_text(alg_widget_from_user(u), b);
    }, alg_widget_to_user(lbl));

    ctx.inspector.targets = {cal, db};
    ctx.inspector.add_common_appearance(rgba(255, 255, 255), rgba(30, 41, 59));
}

// ---------------------------------------------------------------------------
// 33. 图片预览与轮播（algui.image_view）
// ---------------------------------------------------------------------------
void demo_image_view(SubWindowCtx& ctx, alg_engine eng, const alg_rect& s) {
    make_label(ctx.root, s.x, s.y, s.w, 20, "图片预览与轮播控件（algui.image_view，支持左右箭头/圆点/键盘切换）",
               12.0f, rgba(51, 65, 85), 600);
    alg_image imgs[3] = {
        make_procedural_banner(eng, 480, 260, rgba(37, 99, 235), rgba(14, 165, 233), 0),
        make_procedural_banner(eng, 480, 260, rgba(16, 185, 129), rgba(20, 184, 166), 1),
        make_procedural_banner(eng, 480, 260, rgba(139, 92, 246), rgba(236, 72, 153), 2),
    };
    for (auto im : imgs) ctx.owned_images.push_back(im);

    const alg_rect ivr{s.x, s.y + 32, s.w, 280};
    alg_widget iv = algui_image_view_create(ctx.root, &ivr);
    algui_image_view_set_images(iv, imgs, 3);

    alg_widget b_prev = make_btn(ctx.root, s.x, s.y + 326, 96, 32, "上一张");
    alg_widget b_next = make_btn(ctx.root, s.x + 108, s.y + 326, 96, 32, "下一张", rgba(37, 99, 235), rgba(255, 255, 255));
    alg_button_on_click(b_prev, [](alg_widget, void* u) {
        algui_image_view_prev(alg_widget_from_user(u));
    }, alg_widget_to_user(iv));
    alg_button_on_click(b_next, [](alg_widget, void* u) {
        algui_image_view_next(alg_widget_from_user(u));
    }, alg_widget_to_user(iv));

    ctx.inspector.targets = {iv};
    ctx.inspector.add_common_appearance(rgba(15, 23, 42), rgba(255, 255, 255));
}

// ---------------------------------------------------------------------------
// 34. 折线图（algui.line_chart）
// ---------------------------------------------------------------------------
void demo_line_chart(SubWindowCtx& ctx, alg_engine /*eng*/, const alg_rect& s) {
    make_label(ctx.root, s.x, s.y, s.w, 20, "折线图（algui.line_chart，支持范围定制与数据点开关）",
               12.5f, rgba(51, 65, 85), 600);
    const alg_rect lcr{s.x, s.y + 32, s.w, 280};
    alg_widget lc = algui_line_chart_create(ctx.root, &lcr);
    style_cjk(lc, 11.0f);
    const float vals[12] = {22, 34, 29, 46, 58, 52, 69, 76, 71, 88, 94, 91};
    algui_line_chart_set_range(lc, 0.0f, 100.0f);
    algui_line_chart_set_values(lc, vals, 12);
    algui_line_chart_set_show_points(lc, 1);

    ctx.inspector.targets = {lc};
    ctx.inspector.add_common_appearance(rgba(255, 255, 255), rgba(30, 41, 59));
    ctx.inspector.add_custom_bool("显示数据圆点", "控制折线节点标记圆点显隐", true,
        [](const std::vector<alg_widget>& ts, int32_t on) {
            if (!ts.empty()) { algui_line_chart_set_show_points(ts[0], on); alg_widget_invalidate(ts[0]); }
        });
}

// ---------------------------------------------------------------------------
// 35. 3D 饼图与环形图（algui.pie_chart）
// ---------------------------------------------------------------------------
void demo_pie_chart(SubWindowCtx& ctx, alg_engine /*eng*/, const alg_rect& s) {
    make_label(ctx.root, s.x, s.y, s.w, 20, "3D 饼图 / 环形图（algui.pie_chart，支持扇区分离与 3D 厚度实时调节）",
               12.0f, rgba(51, 65, 85), 600);
    const alg_rect pr{s.x, s.y + 32, s.w, s.h - 40};
    alg_widget pie = algui_pie_chart_create(ctx.root, &pr);
    style_cjk(pie, 11.5f);
    algui_pie_chart_add_slice(pie, "华东区", 38.0f, rgba(59, 130, 246));
    algui_pie_chart_add_slice(pie, "华南区", 26.0f, rgba(16, 185, 129));
    algui_pie_chart_add_slice(pie, "华北区", 20.0f, rgba(245, 158, 11));
    algui_pie_chart_add_slice(pie, "海外线", 16.0f, rgba(139, 92, 246));
    algui_pie_chart_set_depth_3d(pie, 18.0f);
    algui_pie_chart_set_explode(pie, 0, 12.0f);
    algui_pie_chart_set_label_mode(pie, ALGUI_PIE_LABEL_PERCENT);
    algui_pie_chart_set_show_legend(pie, 1);

    ctx.inspector.targets = {pie};
    ctx.inspector.add_category("3D 饼图参数");
    ctx.inspector.add_custom_int("3D 厚度(px)", "0=2D 平面，>0=3D 立体厚度", 18, 0, 36,
        [](const std::vector<alg_widget>& ts, int32_t v) {
            if (!ts.empty()) algui_pie_chart_set_depth_3d(ts[0], static_cast<float>(v));
        });
    ctx.inspector.add_custom_int("内孔比例(%)", "0=实心饼图，40..70=环形图", 0, 0, 75,
        [](const std::vector<alg_widget>& ts, int32_t v) {
            if (!ts.empty()) algui_pie_chart_set_donut_ratio(ts[0], static_cast<float>(v) / 100.0f);
        });
    ctx.inspector.add_custom_bool("显示图例", "切换右侧图例显示", true,
        [](const std::vector<alg_widget>& ts, int32_t on) {
            if (!ts.empty()) algui_pie_chart_set_show_legend(ts[0], on);
        });
}

// ---------------------------------------------------------------------------
// 36. 3D 多系列柱状图（algui.bar_chart）
// ---------------------------------------------------------------------------
void demo_bar_chart(SubWindowCtx& ctx, alg_engine /*eng*/, const alg_rect& s) {
    make_label(ctx.root, s.x, s.y, s.w, 20, "3D 多系列柱状图（algui.bar_chart，支持簇状/堆叠实时切换）",
               12.0f, rgba(51, 65, 85), 600);
    const alg_rect br{s.x, s.y + 32, s.w, s.h - 40};
    alg_widget bar = algui_bar_chart_create(ctx.root, &br);
    style_cjk(bar, 11.5f);
    const char* cats[4] = {"Q1", "Q2", "Q3", "Q4"};
    algui_bar_chart_set_categories(bar, cats, 4);
    const float s1[4] = {120, 148, 165, 192};
    const float s2[4] = {86, 102, 128, 154};
    const float s3[4] = {54, 72, 88, 118};
    algui_bar_chart_add_series(bar, "Win64", s1, 4, rgba(59, 130, 246));
    algui_bar_chart_add_series(bar, "Linux", s2, 4, rgba(16, 185, 129));
    algui_bar_chart_add_series(bar, "Win32", s3, 4, rgba(245, 158, 11));
    algui_bar_chart_set_depth_3d(bar, 10.0f);
    algui_bar_chart_set_show_values(bar, 1);
    algui_bar_chart_set_show_legend(bar, 1);

    ctx.inspector.targets = {bar};
    ctx.inspector.add_category("柱状图参数");
    ctx.inspector.add_custom_bool("堆叠模式", "切换簇状对比 / 堆叠累计", false,
        [](const std::vector<alg_widget>& ts, int32_t on) {
            if (!ts.empty()) algui_bar_chart_set_stacked(ts[0], on);
        });
    ctx.inspector.add_custom_int("3D 景深(px)", "0=2D 扁平柱，>0=3D 立体柱", 10, 0, 24,
        [](const std::vector<alg_widget>& ts, int32_t v) {
            if (!ts.empty()) algui_bar_chart_set_depth_3d(ts[0], static_cast<float>(v));
        });
    ctx.inspector.add_custom_bool("柱顶数值标签", "显示/隐藏数值标注", true,
        [](const std::vector<alg_widget>& ts, int32_t on) {
            if (!ts.empty()) algui_bar_chart_set_show_values(ts[0], on);
        });
}

// ---------------------------------------------------------------------------
// 37. 斜线表头与复合边框报表（algui.slash_table）
// ---------------------------------------------------------------------------
void demo_slash_table(SubWindowCtx& ctx, alg_engine /*eng*/, const alg_rect& s) {
    make_label(ctx.root, s.x, s.y, s.w, 20, "复合边框拐角衔接 + 多区斜线表头报表 + 原地溢出浮层（algui.slash_table）",
               11.8f, rgba(51, 65, 85), 600);
    const alg_rect tr{s.x, s.y + 32, s.w, 250};
    alg_widget tbl = algui_slash_table_create(ctx.root, &tr);
    style_cjk(tbl, 11.5f);
    algui_slash_table_set_size(tbl, 5, 4);
    algui_slash_table_set_col_width(tbl, 0, 140);
    algui_slash_table_set_col_width(tbl, 1, 105);
    algui_slash_table_set_col_width(tbl, 2, 105);
    algui_slash_table_set_col_width(tbl, 3, 145);
    algui_slash_table_set_row_height(tbl, 0, 56);
    for (int r = 1; r < 5; ++r) algui_slash_table_set_row_height(tbl, r, 44);
    const char* diag3[3] = {"部门", "指标", "季度"};
    algui_slash_table_set_diagonal_header(tbl, 2, diag3, 3);
    algui_slash_table_set_outer_border(tbl, ALGUI_LINE_THICK_THIN, 1.5f, rgba(36, 68, 118));
    algui_slash_table_set_header_border(tbl, ALGUI_LINE_DOUBLE_EQUAL, 1.1f, rgba(58, 96, 152));
    algui_slash_table_set_grid_border(tbl, ALGUI_LINE_DASH, 1.0f, rgba(188, 200, 218));
    algui_slash_table_set_cell_text(tbl, 0, 1, "Q1 营收");
    algui_slash_table_set_cell_text(tbl, 0, 2, "Q2 营收");
    algui_slash_table_set_cell_text(tbl, 0, 3, "备注说明（悬停看浮层）");
    const char* data[4][4] = {
        {"华东研发中心", "1,280 万", "1,520 万", "超额完成目标，新增 14 家政企客户"},
        {"华南产品线",   "960 万",   "1,180 万", "跨平台 Linux/Win64 统一交付"},
        {"海外事业部",   "640 万",   "820 万",   "同比增长 +28.1%"},
        {"季度合计",     "2,880 万", "3,520 万", "含斜纹底纹汇总行"},
    };
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            algui_slash_table_set_cell_text(tbl, r + 1, c, data[r][c]);
            if (r == 3) {
                algui_slash_table_set_cell_bg(tbl, r + 1, c, rgba(242, 248, 255),
                                              ALGUI_HATCH_FDIAG, rgba(196, 216, 242, 190));
            }
        }
    }
    alg_widget tip = algui_cell_tip_create(ctx.root);
    style_cjk(tip, 11.5f);
    algui_slash_table_set_cell_tip(tbl, tip);

    ctx.inspector.targets = {tbl};
    ctx.inspector.add_category("斜线与复合边框");
    ctx.inspector.add_custom_enum("斜线表头样式", "切换 2/3/4 分区斜线表头",
        "双区单斜线\n双区反斜线\n三区双射线\n四区三射线", 2,
        [](const std::vector<alg_widget>& ts, int32_t m) {
            const char* l2[2] = {"项目", "季度"};
            const char* l3[3] = {"部门", "指标", "季度"};
            const char* l4[4] = {"区域", "品类", "月份", "同比"};
            if (ts.empty()) return;
            if (m <= 1) algui_slash_table_set_diagonal_header(ts[0], m, l2, 2);
            else if (m == 2) algui_slash_table_set_diagonal_header(ts[0], 2, l3, 3);
            else algui_slash_table_set_diagonal_header(ts[0], 3, l4, 4);
        });
    ctx.inspector.add_custom_enum("外框复合线型", "切换实线/等宽双线/外粗内细/三线",
        "单实线\n等宽双线\n外粗内细\n三线复合", 2,
        [](const std::vector<alg_widget>& ts, int32_t idx) {
            const int32_t ls[4] = {ALGUI_LINE_SOLID, ALGUI_LINE_DOUBLE_EQUAL,
                                   ALGUI_LINE_THICK_THIN, ALGUI_LINE_TRIPLE};
            if (!ts.empty()) algui_slash_table_set_outer_border(ts[0], ls[idx % 4], 1.5f, rgba(36, 68, 118));
        });
}

// ---------------------------------------------------------------------------
// 38. 自适应刻度标尺（algui.ruler）
// ---------------------------------------------------------------------------
void demo_ruler(SubWindowCtx& ctx, alg_engine /*eng*/, const alg_rect& s) {
    make_label(ctx.root, s.x, s.y, s.w, 20, "自适应刻度标尺（algui.ruler：px/mm/cm/in/pt + 缩进滑块 + 实时游标线）",
               11.8f, rgba(51, 65, 85), 600);
    const alg_rect hr{s.x + 28, s.y + 32, s.w - 28, 28};
    alg_widget h_ruler = algui_ruler_create(ctx.root, &hr);
    style_cjk(h_ruler, 10.0f);
    algui_ruler_set_orientation(h_ruler, ALGUI_RULER_HORIZONTAL);
    algui_ruler_set_unit(h_ruler, ALGUI_RULER_UNIT_PX);
    algui_ruler_set_margins(h_ruler, 24.0f, 36.0f);
    algui_ruler_set_indents(h_ruler, 56.0f, 36.0f, 380.0f);
    algui_ruler_set_selection_band(h_ruler, 110.0f, 280.0f);
    algui_ruler_set_cursor_pos(h_ruler, 210.0f);

    const alg_rect vr{s.x, s.y + 60, 28, s.h - 68};
    alg_widget v_ruler = algui_ruler_create(ctx.root, &vr);
    style_cjk(v_ruler, 10.0f);
    algui_ruler_set_orientation(v_ruler, ALGUI_RULER_VERTICAL);
    algui_ruler_set_unit(v_ruler, ALGUI_RULER_UNIT_MM);
    algui_ruler_set_margins(v_ruler, 20.0f, 24.0f);
    algui_ruler_set_selection_band(v_ruler, 60.0f, 200.0f);
    algui_ruler_set_cursor_pos(v_ruler, 130.0f);

    alg_widget page = make_panel(ctx.root, s.x + 28, s.y + 60, s.w - 28, s.h - 68, rgba(255, 255, 255), rgba(203, 213, 225), 0.0f);
    make_label(page, s.x + 54, s.y + 92, s.w - 80, 40,
               "拖动上方水平标尺的首行缩进/悬挂缩进/右缩进滑块，或在右侧切换单位与缩放倍率。",
               12.5f, rgba(71, 85, 105));

    ctx.inspector.targets = {h_ruler, v_ruler};
    ctx.inspector.add_category("标尺配置");
    ctx.inspector.add_custom_enum("刻度单位", "切换像素/毫米/厘米/英寸/磅",
        "像素(px)\n毫米(mm)\n厘米(cm)\n英寸(in)\n磅(pt)", 0,
        [](const std::vector<alg_widget>& ts, int32_t u) {
            for (auto w : ts) algui_ruler_set_unit(w, u);
        });
    ctx.inspector.add_custom_int("缩放倍率(%)", "50..250%", 100, 50, 250,
        [](const std::vector<alg_widget>& ts, int32_t pct) {
            for (auto w : ts) algui_ruler_set_scale(w, static_cast<float>(pct) / 100.0f);
        });
}

// ---------------------------------------------------------------------------
// 39. 微选择器族（矩阵插表 / 线型 / 底纹 / 箭头）
// ---------------------------------------------------------------------------
void demo_pickers(SubWindowCtx& ctx, alg_engine /*eng*/, const alg_rect& s) {
    make_label(ctx.root, s.x, s.y, s.w, 20, "所见即所得微选择器族（矩阵插表 + 线型 + 底纹 + 箭头端帽）",
               12.0f, rgba(51, 65, 85), 600);
    const alg_rect mx_r{s.x, s.y + 30, 240, 195};
    alg_widget mx = algui_matrix_picker_create(ctx.root, &mx_r);
    style_cjk(mx, 11.0f);
    algui_matrix_picker_set_limits(mx, 6, 8, 10, 12);
    algui_matrix_picker_set_hover(mx, 4, 5);

    const alg_rect lp_r{s.x + 252, s.y + 30, s.w - 252, 195};
    alg_widget lp = algui_style_picker_create(ctx.root, &lp_r);
    algui_style_picker_set_kind(lp, ALGUI_STYLE_PICK_LINE);
    algui_style_picker_set_value(lp, ALGUI_LINE_THICK_THIN);
    algui_style_picker_set_preview_color(lp, rgba(37, 99, 235));

    const alg_rect hp_r{s.x, s.y + 238, s.w * 0.5f - 6, 136};
    alg_widget hp = algui_style_picker_create(ctx.root, &hp_r);
    algui_style_picker_set_kind(hp, ALGUI_STYLE_PICK_HATCH);
    algui_style_picker_set_value(hp, ALGUI_HATCH_DIAGCROSS);
    algui_style_picker_set_preview_color(hp, rgba(22, 163, 74));

    const alg_rect ap_r{s.x + s.w * 0.5f + 6, s.y + 238, s.w * 0.5f - 6, 136};
    alg_widget ap = algui_style_picker_create(ctx.root, &ap_r);
    algui_style_picker_set_kind(ap, ALGUI_STYLE_PICK_ARROW);
    algui_style_picker_set_value(ap, 3);
    algui_style_picker_set_preview_color(ap, rgba(124, 58, 237));

    ctx.inspector.targets = {lp, hp, ap};
    ctx.inspector.add_category("预览配色");
    ctx.inspector.add_custom_color("预览线条/底纹色", "实时更换线型/底纹/箭头预览颜色", rgba(37, 99, 235),
        [](const std::vector<alg_widget>& ts, alg_color c) {
            for (auto w : ts) algui_style_picker_set_preview_color(w, c);
        });
}

// ---------------------------------------------------------------------------
// 40. 梯形工作表标签栏（algui.sheet_tabs）
// ---------------------------------------------------------------------------
void demo_sheet_tabs(SubWindowCtx& ctx, alg_engine /*eng*/, const alg_rect& s) {
    make_label(ctx.root, s.x, s.y, s.w, 20, "电子表格底部梯形标签栏（导航按钮 + 梯形标签 + 新增 + 分隔条 + 横滚条）",
               11.8f, rgba(51, 65, 85), 600);
    alg_widget lbl = make_label(ctx.root, s.x, s.y + 80, s.w, 28, "当前活动工作表：汇总总表（点击下方梯形标签或 + 号新增）",
                                13.0f, rgba(37, 99, 235), 600);
    const alg_rect str{s.x, s.y + 130, s.w, 30};
    alg_widget st = algui_sheet_tabs_create(ctx.root, &str);
    style_cjk(st, 11.5f);
    algui_sheet_tabs_add(st, "汇总总表", rgba(37, 99, 235));
    algui_sheet_tabs_add(st, "华东明细", rgba(22, 163, 74));
    algui_sheet_tabs_add(st, "财务预算", rgba(234, 88, 12));
    algui_sheet_tabs_add(st, "图表分析", rgba(139, 92, 246));
    algui_sheet_tabs_set_active(st, 0);
    algui_sheet_tabs_set_split_ratio(st, 0.65f);
    algui_sheet_tabs_set_hscroll(st, 0.2f, 0.4f);

    algui_sheet_tabs_on_change(st, [](alg_widget, int32_t idx, void* u) {
        char b[64];
        std::snprintf(b, sizeof(b), "已切换到工作表 #%d", idx + 1);
        alg_widget_set_text(alg_widget_from_user(u), b);
    }, alg_widget_to_user(lbl));
    algui_sheet_tabs_on_add(st, [](alg_widget w, void*) {
        const int32_t n = algui_sheet_tabs_count(w) + 1;
        algui_sheet_tabs_add(w, ("Sheet" + std::to_string(n)).c_str(), rgba(14, 165, 233));
        algui_sheet_tabs_set_active(w, n - 1);
    }, nullptr);

    ctx.inspector.targets = {st};
    ctx.inspector.add_category("标签栏比例");
    ctx.inspector.add_custom_int("标签/横滚分隔(%)", "调整左侧标签区占比 30..85%", 65, 30, 85,
        [](const std::vector<alg_widget>& ts, int32_t pct) {
            if (!ts.empty()) algui_sheet_tabs_set_split_ratio(ts[0], static_cast<float>(pct) / 100.0f);
        });
}

// ---------------------------------------------------------------------------
// 41. 矢量画布与 8 向缩放/旋转手柄（algui.vector_canvas）
// ---------------------------------------------------------------------------
void demo_vector_canvas(SubWindowCtx& ctx, alg_engine /*eng*/, const alg_rect& s) {
    make_label(ctx.root, s.x, s.y, s.w, 20, "矢量画布与手柄交互（点选/拖拽/8向缩放柄/顶部旋转柄/吸附网格）",
               12.0f, rgba(51, 65, 85), 600);
    const alg_rect vcr{s.x, s.y + 30, s.w, s.h - 38};
    alg_widget vc = algui_vector_canvas_create(ctx.root, &vcr);
    style_cjk(vc, 11.5f);
    algui_vector_canvas_set_show_grid(vc, 1, 20.0f);
    algui_vector_canvas_set_snap(vc, 1, 6.0f);

    algui_vector_shape s1{};
    s1.kind = ALGUI_SHAPE_ROUND_RECT; s1.bounds = {30, 36, 120, 62};
    s1.fill = rgba(239, 246, 255); s1.stroke = rgba(37, 99, 235); s1.stroke_width = 1.6f;
    s1.line_style = ALGUI_LINE_SOLID; s1.label_utf8 = "开始节点";
    algui_vector_canvas_add_shape(vc, &s1);

    algui_vector_shape s2{};
    s2.kind = ALGUI_SHAPE_DIAMOND; s2.bounds = {200, 26, 120, 82};
    s2.fill = rgba(254, 249, 195); s2.stroke = rgba(202, 138, 4); s2.stroke_width = 1.6f;
    s2.line_style = ALGUI_LINE_SOLID; s2.label_utf8 = "条件判断";
    algui_vector_canvas_add_shape(vc, &s2);

    algui_vector_shape s3{};
    s3.kind = ALGUI_SHAPE_FLOW_DOCUMENT; s3.bounds = {356, 40, 120, 66};
    s3.fill = rgba(220, 252, 231); s3.stroke = rgba(22, 163, 74); s3.stroke_width = 1.6f;
    s3.line_style = ALGUI_LINE_SOLID; s3.label_utf8 = "输出报表";
    algui_vector_canvas_add_shape(vc, &s3);

    algui_vector_shape s4{};
    s4.kind = ALGUI_SHAPE_ELLIPSE; s4.bounds = {160, 180, 160, 82}; s4.angle_deg = -8.0f;
    s4.fill = rgba(243, 232, 255); s4.hatch_style = ALGUI_HATCH_DIAGCROSS; s4.hatch_fg = rgba(216, 180, 254);
    s4.stroke = rgba(124, 58, 237); s4.stroke_width = 1.8f; s4.line_style = ALGUI_LINE_DASH;
    s4.label_utf8 = "拖手柄缩放旋转";
    algui_vector_canvas_add_shape(vc, &s4);
    algui_vector_canvas_select(vc, 3, 0);

    ctx.inspector.targets = {vc};
    ctx.inspector.add_category("画布网格");
    ctx.inspector.add_custom_bool("显示对齐网格", "开关矢量画布辅助网格", true,
        [](const std::vector<alg_widget>& ts, int32_t on) {
            if (!ts.empty()) algui_vector_canvas_set_show_grid(ts[0], on, 20.0f);
        });
    ctx.inspector.add_custom_bool("自动吸附对齐", "拖拽对象时吸附网格", true,
        [](const std::vector<alg_widget>& ts, int32_t on) {
            if (!ts.empty()) algui_vector_canvas_set_snap(ts[0], on, 6.0f);
        });
}

// ---------------------------------------------------------------------------
// 42. 特效艺术字与弧形电子印章（algui.art_text + algui.seal_stamp）
// ---------------------------------------------------------------------------
void demo_art_seal(SubWindowCtx& ctx, alg_engine /*eng*/, const alg_rect& s) {
    make_label(ctx.root, s.x, s.y, s.w, 20, "特效艺术字（空心/投影/3D挤出/渐变/浮雕）+ 弧形矢量电子印章",
               12.0f, rgba(51, 65, 85), 600);
    const alg_rect atr{s.x, s.y + 32, s.w, 96};
    alg_widget art = algui_art_text_create(ctx.root, &atr);
    style_cjk(art, 28.0f);
    algui_art_text_set_text(art, "AlGUI 跨平台艺术字");
    alg_text_effect_desc fx{};
    fx.kind = ALG_TEXT_FX_CUBE3D;
    fx.size_pt = 28.0f; fx.weight = 700;
    fx.fill = rgba(37, 99, 235); fx.fill_end = rgba(14, 165, 233);
    fx.stroke = rgba(30, 58, 138); fx.stroke_width = 1.4f;
    fx.shadow = rgba(30, 58, 138, 140); fx.shadow_dx = 3; fx.shadow_dy = 3;
    fx.extrude_steps = 5;
    algui_art_text_set_effect(art, &fx);

    const alg_rect sr1{s.x + 20, s.y + 152, 190, 190};
    alg_widget seal1 = algui_seal_stamp_create(ctx.root, &sr1);
    style_cjk(seal1, 13.0f);
    algui_seal_stamp_set_shape(seal1, ALGUI_SEAL_CIRCLE);
    algui_seal_stamp_set_color(seal1, rgba(214, 34, 42));
    algui_seal_stamp_set_top_text(seal1, "易语言跨平台架构委员会");
    algui_seal_stamp_set_center_text(seal1, "");
    algui_seal_stamp_set_bottom_text(seal1, "技术验收专用章");
    algui_seal_stamp_set_show_star(seal1, 1);

    const alg_rect sr2{s.x + 240, s.y + 178, 220, 136};
    alg_widget seal2 = algui_seal_stamp_create(ctx.root, &sr2);
    style_cjk(seal2, 12.0f);
    algui_seal_stamp_set_shape(seal2, ALGUI_SEAL_ELLIPSE);
    algui_seal_stamp_set_color(seal2, rgba(37, 99, 235));
    algui_seal_stamp_set_top_text(seal2, "AlGUI 跨平台组件库");
    algui_seal_stamp_set_center_text(seal2, "样品检验合格");
    algui_seal_stamp_set_bottom_text(seal2, "2026-12-11");

    ctx.inspector.targets = {art, seal1, seal2};
    ctx.inspector.add_category("艺术字与印章配置");
    ctx.inspector.add_custom_enum("艺术字特效种类", "切换空心/投影/3D挤出/渐变/浮雕/雕刻",
        "空心描边\n柔和投影\n3D立体挤出\n双色渐变\n阳文浮雕\n阴文雕刻", 2,
        [](const std::vector<alg_widget>& ts, int32_t idx) {
            if (ts.empty()) return;
            alg_text_effect_desc d{};
            d.kind = idx + 1; d.size_pt = 28.0f; d.weight = 700;
            d.fill = rgba(37, 99, 235); d.fill_end = rgba(236, 72, 153);
            d.stroke = rgba(30, 58, 138); d.stroke_width = 1.5f;
            d.shadow = rgba(30, 41, 59, 130); d.shadow_dx = 3; d.shadow_dy = 3; d.extrude_steps = 5;
            algui_art_text_set_effect(ts[0], &d);
        });
    ctx.inspector.add_custom_color("印章朱砂色", "实时更换印章颜色", rgba(214, 34, 42),
        [](const std::vector<alg_widget>& ts, alg_color c) {
            if (ts.size() >= 2) algui_seal_stamp_set_color(ts[1], c);
        });
}

// ---------------------------------------------------------------------------
// 43. 代码编辑器（algui.code_editor：行号/语法着色/流程线/网格）
// ---------------------------------------------------------------------------
void demo_code_editor(SubWindowCtx& ctx, alg_engine /*eng*/, const alg_rect& s) {
    make_label(ctx.root, s.x, s.y, s.w, 20, "结构化代码编辑器（algui.code_editor：行号/流程线/语法色/折叠）",
               12.0f, rgba(51, 65, 85), 600);
    const alg_rect cer{s.x, s.y + 30, s.w, s.h - 38};
    alg_widget ce = alg_widget_create_ex(ctx.root, ALGUI_CLASS_CODE_EDITOR, &cer);
    alg_widget_set_font_family(ce, mono_font());
    alg_widget_set_font_size(ce, 13.0f);
    alg_widget_set_style_number(ce, ALGUI_STYLE_CODE_SHOW_LINE_NUMBERS, 1.0f, ALG_STYLE_ANY_STATE);
    alg_widget_set_style_number(ce, ALGUI_STYLE_CODE_SHOW_FOLDS, 1.0f, ALG_STYLE_ANY_STATE);
    alg_widget_set_style_number(ce, ALGUI_STYLE_CODE_SHOW_GRID, 1.0f, ALG_STYLE_ANY_STATE);
    const char* sample =
        ".版本 2\n"
        ".子程序 查询用户, 文本型\n"
        ".参数 用户ID, 整数型\n"
        ".局部变量 结果, 文本型\n"
        ".如果 (用户ID ＞ 0)\n"
        "    结果 ＝ \"OK\"\n"
        ".否则\n"
        "    结果 ＝ \"INVALID\"\n"
        ".如果结束\n"
        "返回 (结果)\n";
    int32_t err_line = 0;
    algui_code_editor_load_source(ce, sample, &err_line);

    ctx.inspector.targets = {ce};
    ctx.inspector.add_category("编辑器配色与开关");
    ctx.inspector.add_color("背景色", ALG_STYLE_BACKGROUND, rgba(255, 255, 255));
    ctx.inspector.add_color("关键字色", ALGUI_CODE_KEYWORD_COLOR, rgba(37, 99, 235));
    ctx.inspector.add_color("字符串色", ALGUI_CODE_STRING_COLOR, rgba(22, 163, 74));
    ctx.inspector.add_color("注释颜色", ALGUI_CODE_COMMENT_COLOR, rgba(100, 116, 139));
    ctx.inspector.add_color("活动行底色", ALGUI_CODE_ACTIVE_ROW_COLOR, rgba(239, 246, 255));
    ctx.inspector.add_bool_style("显示行号", ALGUI_STYLE_CODE_SHOW_LINE_NUMBERS, true);
    ctx.inspector.add_bool_style("显示折叠槽", ALGUI_STYLE_CODE_SHOW_FOLDS, true);
    ctx.inspector.add_bool_style("显示网格线", ALGUI_STYLE_CODE_SHOW_GRID, true);
}

// ---------------------------------------------------------------------------
// 44. 控制台日志框（algui.console）
// ---------------------------------------------------------------------------
void demo_console(SubWindowCtx& ctx, alg_engine /*eng*/, const alg_rect& s) {
    make_label(ctx.root, s.x, s.y, s.w, 20, "日志控制台（algui.console，支持分级着色/自动粘底/内嵌命令输入行）",
               12.0f, rgba(51, 65, 85), 600);
    const alg_rect cr{s.x, s.y + 30, s.w, s.h - 76};
    alg_widget con = alg_widget_create_ex(ctx.root, ALGUI_CLASS_CONSOLE, &cr);
    style_cjk(con, 12.0f);
    alg_widget_set_style_number(con, ALGUI_STYLE_CONSOLE_INPUT, 1.0f, ALG_STYLE_ANY_STATE);
    algui_console_add(con, ALG_CONSOLE_INFO, "17:00:01", "系统启动：AlGUI Skia/Direct2D 渲染通道初始化完成");
    algui_console_add(con, ALG_CONSOLE_INFO, "17:00:02", "已注册 68 个扩展控件类与公共 Viewport 滚动层");
    algui_console_add(con, ALG_CONSOLE_WARN, "17:00:03", "警告：检测到调试模式，已开启实时属性配置面板");
    algui_console_add(con, ALG_CONSOLE_ERROR, "17:00:04", "示例错误行：可测试多级颜色与复制选区");
    algui_console_on_submit(con, [](alg_widget w, const char* cmd, void*) {
        if (cmd && cmd[0]) algui_console_add(w, ALG_CONSOLE_INFO, "cmd", (std::string("> ") + cmd).c_str());
    }, nullptr);

    alg_widget b_add = make_btn(ctx.root, s.x, s.y + s.h - 36, 130, 30, "追加一条日志", rgba(239, 246, 255), rgba(29, 78, 216));
    alg_widget b_clr = make_btn(ctx.root, s.x + 142, s.y + s.h - 36, 100, 30, "清空日志", rgba(254, 242, 242), rgba(185, 28, 28));
    alg_button_on_click(b_add, [](alg_widget, void* u) {
        algui_console_add(alg_widget_from_user(u),
                          ALG_CONSOLE_INFO, "now", "实时日志：点击追加并自动滚动到底部粘底");
    }, alg_widget_to_user(con));
    alg_button_on_click(b_clr, [](alg_widget, void* u) {
        algui_console_clear(alg_widget_from_user(u));
    }, alg_widget_to_user(con));

    ctx.inspector.targets = {con};
    ctx.inspector.add_common_appearance(rgba(255, 255, 255), rgba(30, 41, 59));
}

// ---------------------------------------------------------------------------
// 45. MDI 多文档工作区（algui.mdi_workspace + algui.mdi_child）
// ---------------------------------------------------------------------------
void demo_mdi(SubWindowCtx& ctx, alg_engine /*eng*/, const alg_rect& s) {
    make_label(ctx.root, s.x, s.y, s.w, 20, "MDI 多文档工作区（可拖拽/缩放/最大化/关闭多个子文档窗口）",
               12.0f, rgba(51, 65, 85), 600);
    const alg_rect mr{s.x, s.y + 30, s.w, s.h - 38};
    alg_widget mdi = algui_mdi_create(ctx.root, &mr);
    style_cjk(mdi, 12.0f);

    const alg_rect c1r{18, 18, 260, 190};
    alg_widget ch1 = algui_mdi_add_child(mdi, "文档 1 — 启动程序集", &c1r);
    alg_widget h1 = algui_mdi_content(ch1);
    make_label(h1, 0, 0, 240, 30, "  MDI 子文档 #1：可拖动标题栏", 12.5f, rgba(30, 41, 59));

    const alg_rect c2r{140, 96, 280, 200};
    alg_widget ch2 = algui_mdi_add_child(mdi, "文档 2 — 窗体设计器", &c2r);
    alg_widget h2 = algui_mdi_content(ch2);
    make_label(h2, 0, 0, 260, 30, "  MDI 子文档 #2：支持最大化与层叠", 12.5f, rgba(29, 78, 216), 600);
    algui_mdi_activate(ch2);

    ctx.inspector.targets = {mdi};
    ctx.inspector.add_category("MDI 标题栏配色");
    ctx.inspector.add_color("活动标题栏底色", ALGUI_STYLE_MDI_TITLE_ACTIVE, rgba(37, 99, 235));
    ctx.inspector.add_color("非活动标题栏色", ALGUI_STYLE_MDI_TITLE_INACTIVE, rgba(226, 232, 240));
    ctx.inspector.add_color("活动边框色", ALGUI_STYLE_MDI_BORDER_ACTIVE, rgba(37, 99, 235));
    ctx.inspector.add_color("标题文字色", ALGUI_STYLE_MDI_TITLE_TEXT, rgba(255, 255, 255));
}

// ---------------------------------------------------------------------------
// 46. Dock 停靠栏（algui.dock_pane）
// ---------------------------------------------------------------------------
void demo_dock(SubWindowCtx& ctx, alg_engine /*eng*/, const alg_rect& s) {
    make_label(ctx.root, s.x, s.y, s.w, 20, "Dock 可停靠工作台（拖拽标签可切分左右上下停靠或浮出窗口）",
               12.0f, rgba(51, 65, 85), 600);
    const alg_rect dr{s.x, s.y + 30, s.w, s.h - 38};
    alg_widget dock = algui_dock_create(ctx.root, &dr);
    style_cjk(dock, 12.0f);
    alg_widget center = algui_dock_add(dock, "主编辑区", 0, ALGUI_DOCK_CENTER);
    make_label(center, 0, 0, 200, 30, "  主工作区内容（拖任意标签停靠）", 12.5f, rgba(30, 41, 59));
    alg_widget left = algui_dock_add(dock, "资源管理器", center, ALGUI_DOCK_LEFT);
    make_label(left, 0, 0, 150, 30, "  左侧树面板", 12.0f, rgba(51, 65, 85));
    alg_widget bot = algui_dock_add(dock, "输出面板", center, ALGUI_DOCK_BOTTOM);
    make_label(bot, 0, 0, 200, 26, "  底部编译输出面板", 12.0f, rgba(71, 85, 105));
    algui_dock_add(dock, "断点列表", bot, ALGUI_DOCK_CENTER);

    ctx.inspector.targets = {dock};
    ctx.inspector.add_category("Dock 主题色");
    ctx.inspector.add_color("标签条底色", ALGUI_STYLE_DOCK_TAB_BG, rgba(241, 245, 249));
    ctx.inspector.add_color("活动标签底色", ALGUI_STYLE_DOCK_TAB_SELECTED, rgba(255, 255, 255));
    ctx.inspector.add_color("活动强调线色", ALGUI_STYLE_DOCK_TAB_ACCENT, rgba(37, 99, 235));
    ctx.inspector.add_color("边框颜色", ALGUI_STYLE_DOCK_BORDER, rgba(203, 213, 225));
    ctx.inspector.add_bool_style("VS 底部卡片标签", ALGUI_STYLE_DOCK_TABS_BOTTOM, false);
}

// ---------------------------------------------------------------------------
// 47. 声明式 JSON + CSS 在线热换肤（alg_decl_build + alg_decl_reapply_css）
// ---------------------------------------------------------------------------
void demo_declarative(SubWindowCtx& ctx, alg_engine eng, const alg_rect& s) {
    make_label(ctx.root, s.x, s.y, s.w, 20, "在下方切换主题，或点击示例按钮查看应用收到的命令。",
               12.0f, rgba(51, 65, 85), 600);
    struct DeclSt : DemoStateBase {
        alg_decl_doc* doc = nullptr;
        alg_widget log = 0;
        alg_widget host = 0;
        ~DeclSt() override { if (doc) alg_decl_destroy(doc); }
    };
    auto st = std::make_unique<DeclSt>();
    auto* p = st.get();

    const alg_rect host_r{s.x, s.y + 32, s.w, 240};
    alg_widget host = make_panel(ctx.root, host_r.x, host_r.y, host_r.w, host_r.h, rgba(248, 250, 252), rgba(203, 213, 225), 8.0f);
    p->host = host;
    const char* json = R"({
      "styles": ".primary { background-color: #2563eb; color: #ffffff; border-radius: 8; } .title { color: #0f172a; font-size: 16; font-weight: 700; }",
      "window": {
        "children": [
          { "type": "label", "class": "title", "rect": [54, 134, 420, 30], "text": "报表已生成，要在本机查看吗？" },
          { "type": "button", "id": "open", "class": "primary", "command": "preview", "rect": [54, 190, 160, 38], "text": "查看报表" },
          { "type": "button", "id": "save", "class": "primary", "command": "save", "rect": [230, 190, 160, 38], "text": "另存为" }
        ]
      }
    })";
    p->doc = alg_decl_build(eng, host, json);
    if (!p->doc || !alg_decl_ok(p->doc)) {
        const char* error = p->doc ? alg_decl_diagnostics(p->doc) : "无法读取页面";
        make_label(ctx.root, s.x + 12, s.y + 60, s.w - 24, 30, error);
        return;
    }
    p->log = make_label(ctx.root, s.x, s.y + 330, s.w, 24, "当前主题为浅色。",
                        12.0f, rgba(37, 99, 235), 600);
    alg_decl_bind_commands(p->doc, [](alg_widget, const char* cmd, const char* id, void* u) {
        std::string m = std::string("收到命令 ") + (cmd ? cmd : "") + "  ·  按钮 " + (id ? id : "");
        alg_widget_set_text(alg_widget_from_user(u), m.c_str());
    }, alg_widget_to_user(p->log));

    alg_widget b_css1 = make_btn(ctx.root, s.x, s.y + 286, 148, 32, "浅色", rgba(219, 234, 254), rgba(29, 78, 216));
    alg_widget b_css2 = make_btn(ctx.root, s.x + 160, s.y + 286, 148, 32, "深色", rgba(30, 41, 59), rgba(248, 250, 252));
    alg_widget b_css3 = make_btn(ctx.root, s.x + 320, s.y + 286, 148, 32, "暖色", rgba(254, 243, 199), rgba(146, 64, 14));
    alg_button_on_click(b_css1, [](alg_widget, void* u) {
        auto* q = static_cast<DeclSt*>(u);
        alg_widget_set_style_color(q->host, ALG_STYLE_BACKGROUND, rgba(255, 255, 255), ALG_STYLE_ANY_STATE);
        alg_decl_reapply_css(q->doc, ".primary { background-color: #2563eb; color: #ffffff; border-radius: 8; } .title { color: #1e3a8a; font-size: 15; }");
        alg_widget_set_text(q->log, "当前主题为浅色。");
    }, p);
    alg_button_on_click(b_css2, [](alg_widget, void* u) {
        auto* q = static_cast<DeclSt*>(u);
        alg_widget_set_style_color(q->host, ALG_STYLE_BACKGROUND, rgba(30, 41, 59), ALG_STYLE_ANY_STATE);
        alg_decl_reapply_css(q->doc, ".primary { background-color: #0ea5e9; color: #0f172a; border-radius: 18; } .title { color: #f8fafc; font-size: 16; }");
        alg_widget_set_text(q->log, "当前主题为深色。");
    }, p);
    alg_button_on_click(b_css3, [](alg_widget, void* u) {
        auto* q = static_cast<DeclSt*>(u);
        alg_widget_set_style_color(q->host, ALG_STYLE_BACKGROUND, rgba(255, 251, 235), ALG_STYLE_ANY_STATE);
        alg_decl_reapply_css(q->doc, ".primary { background-color: #ea580c; color: #ffffff; border-radius: 6; } .title { color: #9a3412; font-size: 15; }");
        alg_widget_set_text(q->log, "当前主题为暖色。");
    }, p);

    ctx.inspector.targets = {host};
    ctx.inspector.add_common_appearance(rgba(248, 250, 252), rgba(30, 41, 59));
    ctx.demo_state = std::move(st);
}

// ---------------------------------------------------------------------------
// 48. 33 条缓动动画与窗口特性（置顶 / NativeHost / 实时缓动演示）
// ---------------------------------------------------------------------------
struct EasingCanvasPod {
    int32_t curve = ALG_EASE_OUT_BACK;
    float   t = 0.0f;
    int32_t running = 1;
};

int32_t ALG_CALL easing_canvas_proc(alg_widget self, int32_t ev,
                                    const alg_widget_event_info* info, void*) {
    auto* st = static_cast<EasingCanvasPod*>(alg_widget_user_data(self));
    if (!st) return 0;
    if (ev == ALG_WE_INIT) {
        st->curve = ALG_EASE_OUT_BACK;
        st->t = 0.0f;
        st->running = 1;
        alg_widget_request_frame(self, 16.0f);
        return 1;
    }
    if (ev == ALG_WE_TICK) {
        if (!st->running) return 0;
        st->t += info->delta / 1600.0f;
        if (st->t > 1.25f) st->t = 0.0f;
        return 1;
    }
    if (ev == ALG_WE_PAINT && info && info->canvas) {
        const alg_rect b = alg_widget_get_bounds(self);
        alg_canvas* c = info->canvas;
        alg_canvas_fill_round_rect(c, &b, 8.0f, rgba(248, 250, 252));
        alg_canvas_stroke_round_rect(c, &b, 8.0f, rgba(203, 213, 225), 1.0f);
        const float gx = b.x + 28, gy = b.y + 30, gw = b.w - 56, gh = b.h - 90;
        const alg_rect gr{gx, gy, gw, gh};
        alg_canvas_fill_rect(c, &gr, rgba(255, 255, 255));
        alg_canvas_stroke_rect(c, &gr, rgba(226, 232, 240), 1.0f);
        for (int i = 0; i < 48; ++i) {
            const float u0 = static_cast<float>(i) / 48.0f;
            const float u1 = static_cast<float>(i + 1) / 48.0f;
            const float v0 = alg_easing_eval(st->curve, u0);
            const float v1 = alg_easing_eval(st->curve, u1);
            algui_draw_styled_line(c, gx + u0 * gw, gy + gh - v0 * gh,
                                   gx + u1 * gw, gy + gh - v1 * gh, 2.2f,
                                   ALGUI_LINE_SOLID, rgba(37, 99, 235));
        }
        const float u = std::min(1.0f, st->t);
        const float evv = alg_easing_eval(st->curve, u);
        const float track_y = b.y + b.h - 32.0f;
        const alg_rect trk{gx, track_y - 3.0f, gw, 6.0f};
        alg_canvas_fill_round_rect(c, &trk, 3.0f, rgba(226, 232, 240));
        const float bx = gx + std::clamp(evv, -0.1f, 1.1f) * gw;
        const alg_rect dot{bx - 10.0f, track_y - 10.0f, 20.0f, 20.0f};
        alg_canvas_fill_round_rect(c, &dot, 10.0f, rgba(234, 88, 12));
        return 1;
    }
    return 0;
}

void demo_easing_window(SubWindowCtx& ctx, alg_engine eng, const alg_rect& s) {
    static bool s_reg = false;
    if (!s_reg) {
        alg_widget_class cls{};
        cls.struct_size = sizeof(cls);
        cls.class_name_utf8 = "gallery.easing_canvas";
        cls.user_data_size = static_cast<uint32_t>(sizeof(EasingCanvasPod));
        cls.proc = &easing_canvas_proc;
        alg_widget_class_register(eng, &cls);
        s_reg = true;
    }
    make_label(ctx.root, s.x, s.y, s.w, 20, "33 条内置缓动曲线实时可视化 + 窗口置顶 / NativeHost 能力",
               12.0f, rgba(51, 65, 85), 600);
    const alg_rect ecr{s.x, s.y + 30, s.w, 240};
    alg_widget ec = alg_widget_create_ex(ctx.root, "gallery.easing_canvas", &ecr);

    alg_widget b_top = make_btn(ctx.root, s.x, s.y + 286, 170, 34, "切换本子窗置顶 (Topmost)",
                                rgba(239, 246, 255), rgba(29, 78, 216));
    alg_button_on_click(b_top, [](alg_widget button, void*) {
        alg_window_toggle_topmost(alg_widget_window(button));
    }, nullptr);

    const alg_rect nhr{s.x, s.y + 332, s.w, 40};
    alg_widget nh = alg_native_host_create(ctx.root, &nhr);
    const auto hinfo = alg_native_host_handle(nh);
    make_label(ctx.root, s.x + 184, s.y + 292, s.w - 184, 24,
               hinfo.handle ? "已创建原生子窗口" : "当前环境未创建原生子窗口", 11.0f, rgba(71, 85, 105));

    ctx.inspector.targets = {ec};
    ctx.inspector.add_category("缓动曲线切换");
    ctx.inspector.add_custom_enum("缓动函数", "33 条内置缓动曲线代表档",
        "Linear\nInOutCubic\nOutBack(回弹)\nOutBounce(弹跳)\nOutElastic(弹性)\nSpring(弹簧)", 2,
        [](const std::vector<alg_widget>& ts, int32_t idx) {
            const int32_t curves[6] = {
                ALG_EASE_LINEAR, ALG_EASE_IN_OUT_CUBIC, ALG_EASE_OUT_BACK,
                ALG_EASE_OUT_BOUNCE, ALG_EASE_OUT_ELASTIC, ALG_EASE_SPRING
            };
            if (ts.empty()) return;
            auto* pod = static_cast<EasingCanvasPod*>(alg_widget_user_data(ts[0]));
            if (pod) { pod->curve = curves[idx % 6]; pod->t = 0.0f; alg_widget_invalidate(ts[0]); }
        });
    ctx.inspector.add_custom_bool("运行动画", "播放或暂停缓动演示", true,
        [](const std::vector<alg_widget>& ts, int32_t on) {
            if (ts.empty()) return;
            auto* pod = static_cast<EasingCanvasPod*>(alg_widget_user_data(ts[0]));
            if (pod) {
                pod->running = on;
                if (on) alg_widget_request_frame(ts[0], 16.0f);
            }
        });
}

} // namespace

void register_advanced_demos(std::vector<DemoEntry>& out) {
    auto add = [&](int32_t cat, int32_t ico, alg_color acc, const char* tile,
                   const char* title, const char* desc, SubWindowBuilder fn) {
        DemoEntry e{};
        e.id = static_cast<int32_t>(out.size()) + 1;
        e.category = cat;
        e.icon_id = ico;
        e.accent = acc;
        e.tile_title = tile;
        e.sub_title = title;
        e.sub_desc = desc;
        e.builder = std::move(fn);
        out.push_back(std::move(e));
    };
    // Category 3: 反馈与弹窗
    add(3, 11, rgba(22, 163, 74),  "进度条与环",   "线性进度条与环形进度", "平滑进条/环形进度条 + 滑块实时联动与配色", demo_progress);
    add(3, 12, rgba(139, 92, 246), "滑块与加载",   "滑块条与加载动画", "双向范围滑块与多点旋转 Spinner 加载动画", demo_slider_spinner);
    add(3, 13, rgba(234, 88, 12),  "消息框",       "任务消息框（TaskDialog）", "指令/正文/复选/展开区/进度条全功能模拟模态消息框", demo_message_dialog);
    add(3, 14, rgba(37, 99, 235),  "文件与字体框", "跨平台文件与字体对话框", "纯自绘文件浏览器与中文字号字体选择器", demo_file_font_dialogs);
    add(3,  3, rgba(14, 116, 144), "查找替换",     "查找与替换面板", "全字匹配/大小写/方向查找与一键替换", demo_find_replace);
    add(3, 13, rgba(217, 119, 6),  "气泡与Toast",  "Tooltip / Toast / 页码胶囊", "气泡提示、自动淡出通知与长卷悬浮页码胶囊", demo_tooltip_toast);

    // Category 4: 图表、媒体与办公设计器套件
    add(4, 15, rgba(236, 72, 153), "颜色选择器",   "色板与弹层取色器", "8×6 调色板 + HSV 矩阵 + 亮度条 + 弹层取色", demo_color_picker);
    add(4, 16, rgba(37, 99, 235),  "月历日期框",   "月历与下拉日期框", "42 格月历视图与可下拉日期选择框", demo_calendar_date);
    add(4, 23, rgba(16, 185, 129), "图片轮播",     "图片预览与轮播控件", "多图轮播指示点、左右箭头与键盘翻页", demo_image_view);
    add(4, 17, rgba(59, 130, 246), "折线图",       "折线趋势图（LineChart）", "平滑折线与数据节点实时可视化", demo_line_chart);
    add(4, 19, rgba(245, 158, 11), "3D 饼图",      "3D 饼图与环形图", "3D 立体厚度、扇区炸裂分离与动态环形比例", demo_pie_chart);
    add(4, 18, rgba(14, 165, 233), "3D 柱状图",    "3D 多系列柱状图", "簇状/堆叠切换、3D 景深与柱顶数值标签", demo_bar_chart);
    add(4,  6, rgba(30, 64, 175),  "斜线复合表",   "斜线表头复合边框报表", "2/3/4 区斜线表头、复合边框拐角衔接与底纹浮层", demo_slash_table);
    add(4, 20, rgba(71, 85, 105),  "刻度标尺",     "自适应刻度标尺（Ruler）", "横纵标尺、多单位切换、缩进滑块与实时游标线", demo_ruler);
    add(4,  4, rgba(124, 58, 237), "微选择器族",   "矩阵 / 线型 / 底纹 / 箭头", "所见即所得表格矩阵与样式选择器族", demo_pickers);
    add(4,  8, rgba(5, 150, 105),  "工作表标签",   "梯形工作表标签栏", "Excel 风格梯形多色标签、分隔条与同行横滚", demo_sheet_tabs);
    add(4,  9, rgba(99, 102, 241), "矢量画布",     "矢量画布与 8 向手柄", "流程图元、8 向缩放柄、顶部旋转柄与吸附网格", demo_vector_canvas);
    add(4, 23, rgba(220, 38, 38),  "艺术字与印章", "特效艺术字与电子印章", "6 种特效艺术字与弧形/椭圆矢量电子印章", demo_art_seal);

    // Category 5: 高阶工作台与内核特性
    add(5, 21, rgba(30, 58, 138),  "代码编辑器",   "结构化代码编辑器", "行号/折叠槽/网格/流程线与多词法配色", demo_code_editor);
    add(5, 21, rgba(15, 23, 42),   "日志控制台",   "控制台与日志输出框", "分级着色日志、自动粘底与内嵌命令输入行", demo_console);
    add(5, 22, rgba(37, 99, 235),  "MDI 多文档",   "MDI 多文档工作区", "窗口内多子文档层叠、拖拽、最大化与主题切换", demo_mdi);
    add(5, 22, rgba(79, 70, 229),  "Dock 停靠栏",  "VS 风格可停靠工作台", "左右上下停靠拆分、多标签与底部卡片风格", demo_dock);
    add(5, 15, rgba(16, 185, 129), "声明式换肤",   "用 JSON 和 CSS 切换主题", "不重建控件实时切换多套 CSS 皮肤", demo_declarative);
    add(5, 17, rgba(234, 88, 12),  "缓动与宿主",   "33 条缓动动画与窗口特性", "缓动曲线实时动画、置顶切换与跨平台 NativeHost", demo_easing_window);
}

} // namespace gallery
