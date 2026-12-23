/* AlGUI 扩展控件 · 富文本编辑器 */
#ifndef ALGUI_RICH_TEXT_H
#define ALGUI_RICH_TEXT_H

#include <algui/algui_scroll.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ALGUI_CLASS_RICH_TEXT    "algui.rich_text"

/* 富文本框（algui.rich_text）。所有位置和长度以 UTF-8 字节计，位置位于字符簇边界。
   空区间读取或设置该位置后续输入的字符格式。 */

/* 字符格式。三个布尔属性中，0 表示关闭，1 表示开启，-1 表示继承控件默认值。 */
/* 字符与段落格式查询要求完整输出对象，兼容整块清零的缓冲区。 */
typedef struct alg_rich_format {
    uint32_t  struct_size;   /* 必须填 sizeof(alg_rich_format)：为将来加字段留的版本位 */
    float     font_size;     /* 单位为像素，0 表示继承控件默认值。 */
    int32_t   bold;          /* 0 / 1 / -1(继承) */
    int32_t   italic;        /* 0 / 1 / -1(继承) */
    int32_t   underline;     /* 0 / 1 / -1(继承) */
    int32_t   strike;        /* 0 / 1 / -1(继承) */
    alg_color fg;            /* 前景色；`a == 0` = 继承控件默认（真实文字色不可能是全透明）*/
} alg_rich_format;

/* 写入字符格式时用 has_X 标记要更新的属性，用 remove_X 清除已设置的属性并恢复继承。
   例如，清除已有粗体格式应设置 remove_bold。 */
typedef struct alg_rich_format_patch {
    /* has_* 指定待写入项，remove_* 指定恢复默认值的项。 */
    int32_t   has_bold,       bold;        /* `bold`: 1 = 粗、0 = 不粗 */
    int32_t   has_italic,     italic;
    int32_t   has_underline,  underline;
    int32_t   has_strike,     strike;
    int32_t   remove_bold,    remove_italic, remove_underline, remove_strike;
    int32_t   has_font_size;  float font_size;   /* 像素；`0` = 写"继承" */
    int32_t   remove_font_size;
    int32_t   has_fg;         alg_color fg;      /* `a == 0` = 写"继承" */
    int32_t   remove_fg;
} alg_rich_format_patch;

/* 段落对齐方式。 */
typedef enum alg_rich_align {
    ALG_RICH_ALIGN_LEFT    = 0,
    ALG_RICH_ALIGN_CENTER  = 1,
    ALG_RICH_ALIGN_RIGHT   = 2,
    ALG_RICH_ALIGN_JUSTIFY = 3
} alg_rich_align;

/* 段落格式，包括对齐和左右缩进。 */
typedef struct alg_rich_para_format {
    uint32_t      struct_size;
    alg_rich_align align;
    float         indent_left;    /* 像素 */
    float         indent_right;   /* 像素 */
} alg_rich_para_format;

/* 文本
   注册入口不在这里：富文本框与编辑框一样，由 `alg_engine_create` 直接注册成
 * 标准件（类名 `ALGUI_CLASS_RICH_TEXT`，即 `"algui.rich_text"`），
 * 用 `alg_widget_create_ex(root, ALGUI_CLASS_RICH_TEXT, &rect)` 建。 */

/* 替换全部文本，格式恢复默认值。 */
ALG_API void ALG_CALL algui_rich_text_set_text(alg_widget widget, const char* text_utf8);
/* 立即将控件文本同步到文档模型。绘制时自动同步。 */
ALG_API void ALG_CALL algui_rich_text_sync(alg_widget widget);
/* 读纯文本（UTF-8，NUL 结尾；控件内缓冲，下一次调用即失效）。 */
ALG_API const char* ALG_CALL algui_rich_text_get_text(alg_widget widget);
/* UTF-8 文本字节数，不含结尾 NUL。 */
ALG_API int32_t ALG_CALL algui_rich_text_length(alg_widget widget);
/* 模型版本号。每次文本或格式变化后递增。 */
ALG_API uint32_t ALG_CALL algui_rich_text_revision(alg_widget widget);
/* 文本字节数上限。超出时拒绝本次编辑并返回 0，原文本保持不变。 */
ALG_API int32_t ALG_CALL algui_rich_text_capacity(void);
/* 导出纯文本字节流。buf 为空或容量不足时仅返回所需字节数，不写入缓冲区。 */
ALG_API int32_t ALG_CALL algui_rich_text_serialize(alg_widget widget, char* buf, int32_t cap);
/* 导入纯文本字节流。成功返回 1，失败返回 0。 */
ALG_API int32_t ALG_CALL algui_rich_text_deserialize(alg_widget widget, const char* buf,
                                                     int32_t len);

/* 区间端点 from 和 to 可按任意顺序传入。端点会被限制到 [0, length] 并对齐到字符簇边界。
   out_from 和 out_to 返回实际生效的范围。 */

