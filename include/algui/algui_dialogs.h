/* AlGUI 扩展控件 · 消息、字体、查找替换和文件对话框 */
#ifndef ALGUI_DIALOGS_H
#define ALGUI_DIALOGS_H

#include <algui/algui_controls.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 消息框（algui.message_dialog）。在 algui_popup_open 返回的内容容器中创建，立即返回。
   支持标题、主指令、正文、页脚、展开区、勾选项、单选项、进度条及标准和自定义按钮。
   Enter 触发 default_button_id，Esc 触发 cancel_button_id。未设置取消按钮时 Esc 不关闭对话框。
   正文中的 <a href> 链接由超链接控件处理。关闭弹层后，对话框及子控件句柄失效。 */
#define ALGUI_CLASS_MESSAGE_DIALOG "algui.message_dialog"

/* 常用按钮标志。请使用下列常量，不能直接传入 Win32 MB_* 标志。 */
#define ALG_MDLG_BUTTON_OK      0x0001
#define ALG_MDLG_BUTTON_YES     0x0002
#define ALG_MDLG_BUTTON_NO      0x0004
#define ALG_MDLG_BUTTON_RETRY   0x0008
#define ALG_MDLG_BUTTON_CANCEL  0x0010
#define ALG_MDLG_BUTTON_CLOSE   0x0020

/* 事件（回调的 `event`；只有 BUTTON_CLICKED 会关闭对话框） */
#define ALG_MDLG_EVENT_BUTTON_CLICKED         1  /* 点了按钮：`value` = button_id */
#define ALG_MDLG_EVENT_VERIFICATION_CLICKED   2  /* 勾选项翻转（不关）：`value` = 新勾选态 */
#define ALG_MDLG_EVENT_EXPANDO_BUTTON_CLICKED 3  /* 展开/收起（不关）：`value` = 新展开态 */
#define ALG_MDLG_EVENT_NAVIGATED              4  /* 单选项变了（不关）：`value` = 新下标 */
#define ALG_MDLG_EVENT_HYPERLINK_CLICKED      5  /* 正文链接被激活（不关）：`value` = 链接下标 */

/* 自定义按钮数组按固定布局传递。 */
typedef struct alg_message_dialog_button {
    const char* text_utf8;       /* 按钮文字 */
    int32_t     id;              /* 回调里回传；必须 > 100（常用按钮占 1..32） */
} alg_message_dialog_button;

/* 消息、字体、查找替换和文件对话框的输入描述都须填完整尺寸。
   查询结果时也须提供完整对象，兼容整块清零的输出缓冲区。 */
typedef struct alg_message_dialog_desc {
    uint32_t    struct_size;            /* = sizeof(alg_message_dialog_desc) */
    const char* title;                  /* 可选标题。留空时标题栏不占空间。 */
    const char* instruction;            /* 主指令（第 2 级，大号，可空） */
    const char* content;                /* 正文（第 3 级；含 `<a href` 时交给 hyperlink 孩子） */
    const char* footer;                 /* 可选页脚。留空时隐藏。 */
    int32_t     common_buttons;         /* `ALG_MDLG_BUTTON_*` 位组合 */
    const alg_message_dialog_button* buttons;  /* 自定义按钮数组（可空） */
    int32_t     button_count;           /* 自定义按钮个数（合计上限 6） */
    int32_t     default_button_id;      /* 0 表示按 OK、YES、RETRY 顺序选择首个可用按钮。 */
    int32_t     cancel_button_id;       /* 0 表示 Esc 不关闭对话框。 */
    const char* verification_text;      /* 可选勾选项文本。留空时隐藏。 */
    int32_t     verification_checked;   /* 初始勾选态 */
    const char* expanded_text;          /* 可展开的内容。留空时隐藏展开区。 */
    const char* expanded_control_text;  /* 展开时的链接文本，默认为“更少”。 */
    const char* collapsed_control_text; /* 收起时的链接文本，默认为“更多”。 */
    const char* const* radios;          /* 单选项文本数组（可空） */
    int32_t     radio_count;            /* 单选项个数 */
    int32_t     radio_default;          /* 缺省选中下标（-1 = 不选） */
    int32_t     show_progress;          /* 非 0 = 装一个 `algui.progress_bar` 孩子 */
} alg_message_dialog_desc;

