/* AlGUI 扩展控件 · 弹层、提示、下拉框和菜单 */
#ifndef ALGUI_POPUP_H
#define ALGUI_POPUP_H

#include <algui/algui_items.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 气泡提示（algui.tooltip）。同一窗口中的多个控件可共用提示服务。
   提示默认在宿主下方显示，空间不足时移至上方。提示不抢占焦点，不拦截点击，不改变宿主激活状态。 */
#define ALGUI_CLASS_TOOLTIP      "algui.tooltip"

/* 色：提示底色（缺省深色 #22262B） */
#define ALGUI_STYLE_TOOLTIP_BG       "tooltip-background"
/* 色：提示文字色（缺省 #F2F4F8） */
#define ALGUI_STYLE_TOOLTIP_COLOR    "tooltip-color"
/* 色：提示描边（缺省透明 = 不画） */
#define ALGUI_STYLE_TOOLTIP_BORDER   "tooltip-border"
/* 数：圆角（缺省 6） */
#define ALGUI_STYLE_TOOLTIP_RADIUS   "tooltip-radius"
/* 数：内边距（缺省 8 / 6） */
#define ALGUI_STYLE_TOOLTIP_PAD_X    "tooltip-pad-x"
#define ALGUI_STYLE_TOOLTIP_PAD_Y    "tooltip-pad-y"
/* 数：相对宿主左沿 / 下沿的偏移（缺省 2 / 12；即 x = 宿主左 + off_x、y = 宿主下 + off_y）
 * —— 落在指针旁边但不压指针，免得自己把自己顶掉 */
#define ALGUI_STYLE_TOOLTIP_OFFSET_X "tooltip-offset-x"
#define ALGUI_STYLE_TOOLTIP_OFFSET_Y "tooltip-offset-y"
/* 首次显示、自动隐藏和再次显示的延迟，默认分别为 500、5000 和 100 毫秒。 */
#define ALGUI_STYLE_TOOLTIP_INITIAL_MS "tooltip-initial-delay"
#define ALGUI_STYLE_TOOLTIP_AUTOPOP_MS "tooltip-autopop-delay"
#define ALGUI_STYLE_TOOLTIP_RESHOW_MS  "tooltip-reshow-delay"
/* 最大宽度，默认 320。超宽时按字符簇折行，西文优先在空格处折行。 */
#define ALGUI_STYLE_TOOLTIP_MAX_W    "tooltip-max-width"

/* 为宿主设置提示，再次设置将替换原文本。返回当前提示控件，尚未创建或设置失败时返回 0。 */
ALG_API alg_widget ALG_CALL algui_tooltip_attach(alg_widget target, const char* text_utf8);
/* 摘掉宿主的提示（正显示着就顺手收起来）。返回 1/0 */
ALG_API int32_t ALG_CALL algui_tooltip_detach(alg_widget target);
/* 改宿主那条提示的文本（空串/NULL = 等于摘掉） */
ALG_API int32_t ALG_CALL algui_tooltip_set_text(alg_widget target, const char* text_utf8);
/* 取宿主那条提示的文本（没挂返回 NULL） */
ALG_API const char* ALG_CALL algui_tooltip_text(alg_widget target);
/* 立即显示或隐藏，忽略延迟。 */
ALG_API void ALG_CALL algui_tooltip_show(alg_widget target);
ALG_API void ALG_CALL algui_tooltip_hide(alg_widget target);
/* 这个宿主的提示现在显示着没有（1/0） */
ALG_API int32_t ALG_CALL algui_tooltip_visible(alg_widget target);
/* 当前显示的提示控件句柄，未显示时返回 0。 */
ALG_API alg_widget ALG_CALL algui_tooltip_widget(alg_widget target);

/* 弹层（algui.popup）在窗口内显示内容容器，不受宿主控件的布局和裁剪影响，超出窗口的部分会被裁剪。
   点击弹层外部关闭。Esc 键由当前焦点控件或调用方处理。 */
/* 弹层承载模式（alg_popup_desc.flags；0 = 默认窗内根控件弹层，兼容旧 struct_size） */
#define ALGUI_POPUP_IN_WINDOW  0x0u  /* 窗内根控件弹层（零额外 OS 窗口） */
#define ALGUI_POPUP_OS_WINDOW  0x1u  /* 独立跨窗口非激活置顶 OS 弹窗（可越出宿主窗口边界） */
#define ALGUI_POPUP_AUTO_OS    0x2u  /* 请求矩形越出宿主窗口客户区时自动升格为独立 OS 弹窗 */

