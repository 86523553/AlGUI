/* AlGUI 扩展控件 · 编辑框 */
#ifndef ALGUI_EDIT_H
#define ALGUI_EDIT_H

#include <algui/algui_scroll.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ALGUI_CLASS_EDIT_BOX     "algui.edit_box"

/* 编辑框 */
/* alg_widget_get_text 和 alg_widget_set_text 分别读取和设置编辑框的原文。
   JSON 的 text 作为初始值。密码模式仅影响显示，读取时仍返回明文。 */

/* 光标位置按字符簇计数，0 为文本开头。组合音标、变体选择符、ZWJ 连字、肤色修饰和旗帜均按簇处理。 */
ALG_API int32_t ALG_CALL algui_edit_box_caret(alg_widget widget);
ALG_API void    ALG_CALL algui_edit_box_set_caret(alg_widget widget, int32_t cluster_index);
/* 文本长度（按字符簇） */
ALG_API int32_t ALG_CALL algui_edit_box_length(alg_widget widget);

/* 选区两端按字符簇计数，起点为锚点，终点为光标。相等时无选区。保留选择方向。 */
ALG_API void    ALG_CALL algui_edit_box_selection(alg_widget widget, int32_t* start,
                                                  int32_t* end);
/* 设置选区：start == end 即"取消选区"（只留光标）。越界一律夹到 [0, 长度]。
   传 NULL 的 out 参数会被忽略（只要一个值时不必造一个临时变量）。 */
ALG_API void    ALG_CALL algui_edit_box_set_selection(alg_widget widget, int32_t start,
                                                      int32_t end);
/* 读写正文的 UTF-8 字节偏移，保留锚点与光标的方向。越界位置截到正文范围。
   读取时允许任一输出为空。成功返回 1，非编辑框返回 0。 */
ALG_API int32_t ALG_CALL algui_edit_box_selection_utf8(alg_widget widget, int32_t* anchor, int32_t* caret);
ALG_API int32_t ALG_CALL algui_edit_box_set_selection_utf8(alg_widget widget, int32_t anchor, int32_t caret);
/* 清选区（光标不动）。等价于 set_selection(caret, caret) */
ALG_API void    ALG_CALL algui_edit_box_clear_selection(alg_widget widget);
/* 选区起点（= 两端的较小值，0 基簇下标）。与 `algui_edit_box_caret` 配对用，
   省掉一次 `algui_edit_box_selection` 的临时变量。 */
ALG_API int32_t ALG_CALL algui_edit_box_selection_start(alg_widget widget);
/* 返回插入符矩形，采用控件局部坐标。x、y 为左上角，h 为行高。多行模式按视觉行计算 y。
   可用于定位输入法候选窗或补全面板。成功返回 1，非编辑框返回 0。 */
ALG_API int32_t ALG_CALL algui_edit_box_caret_rect(alg_widget widget, alg_rect* out);
/* 读取尚未提交的输入法组字串。out 为 NULL 时返回所需容量，含结尾 NUL。
   写入时返回 UTF-8 字节数，不含结尾 NUL。提交或取消组字后返回 0。 */
ALG_API int32_t ALG_CALL algui_edit_box_preedit(alg_widget widget, char* out, int32_t capacity);
/* 多行开关（= 样式属性 `multiline`）：非 0 时回车插入 `\n`、Home/End/上下键按视觉行走、
   PageUp/PageDown 生效。单行是"行表里只有一行"的退化情形，不是另一套引擎。 */
ALG_API void    ALG_CALL algui_edit_box_set_multiline(alg_widget widget, int32_t multiline);
/* 成功插入或删除文本的次数。 */
ALG_API int32_t ALG_CALL algui_edit_box_edit_count(alg_widget widget);
/* 插入符当前是否可见，随闪烁变化。请用 alg_widget_get_state 查询焦点状态。 */
ALG_API int32_t ALG_CALL algui_edit_box_caret_visible(alg_widget widget);

/* Ctrl+Z 撤销，Ctrl+Y 或 Ctrl+Shift+Z 重做。记录只保存受影响区间的前后内容。
   连续输入或退格按相邻位置合并，光标跳转或方向变化时新建记录。覆盖选区算一次操作。
   撤销或重做后选中受影响的区间。只读模式禁用撤销。alg_widget_set_text 清空编辑历史。 */
ALG_API int32_t ALG_CALL algui_edit_box_can_undo(alg_widget widget);
ALG_API int32_t ALG_CALL algui_edit_box_can_redo(alg_widget widget);
/* 成功返回 1，无可撤销记录或只读时返回 0。 */
ALG_API int32_t ALG_CALL algui_edit_box_undo(alg_widget widget);
ALG_API int32_t ALG_CALL algui_edit_box_redo(alg_widget widget);
/* 用户编辑改变文本后调用，包括粘贴、撤销、重做及输入法定稿。
   alg_widget_set_text 和输入法预编辑保持静默。传 NULL 解除回调。 */
ALG_API void ALG_CALL algui_edit_box_on_change(alg_widget widget, alg_click_fn fn, void* user);
/* 右键回调提供控件句柄与窗口坐标，应用可调用 algui_menu_popup 显示菜单。
   右键不改变光标和选区，不触发激活。回调返回非零值时停止传递。 */
typedef int32_t (ALG_CALL *algui_edit_box_context_menu_fn)(alg_widget widget, float x, float y,
                                                           void* user);