/* parent 必须是当前顶层弹层的内容容器。至少配置一个按钮，自定义按钮 id 必须大于 100 且互不重复。不满足条件时返回 0。 */
ALG_API alg_widget ALG_CALL algui_message_dialog_create(alg_widget parent,
                                                         const alg_message_dialog_desc* desc);
/* 结果与通知回调（`event` = `ALG_MDLG_EVENT_*`，`value` 含义见各事件注释） */
typedef void (ALG_CALL *algui_message_dialog_fn)(alg_widget dialog, int32_t event, int32_t value,
                                                 void* user);
ALG_API void ALG_CALL algui_message_dialog_on_result(alg_widget dialog,
                                                     algui_message_dialog_fn fn, void* user);
/* button_id 非零时先发送一次结果回调再关闭，为 0 时直接关闭。关闭后对话框及子控件句柄失效。 */
ALG_API void ALG_CALL algui_message_dialog_close(alg_widget dialog, int32_t button_id);

/* 勾选项：读/写勾选态（写不触发回调 —— 回调是"用户点的"，程序改的不算） */
ALG_API int32_t ALG_CALL algui_message_dialog_verification_checked(alg_widget dialog);
ALG_API int32_t ALG_CALL algui_message_dialog_set_verification_checked(alg_widget dialog,
                                                                      int32_t checked);
/* 读写当前单选项下标，-1 表示未选中。程序设置选中项不触发回调。 */
ALG_API int32_t ALG_CALL algui_message_dialog_radio_index(alg_widget dialog);
ALG_API int32_t ALG_CALL algui_message_dialog_set_radio_index(alg_widget dialog, int32_t index);

/* 按钮带：个数 / 第 index 个的 ID / 它的矩形（控件局部坐标，与手风琴 `*_rect` 同约定） */
ALG_API int32_t ALG_CALL algui_message_dialog_button_count(alg_widget dialog);
ALG_API int32_t ALG_CALL algui_message_dialog_button_id(alg_widget dialog, int32_t index);
ALG_API int32_t ALG_CALL algui_message_dialog_button_rect(alg_widget dialog, int32_t index,
                                                          alg_rect* out_rect);
/* 仅返回按钮区的命中结果。勾选项、展开链接和正文链接返回 -1。 */
ALG_API int32_t ALG_CALL algui_message_dialog_hit_button(alg_widget dialog, float x, float y);
ALG_API int32_t ALG_CALL algui_message_dialog_hover_button(alg_widget dialog);
/* 勾选项的矩形（控件局部；没勾选项返回 0）—— 它不在按钮带命中里，所以单给一个入口 */
ALG_API int32_t ALG_CALL algui_message_dialog_verification_rect(alg_widget dialog,
                                                               alg_rect* out_rect);

/* 可展开区：读 / 写（带动画，220ms InOutCubic；`mdlg-animation-ms=0` 即瞬时；
 * 收起 = 高度归零、不占位、不命中 —— 与手风琴同一条纪律） */
ALG_API int32_t ALG_CALL algui_message_dialog_expando_open(alg_widget dialog);
ALG_API int32_t ALG_CALL algui_message_dialog_set_expando_open(alg_widget dialog, int32_t open);
/* 进度条孩子句柄（`show_progress == 0` 时返回 NULL）；进度由调用方用既有 API 驱动 */
ALG_API alg_widget ALG_CALL algui_message_dialog_progress(alg_widget dialog);
/* 按内容重算一次尺寸并 `set_bounds`（展开区开合后想让对话框长高时调它）。返回 1/0 */
ALG_API int32_t ALG_CALL algui_message_dialog_resize_to_content(alg_widget dialog);