/* 至少包含完整的 close_on_outside。未完整提供的 parent_popup 和 flags 分别按 0 处理。 */
typedef struct alg_popup_desc {
    uint32_t    struct_size;      /* = sizeof(alg_popup_desc) */
    alg_widget owner;            /* 谁弹的（必需：靠它找到窗口与做生命周期联动） */
    float       x, y, w, h;       /* 内容容器的位置与尺寸（窗口坐标） */
    /* 非 0 = 点到底板（弹层外面）就关。0 = 只能显式关（做模态引导那种） */
    int32_t     close_on_outside;
    /* 父弹层的内容容器，0 表示顶层。可用于创建子菜单。点击外部时整组关闭。 */
    alg_widget parent_popup;
    /* 向后兼容末尾追加字段：ALGUI_POPUP_* 组合（旧调用方未填按 0 = 窗内弹层处理）。 */
    uint32_t    flags;
} alg_popup_desc;

/* 打开弹层并返回内容容器，失败返回 0。同一级仅保留一层。通过 parent_popup 打开子层时保留父层。 */
ALG_API alg_widget ALG_CALL algui_popup_open(const alg_popup_desc* desc);
/* 传入底板句柄会关闭整组弹层。传入子层内容容器只关闭该层及其下级，父层保持打开。关闭后相应控件句柄失效。 */
ALG_API void        ALG_CALL algui_popup_close(alg_widget popup);
/* 这个 owner 现在有开着的弹层吗（整条链上任一层都算） */
ALG_API int32_t     ALG_CALL algui_popup_is_open(alg_widget owner);
/* 顶层弹层的内容容器，无弹层时返回 0。 */
ALG_API alg_widget ALG_CALL algui_popup_top(void);
/* 某一层的父层（0 = 顶层或不是弹层） */
ALG_API alg_widget ALG_CALL algui_popup_parent(alg_widget popup);
/* 承载该弹层内容面板的窗口（窗内模式 = 宿主窗口；跨窗口 OS 弹层 = 独立弹出窗口）。 */
ALG_API alg_window ALG_CALL algui_popup_window(alg_widget popup);
/* 该弹层是否由独立跨窗口 OS 弹窗承载（1 = 是，0 = 窗内弹层）。 */
ALG_API int32_t     ALG_CALL algui_popup_is_os_window(alg_widget popup);

/* 弹层的样式属性（都走通用样式属性，所以能写进 CSS） */
#define ALGUI_STYLE_POPUP_BG      "popup-bg"       /* 色：内容容器底色，默认近白 */
#define ALGUI_STYLE_POPUP_BORDER  "popup-border"   /* 色：描边色 */
#define ALGUI_STYLE_POPUP_RADIUS  "popup-radius"   /* 数：圆角，默认 8 */
#define ALGUI_STYLE_POPUP_PAD     "popup-pad"      /* 数：内容容器内边距，默认 4 */

/* 组合框（algui.combo_box）。只读模式下仅允许选择列表项。
   点击框体、Alt 加下方向键或空格键打开列表。上下键可直接换值，回车确认并关闭。
   Esc 或点击其他位置关闭列表，Tab 关闭列表并继续焦点导航。 */
#define ALGUI_CLASS_COMBO_BOX "algui.combo_box"

#define ALGUI_STYLE_COMBO_ARROW      "combo-arrow"      /* 色：右侧小三角 */
#define ALGUI_STYLE_COMBO_POPUP_H    "combo-popup-h"    /* 弹层最大高度，默认 130 像素。 */
#define ALGUI_STYLE_COMBO_POPUP_ITEMS "combo-popup-items" /* 最大可见条目数，默认 5。 */
#define ALGUI_STYLE_COMBO_POPUP_W    "combo-popup-w"    /* 下拉列表宽度，0 表示与组合框同宽。 */
#define ALGUI_STYLE_COMBO_ROW_H      "combo-row-h"      /* 下拉列表行高，默认 24。 */
#define ALGUI_STYLE_COMBO_POPUP_BG   "combo-popup-bg"   /* 色：弹层底色（不给则用框体自己的 background） */
#define ALGUI_STYLE_COMBO_POPUP_BORDER "combo-popup-border" /* 色：弹层描边（不给则用框体自己的 border-color） */
#define ALGUI_STYLE_COMBO_SELECT_BG  "combo-select-bg"  /* 色：弹层里选中行的底色 */
#define ALGUI_STYLE_COMBO_HOVER_BG   "combo-hover-bg"   /* 悬停行底色，默认浅灰。 */
#define ALGUI_STYLE_COMBO_TEXT       "combo-text"       /* 色：框里文字（未给则用 text-color） */
#define ALGUI_STYLE_COMBO_PLACEHOLDER "combo-placeholder" /* 串：没选任何项时框里显示什么 */