/* 读取区间纯文本，返回写入的字节数，不含结尾 NUL。buf 为空或容量不足时仅返回所需字节数。 */
ALG_API int32_t ALG_CALL algui_rich_text_range_get_text(alg_widget widget, int32_t from,
                                                        int32_t to, char* buf, int32_t cap);
/* 读一段的格式。空区间返回插入点格式，缺省继承前一个字符，文首继承第一个字符。
 * 返回 1 = 成功。 */
ALG_API int32_t ALG_CALL algui_rich_text_range_get_format(alg_widget widget, int32_t from,
                                                          int32_t to, alg_rich_format* out);
/* 设定字符格式。空区间的格式应用于随后输入的文字，移动插入点会清除设定。
 * 返回 1 = 已应用、0 = 无改动或参数不合法。out_from/out_to 可为 NULL。 */
ALG_API int32_t ALG_CALL algui_rich_text_range_set_format(alg_widget widget, int32_t from,
                                                          int32_t to,
                                                          const alg_rich_format_patch* fmt,
                                                          int32_t* out_from, int32_t* out_to);
/* 读 `from` 所在段落的格式。返回 1 = 成功。 */
ALG_API int32_t ALG_CALL algui_rich_text_range_get_para_format(alg_widget widget, int32_t from,
                                                               alg_rich_para_format* out);
/* 对区间涉及的所有段落设置格式。from 和 to 相等时也会应用于整个当前段落。 */
ALG_API int32_t ALG_CALL algui_rich_text_range_set_align(alg_widget widget, int32_t from,
                                                         int32_t to, int32_t align);

/* 选区与光标 */

/* 光标所在选区活动端的字节偏移。 */
ALG_API int32_t ALG_CALL algui_rich_text_caret(alg_widget widget);
/* 设光标（会把选区收成一个点）。 */
ALG_API void ALG_CALL algui_rich_text_set_caret(alg_widget widget, int32_t pos);
/* 返回选区锚点 out_anchor 和活动端 out_caret，两个输出参数均可为 NULL。 */
ALG_API void ALG_CALL algui_rich_text_selection(alg_widget widget, int32_t* out_anchor,
                                                int32_t* out_caret);
/* 设置选区，可按任意顺序传入两个端点。 */
ALG_API void ALG_CALL algui_rich_text_set_selection(alg_widget widget, int32_t cp_min,
                                                    int32_t cp_max);
/* 全选。 */
ALG_API void ALG_CALL algui_rich_text_select_all(alg_widget widget);
/* 插入符的控件局部坐标矩形，可用于输入法和无障碍定位。折行处按当前光标所在视觉行返回。 */
ALG_API int32_t ALG_CALL algui_rich_text_caret_rect(alg_widget widget, alg_rect* out);

/* 编辑命令 */

/* 插入文本，有选区时替换选区。整次操作可一次撤销。 */
ALG_API void ALG_CALL algui_rich_text_insert(alg_widget widget, const char* text_utf8);
/** 用 RTF 替换选区。支持字符格式、段落格式和 PNG/JPEG 行内图片。
 *  rtf_size 是字节数，可以包含二进制图片。成功返回 1，失败返回 0。 */
ALG_API int32_t ALG_CALL algui_rich_text_insert_rtf(alg_widget widget, const char* rtf, size_t rtf_size);
/** 插入一张 PNG/JPEG 行内图片。尺寸单位为 DIP，传 0 使用原始尺寸或保持比例。
 *  文字读取和选区位置使用一个 U+FFFC 对应图片。成功返回 1，失败返回 0。 */
ALG_API int32_t ALG_CALL algui_rich_text_insert_image(alg_widget widget, const void* encoded,
                                                     size_t size, float width, float height);
/* 退格：有选区删选区，否则删光标前一个字符簇（`by_word != 0` 时按词）。 */
ALG_API void ALG_CALL algui_rich_text_backspace(alg_widget widget, int32_t by_word);
/* 删除：与退格方向相反（删光标后一个字符簇）。 */
ALG_API void ALG_CALL algui_rich_text_delete_forward(alg_widget widget, int32_t by_word);
/* 插入段落分隔符。内部换行统一使用 \n。 */
ALG_API void ALG_CALL algui_rich_text_insert_paragraph(alg_widget widget);

/* 撤销与重做 */
ALG_API int32_t ALG_CALL algui_rich_text_can_undo(alg_widget widget);
ALG_API int32_t ALG_CALL algui_rich_text_can_redo(alg_widget widget);
ALG_API int32_t ALG_CALL algui_rich_text_undo(alg_widget widget);
ALG_API int32_t ALG_CALL algui_rich_text_redo(alg_widget widget);
ALG_API void ALG_CALL algui_rich_text_clear_undo(alg_widget widget);