/* 样式属性（一律 `mdlg-` 前缀；子部件状态用"属性 + 代码优先级"，不用状态槽）-- */
#define ALGUI_STYLE_MDLG_MIN_W          "mdlg-min-w"          /* 数：320 */
#define ALGUI_STYLE_MDLG_MAX_W          "mdlg-max-w"          /* 数：560 */
#define ALGUI_STYLE_MDLG_MIN_H          "mdlg-min-h"          /* 数：160 */
#define ALGUI_STYLE_MDLG_PAD_X          "mdlg-pad-x"          /* 数：20 */
#define ALGUI_STYLE_MDLG_PAD_Y          "mdlg-pad-y"          /* 数：16 */
#define ALGUI_STYLE_MDLG_TITLE_BG       "mdlg-title-bg"       /* 色：透明 */
#define ALGUI_STYLE_MDLG_TITLE_COLOR    "mdlg-title-color"    /* 色：主题 */
#define ALGUI_STYLE_MDLG_INSTRUCTION_SIZE  "mdlg-instruction-size"  /* 数：18 */
#define ALGUI_STYLE_MDLG_INSTRUCTION_COLOR "mdlg-instruction-color" /* 色：主题 */
#define ALGUI_STYLE_MDLG_EXPANDO_INDICATOR "mdlg-expando-indicator" /* 数：0 三角 / 1 加减号 */
#define ALGUI_STYLE_MDLG_EXPANDO_BG     "mdlg-expando-bg"     /* 色：透明 */
#define ALGUI_STYLE_MDLG_BUTTON_H       "mdlg-button-h"       /* 数：22 */
#define ALGUI_STYLE_MDLG_BUTTON_MIN_W   "mdlg-button-min-w"   /* 数：60 */
#define ALGUI_STYLE_MDLG_BUTTON_GAP_X   "mdlg-button-gap-x"   /* 数：8 */
#define ALGUI_STYLE_MDLG_BUTTON_GAP_Y   "mdlg-button-gap-y"   /* 数：6 */
#define ALGUI_STYLE_MDLG_BUTTON_BG      "mdlg-button-bg"      /* 色：常态 */
#define ALGUI_STYLE_MDLG_BUTTON_HOVER_BG "mdlg-button-hover-bg"
#define ALGUI_STYLE_MDLG_BUTTON_PRESSED_BG "mdlg-button-pressed-bg"
#define ALGUI_STYLE_MDLG_BUTTON_COLOR   "mdlg-button-color"   /* 色：按钮文字 */
#define ALGUI_STYLE_MDLG_VERIFICATION_BOX "mdlg-verification-box"    /* 色：勾选框描边 */
#define ALGUI_STYLE_MDLG_VERIFICATION_CHECK_COLOR "mdlg-verification-check-color" /* 色：对勾 */
#define ALGUI_STYLE_MDLG_FOOTER_COLOR   "mdlg-footer-color"   /* 色：页脚文字 */
#define ALGUI_STYLE_MDLG_FOOTER_LINE_COLOR "mdlg-footer-line-color"  /* 色：透明 = 不画 */
#define ALGUI_STYLE_MDLG_ANIMATION_MS   "mdlg-animation-ms"   /* 数：220（0 = 瞬时） */

/* 字体对话框（algui.font_dialog）。在弹层中创建后调用 algui_font_dialog_resize_to_content 设置尺寸。
   创建函数立即返回，确定、应用和取消操作通过 on_result 通知。 */
#define ALGUI_CLASS_FONT_DIALOG "algui.font_dialog"
/* 可选现代主题令牌（设在 font_dialog 控件自身；未设时保持 Win32 经典浅灰外观）。
   标准属性 background-color / color / border-color 同样生效。 */
#define ALGUI_STYLE_FD_SURFACE    "font-dialog-surface"
#define ALGUI_STYLE_FD_BUTTON_BG  "font-dialog-button-bg"
#define ALGUI_STYLE_FD_ACCENT     "font-dialog-accent"