/* 用固定项（等价 list_view 的简单模型）：追加一条，返回下标（失败 -1）。
   注意：项多（几百以上）或数据会变时请改用 set_model —— 固定项是"库替你存字符串"，
   而库的立场一直是不拥有业务数据。 */
ALG_API int32_t ALG_CALL algui_combo_box_add_item(alg_widget widget, const char* text_utf8);
/* 查询指定单元格的编辑器类型。优先使用模型的 cell_editor，其次使用列定义。display 为显示行号，分组标题使用列定义。 */
ALG_API int32_t ALG_CALL algui_list_view_cell_editor(alg_widget widget, int32_t display,
                                                     int32_t column);
/* 用模型（就是 `algui.list_view` 那套 `alg_item_model`，取第 0 列的文字当显示值）。
   传 NULL = 回到内置固定项。 */
ALG_API void    ALG_CALL algui_combo_box_set_model(alg_widget widget, const alg_item_model* model);
/* 条目数（固定项数，或模型报的总数） */
ALG_API int32_t ALG_CALL algui_combo_box_count(alg_widget widget);
/* 当前值：返回的是条目 id（与 `algui_list_view_selected` 同一套语义）；没选 = -1 */
ALG_API int32_t ALG_CALL algui_combo_box_selected(alg_widget widget);
ALG_API void    ALG_CALL algui_combo_box_set_selected(alg_widget widget, int32_t id);
/* 当前值的文字（取进调用方给的缓冲；返回写进去的字节数）。没选 → 写占位文字（可能为空） */
ALG_API int32_t ALG_CALL algui_combo_box_selected_text(alg_widget widget, char* buf, int32_t cap);
ALG_API int32_t ALG_CALL algui_combo_box_is_open(alg_widget widget);
ALG_API void    ALG_CALL algui_combo_box_set_open(alg_widget widget, int32_t open);
ALG_API void    ALG_CALL algui_combo_box_close(alg_widget widget);
/* 通过鼠标、方向键或回车改变选中值后调用一次。值未改变时不触发。 */
typedef void (ALG_CALL *algui_combo_box_change_fn)(alg_widget widget, int32_t id, void* user);
ALG_API void    ALG_CALL algui_combo_box_on_change(alg_widget widget,
                                                   algui_combo_box_change_fn fn, void* user);
/* 创建弹层之前调用，可在回调中更新条目。返回非零值取消本次弹出。 */
typedef int32_t (ALG_CALL *algui_combo_box_dropdown_fn)(alg_widget widget, void* user);
ALG_API void    ALG_CALL algui_combo_box_on_dropdown(alg_widget widget,
                                                     algui_combo_box_dropdown_fn fn, void* user);
/* 从 from 开始向后按文字前缀查找，到末尾后从头继续。from 为负值时从第一项开始。
   ASCII 字母不区分大小写。找到时返回条目 ID，否则返回 -1。 */
ALG_API int32_t ALG_CALL algui_combo_box_find(alg_widget widget, const char* prefix_utf8,
                                              int32_t from);
/* 下拉列表所在的弹层内容容器句柄。 */
ALG_API alg_widget ALG_CALL algui_combo_box_popup(alg_widget widget);
/* editable 非零时允许在组合框内输入文本。点击右侧箭头可打开或关闭下拉列表。 */
ALG_API void        ALG_CALL algui_combo_box_set_editable(alg_widget widget, int32_t editable);
ALG_API int32_t     ALG_CALL algui_combo_box_editable(alg_widget widget);
/* 读写可编辑组合框文本（非编辑模式下 text 退回 selected_text）。 */
ALG_API void        ALG_CALL algui_combo_box_set_text(alg_widget widget, const char* text_utf8);
ALG_API int32_t     ALG_CALL algui_combo_box_text(alg_widget widget, char* buf, int32_t cap);
/* 用户输入发生变化时调用。选择列表项回填文本时不触发。 */
typedef void (ALG_CALL *algui_combo_box_text_fn)(alg_widget widget, const char* text_utf8, void* user);
ALG_API void        ALG_CALL algui_combo_box_on_text_change(alg_widget widget,
                                                            algui_combo_box_text_fn fn, void* user);