ALG_API void ALG_CALL algui_edit_box_on_context_menu(alg_widget widget,
                                                     algui_edit_box_context_menu_fn fn, void* user);
/* 全选、复制、剪切和粘贴。成功返回 1。只读模式禁止剪切和粘贴，密码模式禁止复制和剪切。
   粘贴遵守字符簇数量上限，单行编辑框仅取第一行。 */
ALG_API int32_t ALG_CALL algui_edit_box_copy(alg_widget widget);
ALG_API int32_t ALG_CALL algui_edit_box_cut(alg_widget widget);
ALG_API int32_t ALG_CALL algui_edit_box_paste(alg_widget widget);
ALG_API int32_t ALG_CALL algui_edit_box_delete(alg_widget widget);
ALG_API int32_t ALG_CALL algui_edit_box_select_all(alg_widget widget);
/* 清空两级栈（`alg_widget_set_text` 也走它）。`EM_EMPTYUNDOBUFFER` 的等价物 */
ALG_API void    ALG_CALL algui_edit_box_empty_undo(alg_widget widget);

/* 下面几个既是 setter，也是样式属性名：CSS 里照写同名属性即可
     edit { readonly: 1; password: 1; max-length: 20; placeholder: "请输入"; }
   这是"命名样式属性"设计的好处：控件的新属性不需要给样式层加任何映射代码。 */
#define ALGUI_STYLE_READONLY           "readonly"          /* 数字：非 0 = 只读 */
#define ALGUI_STYLE_PASSWORD           "password"          /* 数字：非 0 = 显示为掩码 */
#define ALGUI_STYLE_MAX_LENGTH         "max-length"        /* 数字：字符簇上限，<=0 = 不限 */
#define ALGUI_STYLE_PLACEHOLDER        "placeholder"       /* 串：文本为空时显示的提示 */
#define ALGUI_STYLE_PLACEHOLDER_COLOR  "placeholder-color" /* 色：提示文字颜色 */
#define ALGUI_STYLE_CARET_COLOR        "caret-color"       /* 色：光标颜色（缺省同文本色） */
#define ALGUI_STYLE_CARET_BLINK        "caret-blink"       /* 数字：闪烁半周期(ms)，0 = 常亮 */
/* 选中背景色。浅色主题默认 #BBD3F5，深色主题默认 #2E4A75。 */
#define ALGUI_STYLE_SELECTION_COLOR    "selection-color"
/* 数：失焦时是否绘制选区。编辑框默认 0（隐藏），1 时使用失焦选中色。
 * 只影响绘制，锚点和光标位置保留。 */
#define ALGUI_STYLE_SELECTION_KEEP_ON_BLUR "selection-keep-on-blur"
/* 保留失焦选区时使用的底色，默认浅灰。可用 selection-keep-on-blur 控制是否保留选区高亮。 */
#define ALGUI_STYLE_SELECTION_BLURRED_COLOR "selection-blurred-color"
/* 聚焦时选中文字的颜色。未设置时使用常规文字色。 */
#define ALGUI_STYLE_SELECTION_TEXT_COLOR "selection-text-color"
/* 失焦时选中文字的颜色。未设置时依次回退到 selection-text-color 和常规文字色。 */
#define ALGUI_STYLE_SELECTION_BLURRED_TEXT_COLOR "selection-blurred-text-color"
/* 撤销栈容量，默认 200 条，最多 256 条。非正值使用容量上限。超出容量时丢弃最旧的记录。 */
#define ALGUI_STYLE_UNDO_LIMIT         "undo-limit"
/* 非零值启用多行输入，回车插入换行符。默认为单行。 */
#define ALGUI_STYLE_MULTILINE          "multiline"
/* 多行模式下非零值启用软换行，超宽时自动折行。默认横向滚动。 */
#define ALGUI_STYLE_WORD_WRAP          "word-wrap"
/* 非零值时只接受 ASCII 数字 0 至 9，粘贴和输入法提交也遵循此规则。默认关闭。 */
#define ALGUI_STYLE_EDIT_DIGITS_ONLY   "edit-digits-only"
/* 数字：非 0 = 启用搜索框视觉模式（左侧矢量放大镜 + 有内容时右侧弹性 × 清除按钮 + 柔和聚焦光环）。
   缺省 0 = 保持传统编辑框 100% 一致的布局与几何，不影响普通输入与内联编辑器。 */
#define ALGUI_STYLE_SEARCH_MODE        "search-mode"
/* 保留此属性以兼容旧代码。制表位由排版引擎决定，此属性不影响宽度。 */
#define ALGUI_STYLE_TAB_SIZE           "tab-size"

ALG_API void ALG_CALL algui_edit_box_set_readonly(alg_widget widget, int32_t readonly);
ALG_API void ALG_CALL algui_edit_box_set_password(alg_widget widget, int32_t password);
ALG_API void ALG_CALL algui_edit_box_set_max_length(alg_widget widget, int32_t clusters);
ALG_API void ALG_CALL algui_edit_box_set_placeholder(alg_widget widget, const char* text_utf8);
/* 设置焦点，等同于 alg_widget_set_focus。 */
ALG_API void ALG_CALL algui_edit_box_focus(alg_widget widget);
/* 触发微交互拒绝抖动：±4px 阻尼弹簧水平抖动 + 约 320ms 柔和红色边框闪光，不丢失焦点。 */
ALG_API void ALG_CALL algui_edit_box_shake(alg_widget widget);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* ALGUI_EDIT_H */