/* 字体对话框选项。请使用下列标志，不能直接传入 Win32 CF_* 标志。 */
#define ALG_FONT_EFFECTS        0x0001u /* = CF_EFFECTS：显示「效果」组（删除线/下划线/颜色） */
#define ALG_FONT_APPLY          0x0002u /* = CF_APPLY：显示「应用」按钮 */
#define ALG_FONT_SHOWHELP       0x0004u /* = CF_SHOWHELP：显示「帮助」按钮 */
#define ALG_FONT_LIMIT_SIZE     0x0008u /* = CF_LIMITSIZE：字号夹在 [size_min, size_max] */
#define ALG_FONT_NOSIMULATIONS  0x0010u /* = CF_NOSIMULATIONS：不合成该族缺失的字形 */
#define ALG_FONT_NO_FACE_SEL    0x0020u /* = CF_NOFACESEL：输出，字体名不在列表里 */
#define ALG_FONT_NO_STYLE_SEL   0x0040u /* = CF_NOSTYLESEL：输出，字形没选中 */
#define ALG_FONT_NO_SIZE_SEL    0x0080u /* = CF_NOSIZESEL：输出，字号没选中（用缺省 10 点） */
/* 启用中文字号时，在数字字号前列出八号至初号的 16 种字号。initial 为 NULL 时默认启用，传入 initial 时以指定标志为准。 */
#define ALG_FONT_CHINESE_SIZE   0x0100u

/* 输入和输出共用。point_size10 单位为十分之一点，size_min 和 size_max 单位为点。
   字体族留空时使用引擎默认值。字号、字重、字符集为 0 时分别使用 10 点、400、DEFAULT_CHARSET。 */
typedef struct alg_font_desc {
    uint32_t  struct_size;      /* = sizeof(alg_font_desc) */
    char      family_utf8[128]; /* ←→ LOGFONT.lfFaceName（UTF-8） */
    int32_t   point_size10;     /* ←→ CHOOSEFONT.iPointSize（1/10 点） */
    int32_t   weight;           /* ←→ LOGFONT.lfWeight（400 常规 / 700 粗体） */
    int32_t   italic;           /* ←→ LOGFONT.lfItalic */
    int32_t   underline;        /* 下划线，对应 LOGFONT.lfUnderline */
    int32_t   strikeout;        /* 删除线，对应 LOGFONT.lfStrikeOut */
    int32_t   charset;          /* ←→ LOGFONT.lfCharSet */
    alg_color color;            /* ←→ CHOOSEFONT.rgbColors（`ALG_FONT_EFFECTS` 时才动） */
    uint32_t  flags;            /* ALG_FONT_*；确定后在这里回写 *_SEL 位 */
    int32_t   size_min;         /* ALG_FONT_LIMIT_SIZE 指定的最小字号，单位为点 */
    int32_t   size_max;         /* ALG_FONT_LIMIT_SIZE 指定的最大字号，单位为点 */
} alg_font_desc;

#define ALGUI_FONT_DIALOG_CANCEL 0   /* 取消，不回填 */
#define ALGUI_FONT_DIALOG_OK     1   /* 确定，回填所选字体 */
#define ALGUI_FONT_DIALOG_APPLY  2   /* ← psh3「应用」：回填但不关（`ALG_FONT_APPLY` 才有） */

/* 结果回调。result 仅在确定或应用时有效，取消时不可读取。 */
typedef void (ALG_CALL *algui_font_dialog_fn)(alg_widget dialog, int32_t event,
                                              const alg_font_desc* result, void* user);

/* parent 必须为当前顶层弹层的内容容器。initial 可为 NULL，表示使用默认值。
   父容器无效、启用 ALG_FONT_LIMIT_SIZE 后 size_max 小于 size_min 或找不到字体时返回 0。 */
ALG_API alg_widget ALG_CALL algui_font_dialog_create(alg_widget parent,
                                                      const alg_font_desc* initial,
                                                      algui_font_dialog_fn on_result, void* user);
/* 读当前对话框的结果（与 OK 时回调里那份同一份计算）。返回 1 = 填好了。 */
ALG_API int32_t ALG_CALL algui_font_dialog_result(alg_widget dialog,
                                                  alg_font_desc* out_result);