/* 可编辑模式下的内嵌单行编辑框句柄（未开启编辑模式返回 NULL）。 */
ALG_API alg_widget ALG_CALL algui_combo_box_edit_part(alg_widget widget);

/* 菜单（algui.menu）。用 alg_widget_create_ex 创建 ALGUI_CLASS_MENU 作为条目容器，添加条目后调用 algui_menu_popup(menu, x, y) 显示。
   条目通过 ID 和父 ID 组成多级菜单。支持键盘导航、前缀查找及长菜单滚动。 */
#define ALGUI_CLASS_MENU "algui.menu"

/* 条目标志（可组合） */
#define ALGUI_MENU_ITEM_DISABLED 0x1   /* 灰掉、不可选、键盘跳过 */
#define ALGUI_MENU_ITEM_CHECK    0x2   /* 左槽画勾 */
#define ALGUI_MENU_ITEM_RADIO    0x4   /* 左槽画圆点（单选组） */
#define ALGUI_MENU_ITEM_SEP      0x8   /* 分隔条（文本/图标忽略） */
#define ALGUI_MENU_ITEM_HIDDEN   0x10  /* 不显示、不占位 */
#define ALGUI_MENU_ITEM_SUB      0x20  /* 有子菜单（右侧画三角 →） */

/* 往某一层加条目：parent_id = 父条目 id（-1 = 最外层）；返回条目 id（>= 0），失败 -1。
   id 是稠密的（= 加入顺序），层级靠 parent_id 表达 —— 一层就是一张平表。 */
ALG_API int32_t     ALG_CALL algui_menu_add_item(alg_widget menu, int32_t parent_id,
                                                 const char* text_utf8, int32_t flags);
ALG_API int32_t     ALG_CALL algui_menu_add_separator(alg_widget menu, int32_t parent_id);
ALG_API void        ALG_CALL algui_menu_clear(alg_widget menu);
ALG_API int32_t     ALG_CALL algui_menu_item_count(alg_widget menu);
/* 条目文本（返回的指针只在下次改它之前有效；越界返回 ""） */
ALG_API const char* ALG_CALL algui_menu_item_text(alg_widget menu, int32_t id);
ALG_API void        ALG_CALL algui_menu_set_item_text(alg_widget menu, int32_t id,
                                                      const char* text_utf8);
/* 右侧快捷键提示文字，如 Ctrl+S。 */
ALG_API void        ALG_CALL algui_menu_set_item_shortcut(alg_widget menu, int32_t id,
                                                          const char* shortcut_utf8);
ALG_API void        ALG_CALL algui_menu_set_item_icon(alg_widget menu, int32_t id,
                                                      alg_image icon);
ALG_API void        ALG_CALL algui_menu_set_item_flags(alg_widget menu, int32_t id,
                                                       int32_t flags);
ALG_API int32_t     ALG_CALL algui_menu_item_flags(alg_widget menu, int32_t id);
ALG_API void        ALG_CALL algui_menu_set_item_check(alg_widget menu, int32_t id,
                                                       int32_t checked);
ALG_API int32_t     ALG_CALL algui_menu_is_item_check(alg_widget menu, int32_t id);

/* 弹出：在窗口坐标 (x,y) 弹这个菜单（越界会自动翻转/收窄）。返回 1 = 弹出成功 */
ALG_API int32_t     ALG_CALL algui_menu_popup(alg_widget menu, float x, float y);
/* 关掉整条链（含所有子菜单） */
ALG_API void        ALG_CALL algui_menu_close(alg_widget menu);
/* 最上层菜单的内容容器，未显示时返回 0。 */
ALG_API alg_widget ALG_CALL algui_menu_popup_widget(alg_widget menu);
/* 当前有几层（0 = 没弹；子菜单每开一层 +1） */
ALG_API int32_t     ALG_CALL algui_menu_levels(alg_widget menu);

/* 选中回调：点中或回车选中一个可选条目时回调一次（分隔条/禁用项不回调） */
typedef void (ALG_CALL *algui_menu_pick_fn)(alg_widget menu, int32_t id, void* user);
ALG_API void        ALG_CALL algui_menu_on_pick(alg_widget menu, algui_menu_pick_fn fn,
                                                void* user);