/* 剪贴板。系统剪贴板写入失败时使用进程内缓冲区，以便在同一进程中粘贴。 */
ALG_API int32_t ALG_CALL algui_rich_text_copy(alg_widget widget);
ALG_API int32_t ALG_CALL algui_rich_text_cut(alg_widget widget);
ALG_API int32_t ALG_CALL algui_rich_text_paste(alg_widget widget);

/* 属性 */

/* 只读：所有编辑动词（插入/删除/格式/粘贴/撤销）都被挡住，但选择与复制仍然可用。 */
ALG_API void ALG_CALL algui_rich_text_set_readonly(alg_widget widget, int32_t on);
ALG_API int32_t ALG_CALL algui_rich_text_readonly(alg_widget widget);
/* 聚焦（会投 FocusIn 事件 → 光标开始画）。 */
ALG_API void ALG_CALL algui_rich_text_focus(alg_widget widget);

/* 几何信息 */

/* 返回排版尺寸。w 为最宽行的前进量，h 为各行高度之和。已有布局返回 1，尚未测量时返回 0。 */
ALG_API int32_t ALG_CALL algui_rich_text_measure(alg_widget widget, alg_size* out);
/* 行数（空文档也算一行 —— 光标要落在那里）。 */
ALG_API int32_t ALG_CALL algui_rich_text_line_count(alg_widget widget);

/* 输入法组字串叠加显示在光标处，提交前不写入文档。 */

/* 读取未提交的 UTF-8 组字串。buf 为空或容量不足时仅返回所需字节数，不写入缓冲区。 */
ALG_API int32_t ALG_CALL algui_rich_text_ime_preedit(alg_widget widget, char* buf, int32_t cap);
/* 组字串内的光标（字节偏移；没在组字时是 0）。 */
ALG_API int32_t ALG_CALL algui_rich_text_ime_caret(alg_widget widget);
/* 最近一次组字事件的 `ALG_IME_*` 位（没在组字时是 0）。 */
ALG_API int32_t ALG_CALL algui_rich_text_ime_flags(alg_widget widget);

/* URL 识别支持 http://、https://、ftp://、file://、mailto: 和 www. 前缀，忽略大小写。
   不识别无前缀的域名。去除末尾标点后，pos 落在 URL 内或任一端点均视为命中。 */

/* 查 `pos` 所在的 URL。返回 1 = 命中（并写回 `[out_start, out_end)`）、0 = 没命中。
 * `out_start`/`out_end` 可为 NULL。 */
ALG_API int32_t ALG_CALL algui_rich_text_url_at(alg_widget widget, int32_t pos,
                                                int32_t* out_start, int32_t* out_end);
/* URL 个数。 */
ALG_API int32_t ALG_CALL algui_rich_text_url_count(alg_widget widget);
/* 按序号取第 `index` 个 URL（从左到右）。返回 1 = 取到。 */
ALG_API int32_t ALG_CALL algui_rich_text_url_enum(alg_widget widget, int32_t index,
                                                  int32_t* out_start, int32_t* out_end);

/* 无障碍接口提供角色、名称、值和状态，供宿主接入系统无障碍服务。 */

/* 无障碍角色（与 UIA 的 `UIA_*ControlTypeId` 语义对应，但不依赖 UIA 头）。 */
typedef enum alg_rich_a11y_role {
    ALG_RICH_A11Y_ROLE_DOCUMENT = 0,   /* UIA_DocumentControlTypeId：可编辑富文本文档 */
    ALG_RICH_A11Y_ROLE_TEXT     = 1    /* UIA_TextControlTypeId：只读时退化成纯文本 */
} alg_rich_a11y_role;

/* 无障碍状态位（与 UIA 的 `UIA_Is*PatternAvailable` / `State_*` 语义对应）。 */
enum {
    ALG_RICH_A11Y_FOCUSED     = 1 << 0,   /* 控件当前有键盘焦点 */
    ALG_RICH_A11Y_EDITABLE    = 1 << 1,   /* 可写（`readonly == 0`） */
    ALG_RICH_A11Y_HAS_SEL     = 1 << 2,   /* 有非空选区 */
    ALG_RICH_A11Y_MULTILINE   = 1 << 3,   /* 支持多段文本，始终为真。 */
    ALG_RICH_A11Y_HAS_URL     = 1 << 4    /* 文本里有可识别的 URL */
};

/* 取无障碍角色。 */
ALG_API int32_t ALG_CALL algui_rich_text_a11y_role(alg_widget widget);
/* 取无障碍状态位（`ALG_RICH_A11Y_*` 的按位或）。 */
ALG_API int32_t ALG_CALL algui_rich_text_a11y_state(alg_widget widget);
/* 读取无障碍值，即文档纯文本。buf 为空或容量不足时仅返回所需字节数，不写入缓冲区。 */
ALG_API int32_t ALG_CALL algui_rich_text_a11y_value(alg_widget widget, char* buf, int32_t cap);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* ALGUI_RICH_TEXT_H */