/* 程序化关掉：`event` 取 `ALGUI_FONT_DIALOG_*`；OK/APPLY 会先回填再回调，CANCEL 不回调。 */
ALG_API void ALG_CALL algui_font_dialog_close(alg_widget dialog, int32_t event);
/* 按内容调整对话框大小并相对父容器布局。打开弹层后、显示前调用，成功返回 1。 */
ALG_API int32_t ALG_CALL algui_font_dialog_resize_to_content(alg_widget dialog);
/* 返回对话框的逻辑像素尺寸，供填写 alg_popup_desc 的 w 和 h 字段。结果不受当前 bounds 影响。 */
ALG_API void ALG_CALL algui_font_dialog_measure(int32_t* out_w, int32_t* out_h);

/* 借用指定部件的控件句柄。句柄在对话框销毁时失效。part 无效时返回 0。 */
#define ALGUI_FONT_DIALOG_PART_FAMILY_LIST 0
#define ALGUI_FONT_DIALOG_PART_STYLE_LIST  1
#define ALGUI_FONT_DIALOG_PART_SIZE_LIST   2
#define ALGUI_FONT_DIALOG_PART_COLOR       3
#define ALGUI_FONT_DIALOG_PART_SCRIPT      4
#define ALGUI_FONT_DIALOG_PART_SAMPLE      5
#define ALGUI_FONT_DIALOG_PART_STATUS      6
#define ALGUI_FONT_DIALOG_PART_STRIKEOUT   7
#define ALGUI_FONT_DIALOG_PART_UNDERLINE   8
#define ALGUI_FONT_DIALOG_PART_OK          9
#define ALGUI_FONT_DIALOG_PART_CANCEL      10
#define ALGUI_FONT_DIALOG_PART_APPLY       11
#define ALGUI_FONT_DIALOG_PART_HELP        12
ALG_API alg_widget ALG_CALL algui_font_dialog_part(alg_widget dialog, int32_t part);

/* 查找和替换对话框（algui.find_replace）可嵌入独立窗口、编辑区浮层或弹层。 */
#define ALGUI_CLASS_FIND_REPLACE "algui.find_replace"

#define ALGUI_STYLE_FR_SURFACE    "find-replace-surface"
#define ALGUI_STYLE_FR_BUTTON_BG  "find-replace-button-bg"
#define ALGUI_STYLE_FR_ACCENT     "find-replace-accent"

#define ALGUI_FR_MODE_FIND        0  /* 查找对话框（FINDDLGORD） */
#define ALGUI_FR_MODE_REPLACE     1  /* 替换对话框（REPLACEDLGORD） */

/* 标志位与 Win32 FR_* 对应。 */
#define ALG_FR_DOWN               0x00000001u /* 向下查找（未置 = 向上） */
#define ALG_FR_WHOLEWORD          0x00000002u /* 全字匹配 */
#define ALG_FR_MATCHCASE          0x00000004u /* 区分大小写 */
#define ALG_FR_FINDNEXT           0x00000008u /* 输出动作：查找下一个 */
#define ALG_FR_REPLACE            0x00000010u /* 输出动作：替换 */
#define ALG_FR_REPLACEALL         0x00000020u /* 输出动作：全部替换 */
#define ALG_FR_DIALOGTERM         0x00000040u /* 输出动作：对话框关闭/取消 */
#define ALG_FR_SHOWHELP           0x00000080u /* 显示「帮助」按钮 */
#define ALG_FR_NOUPDOWN           0x00000400u /* 禁用方向单选组 */
#define ALG_FR_NOMATCHCASE        0x00000800u /* 禁用「区分大小写」 */
#define ALG_FR_NOWHOLEWORD        0x00001000u /* 禁用「全字匹配」 */
#define ALG_FR_HIDEUPDOWN         0x00004000u /* 隐藏并禁用方向单选组 */
#define ALG_FR_HIDEMATCHCASE      0x00008000u /* 隐藏并禁用「区分大小写」 */
#define ALG_FR_HIDEWHOLEWORD      0x00010000u /* 隐藏并禁用「全字匹配」 */