/* 菜单样式属性 */
#define ALGUI_STYLE_MENU_ITEM_H   "menu-item-h"    /* 条目高度，默认 24。 */
#define ALGUI_STYLE_MENU_SEP_H    "menu-sep-h"     /* 分隔条高度，默认 9。 */
#define ALGUI_STYLE_MENU_LEFT_W   "menu-left-w"    /* 左侧图标和勾选标记区域的宽度，默认 26。 */
#define ALGUI_STYLE_MENU_PAD      "menu-pad"       /* 数：内边距，默认 4 */
#define ALGUI_STYLE_MENU_WIDTH    "menu-width"     /* 数：固定宽；0 = 按内容自动量，默认 0 */
#define ALGUI_STYLE_MENU_BG       "menu-bg"        /* 色：底 */
#define ALGUI_STYLE_MENU_BORDER   "menu-border"    /* 色：描边 */
#define ALGUI_STYLE_MENU_TEXT     "menu-text"      /* 色：文字 */
#define ALGUI_STYLE_MENU_DISABLED "menu-disabled"  /* 色：禁用文字 */
#define ALGUI_STYLE_MENU_SHORTCUT "menu-shortcut"  /* 色：快捷键文字 */
#define ALGUI_STYLE_MENU_HOVER    "menu-hover"     /* 色：悬停/高亮条目底 */
#define ALGUI_STYLE_MENU_ARROW    "menu-arrow"     /* 色：子菜单三角 */
#define ALGUI_STYLE_MENU_CHECK    "menu-check"     /* 色：勾 / 圆点 */
#define ALGUI_STYLE_MENU_SEP      "menu-sep"       /* 色：分隔线 */

/* 菜单条（algui.menu_bar）。每个按钮关联一个分层菜单。打开后可悬停或按左右方向键切换菜单。 */
#define ALGUI_CLASS_MENU_BAR "algui.menu_bar"

/* 加一个顶栏按钮，并把它与某个菜单绑定（menu 之后由 `algui_menu_*` 填条目）；NULL 表示禁用。
   返回按钮下标（>=0），失败 -1。 */
ALG_API int32_t     ALG_CALL algui_menu_bar_add(alg_widget bar, const char* text_utf8,
                                                alg_widget menu);
ALG_API void        ALG_CALL algui_menu_bar_clear(alg_widget bar);
ALG_API int32_t     ALG_CALL algui_menu_bar_count(alg_widget bar);
ALG_API alg_widget  ALG_CALL algui_menu_bar_menu(alg_widget bar, int32_t index);
/* 展开指定按钮的菜单。index 为 -1 时全部收起。状态变化时返回 1。 */
ALG_API int32_t     ALG_CALL algui_menu_bar_set_open(alg_widget bar, int32_t index);
/* 当前展开的是第几个（-1 = 没展开） */
ALG_API int32_t     ALG_CALL algui_menu_bar_open(alg_widget bar);
/* 第 index 个菜单按钮的窗口坐标矩形。 */
ALG_API int32_t     ALG_CALL algui_menu_bar_item_rect(alg_widget bar, int32_t index,
                                                      alg_rect* out_rect);

/* 菜单条样式属性 */
#define ALGUI_STYLE_MENU_BAR_PAD     "menu-bar-pad"      /* 数：按钮左右内边距，默认 12 */
#define ALGUI_STYLE_MENU_BAR_INSET_Y "menu-bar-inset-y"  /* 数：悬停底色上下内缩，默认 0 */
#define ALGUI_STYLE_MENU_BAR_GAP     "menu-bar-gap"      /* 数：按钮间距，默认 2 */
#define ALGUI_STYLE_MENU_BAR_BG      "menu-bar-bg"       /* 色：条底（默认透明，露出宿主） */
#define ALGUI_STYLE_MENU_BAR_TEXT    "menu-bar-text"     /* 色：按钮文字 */
#define ALGUI_STYLE_MENU_BAR_HOVER   "menu-bar-hover"    /* 色：悬停底色 */
#define ALGUI_STYLE_MENU_BAR_OPEN_BG "menu-bar-open-bg"  /* 色：展开时底色 */
#define ALGUI_STYLE_MENU_BAR_OPEN_FG "menu-bar-open-fg"  /* 色：展开时文字 */
#define ALGUI_STYLE_MENU_BAR_LINE    "menu-bar-line"     /* 色：底部分隔线 */
#define ALGUI_STYLE_MENU_BAR_HOVER_MS "menu-bar-hover-ms" /* 悬停切换已打开菜单的延迟，默认 500 毫秒。 */

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* ALGUI_POPUP_H */