typedef struct alg_find_replace_desc {
    uint32_t struct_size;       /* = sizeof(alg_find_replace_desc) */
    int32_t  mode;              /* ALGUI_FR_MODE_FIND / ALGUI_FR_MODE_REPLACE */
    uint32_t flags;             /* ALG_FR_* 输入配置 + 输出动作/选项位 */
    char     find_utf8[256];    /* 查找内容（lpstrFindWhat） */
    char     replace_utf8[256]; /* 替换为（lpstrReplaceWith） */
} alg_find_replace_desc;

/* 查找下一个、替换、全部替换、帮助或关闭时同步调用。
   处理 ALG_FR_REPLACE 或 ALG_FR_REPLACEALL 后返回非零值，取消按钮将改为“关闭”。 */
typedef int32_t (ALG_CALL *algui_find_replace_fn)(alg_widget dialog,
                                                  const alg_find_replace_desc* state,
                                                  void* user);

#define ALGUI_FR_PART_FIND_EDIT    0
#define ALGUI_FR_PART_REPLACE_EDIT 1
#define ALGUI_FR_PART_WHOLE_WORD   2
#define ALGUI_FR_PART_MATCH_CASE   3
#define ALGUI_FR_PART_DIR_UP       4
#define ALGUI_FR_PART_DIR_DOWN     5
#define ALGUI_FR_PART_FIND_NEXT    6
#define ALGUI_FR_PART_REPLACE      7
#define ALGUI_FR_PART_REPLACE_ALL  8
#define ALGUI_FR_PART_CANCEL       9
#define ALGUI_FR_PART_HELP         10

ALG_API alg_widget ALG_CALL algui_find_replace_create(alg_widget parent,
                                                       const alg_find_replace_desc* initial,
                                                       algui_find_replace_fn on_action, void* user);
ALG_API int32_t ALG_CALL algui_find_replace_state(alg_widget dialog,
                                                  alg_find_replace_desc* out_state);
ALG_API void ALG_CALL algui_find_replace_set_find_text(alg_widget dialog, const char* text_utf8);
ALG_API void ALG_CALL algui_find_replace_set_replace_text(alg_widget dialog,
                                                          const char* text_utf8);
ALG_API void ALG_CALL algui_find_replace_measure(int32_t mode, int32_t* out_w, int32_t* out_h);
ALG_API int32_t ALG_CALL algui_find_replace_resize_to_content(alg_widget dialog);
ALG_API void ALG_CALL algui_find_replace_close(alg_widget dialog);
ALG_API alg_widget ALG_CALL algui_find_replace_part(alg_widget dialog, int32_t part);

/* 纯 UTF-8 查找匹配工具（支持 ALG_FR_DOWN 正反向、ALG_FR_MATCHCASE、ALG_FR_WHOLEWORD）。
   start_byte 为搜索起点字节偏移（向下查找从 >= start_byte 找，向上查找找终点 <= start_byte 的最末命中）。
   命中返回 1 并写出 [out_start_byte, out_end_byte)；未命中返回 0。 */
ALG_API int32_t ALG_CALL algui_find_text_utf8(const char* haystack_utf8, int32_t start_byte,
                                              const char* needle_utf8, uint32_t flags,
                                              int32_t* out_start_byte, int32_t* out_end_byte);

/* 文件和目录对话框（algui.file_dialog）与文件选择框（algui.edit_file）。 */
#define ALGUI_CLASS_FILE_DIALOG      "algui.file_dialog"
#define ALGUI_CLASS_EDIT_FILE        "algui.edit_file"

#define ALGUI_STYLE_FILD_SURFACE     "file-dialog-surface"
#define ALGUI_STYLE_FILD_BUTTON_BG   "file-dialog-button-bg"
#define ALGUI_STYLE_FILD_ACCENT      "file-dialog-accent"
#define ALGUI_STYLE_EDIT_FILE_BTN_BG "edit-file-button-bg"
#define ALGUI_STYLE_EDIT_FILE_BORDER "edit-file-border"

#define ALGUI_FILE_DLG_OPEN          0 /* 打开文件（GetOpenFileName） */
#define ALGUI_FILE_DLG_SAVE          1 /* 保存文件（GetSaveFileName） */
#define ALGUI_FILE_DLG_FOLDER        2 /* 选择文件夹 */

/* 标志位与 Win32 OFN_* 对应。 */
#define ALG_OFN_READONLY             0x00000001u /* 勾选/返回以只读方式打开 */
#define ALG_OFN_OVERWRITEPROMPT      0x00000002u /* 保存覆盖已有文件时内联确认 */
#define ALG_OFN_HIDEREADONLY         0x00000004u /* 隐藏只读复选框 */
#define ALG_OFN_NOVALIDATE           0x00000100u /* 跳过路径/文件存在性检查 */
#define ALG_OFN_ALLOWMULTISELECT     0x00000200u /* 允许列表多选（打开模式） */
#define ALG_OFN_EXTENSIONDIFFERENT   0x00000400u /* 输出位：最终扩展名不同于 default_ext_utf8 */
#define ALG_OFN_PATHMUSTEXIST        0x00000800u /* 目标目录必须存在 */
#define ALG_OFN_FILEMUSTEXIST        0x00001000u /* 打开目标文件必须存在（隐含 PATHMUSTEXIST） */
#define ALG_OFN_CREATEPROMPT         0x00002000u /* 打开不存在文件时内联提示创建 */
#define ALG_OFN_NOPLACESBAR          0x00010000u /* 隐藏左侧 Places 快捷栏（OFN_EX_NOPLACESBAR） */

#define ALGUI_FILE_DLG_PART_LOCATION    0
#define ALGUI_FILE_DLG_PART_BACK        1
#define ALGUI_FILE_DLG_PART_UP          2
#define ALGUI_FILE_DLG_PART_NEW_FOLDER  3
#define ALGUI_FILE_DLG_PART_VIEW_MODE   4
#define ALGUI_FILE_DLG_PART_LIST        5
#define ALGUI_FILE_DLG_PART_FILENAME    6
#define ALGUI_FILE_DLG_PART_FILTER      7
#define ALGUI_FILE_DLG_PART_READONLY    8
#define ALGUI_FILE_DLG_PART_OK          9
#define ALGUI_FILE_DLG_PART_CANCEL      10
#define ALGUI_FILE_DLG_PART_CONFIRM_YES 11
#define ALGUI_FILE_DLG_PART_CONFIRM_NO  12

typedef struct alg_file_dialog_desc {
    uint32_t    struct_size;       /* = sizeof(alg_file_dialog_desc) */
    int32_t     mode;              /* ALGUI_FILE_DLG_OPEN / SAVE / FOLDER */
    uint32_t    flags;             /* ALG_OFN_* 按位或 */
    const char* title_utf8;        /* 可为 NULL（按 mode 自动给默认标题） */
    const char* initial_dir_utf8;  /* 初始目录（可为 NULL = 当前工作目录） */
    const char* initial_file_utf8; /* 初始文件名（可为 NULL） */
    const char* filters_utf8;      /* '|' 分隔："描述|*.cpp;*.h|所有文件|*.*"；NULL = 全部 */
    int32_t     filter_index;      /* 初始选中过滤项下标（0 起） */
    const char* default_ext_utf8;  /* 默认扩展名（不含前导点，如 "txt"；可为 NULL） */
    int32_t     view_mode;         /* ALG_LIST_VIEW_*（默认 REPORT；< 0 用默认） */
} alg_file_dialog_desc;

typedef struct alg_file_dialog_result {
    uint32_t struct_size;          /* = sizeof(alg_file_dialog_result) */
    int32_t  accepted;             /* 1 = 确认，0 = 取消 */
    uint32_t flags;                /* 输出标志位（含 ALG_OFN_READONLY / EXTENSIONDIFFERENT） */
    int32_t  filter_index;         /* 最终选中的过滤项下标 */
    int32_t  count;                /* 选中路径数（取消时 = 0） */
    char     path_utf8[1024];      /* 主选中完整路径（多选时为第一条） */
    char     directory_utf8[1024]; /* 最终所在目录完整路径 */
} alg_file_dialog_result;

typedef void (ALG_CALL *algui_file_dialog_done_fn)(alg_widget dialog,
                                                   const alg_file_dialog_result* result,
                                                   void* user);

ALG_API alg_widget ALG_CALL algui_file_dialog_create(alg_widget parent,
                                                      const alg_file_dialog_desc* desc,
                                                      algui_file_dialog_done_fn on_done,
                                                      void* user);
ALG_API void        ALG_CALL algui_file_dialog_measure(uint32_t flags,
                                                       int32_t* out_w, int32_t* out_h);
ALG_API int32_t     ALG_CALL algui_file_dialog_navigate(alg_widget dialog, const char* dir_utf8);
ALG_API int32_t     ALG_CALL algui_file_dialog_directory(alg_widget dialog,
                                                         char* buf, int32_t cap);
ALG_API int32_t     ALG_CALL algui_file_dialog_go_back(alg_widget dialog);
ALG_API int32_t     ALG_CALL algui_file_dialog_go_up(alg_widget dialog);
ALG_API void        ALG_CALL algui_file_dialog_set_view_mode(alg_widget dialog, int32_t view_mode);
ALG_API int32_t     ALG_CALL algui_file_dialog_view_mode(alg_widget dialog);
ALG_API int32_t     ALG_CALL algui_file_dialog_set_filter_index(alg_widget dialog, int32_t index);
ALG_API int32_t     ALG_CALL algui_file_dialog_selected_count(alg_widget dialog);
ALG_API int32_t     ALG_CALL algui_file_dialog_selected_path(alg_widget dialog,
                                                             int32_t index,
                                                             char* buf, int32_t cap);
ALG_API int32_t     ALG_CALL algui_file_dialog_result(alg_widget dialog,
                                                      alg_file_dialog_result* out_result);
ALG_API void        ALG_CALL algui_file_dialog_accept(alg_widget dialog);
ALG_API void        ALG_CALL algui_file_dialog_cancel(alg_widget dialog);
ALG_API alg_widget ALG_CALL algui_file_dialog_part(alg_widget dialog, int32_t part);
ALG_API int32_t     ALG_CALL algui_file_dialog_has_confirm(alg_widget dialog);

/* 通配符支持星号和问号。多个模式用分号分隔，ASCII 字母不区分大小写。 */
ALG_API int32_t     ALG_CALL algui_file_pattern_match(const char* filename_utf8,
                                                      const char* pattern_utf8);

/* 文件选择复合输入框（`algui.edit_file`：内嵌单行编辑框 + 右侧 `...` 浏览按钮） */
typedef void (ALG_CALL *algui_edit_file_change_fn)(alg_widget widget,
                                                   const char* path_utf8, void* user);
ALG_API alg_widget ALG_CALL algui_edit_file_create(alg_widget parent, const alg_rect* bounds);
ALG_API void        ALG_CALL algui_edit_file_set_mode(alg_widget widget, int32_t mode);
ALG_API void        ALG_CALL algui_edit_file_set_filters(alg_widget widget,
                                                         const char* filters_utf8,
                                                         int32_t filter_index);
ALG_API void        ALG_CALL algui_edit_file_set_default_dir(alg_widget widget,
                                                             const char* dir_utf8);
ALG_API void        ALG_CALL algui_edit_file_set_relative_dir(alg_widget widget,
                                                              const char* base_dir_utf8);
ALG_API void        ALG_CALL algui_edit_file_set_editable(alg_widget widget, int32_t editable);
ALG_API int32_t     ALG_CALL algui_edit_file_editable(alg_widget widget);
ALG_API void        ALG_CALL algui_edit_file_set_path(alg_widget widget, const char* path_utf8);
ALG_API int32_t     ALG_CALL algui_edit_file_path(alg_widget widget,
                                                  char* buf, int32_t cap);
ALG_API void        ALG_CALL algui_edit_file_browse(alg_widget widget);
ALG_API void        ALG_CALL algui_edit_file_on_change(alg_widget widget,
                                                       algui_edit_file_change_fn fn, void* user);
ALG_API alg_widget ALG_CALL algui_edit_file_edit_part(alg_widget widget);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* ALGUI_DIALOGS_H */
