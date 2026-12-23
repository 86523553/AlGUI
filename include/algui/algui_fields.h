/* AlGUI 扩展控件 · 日期、数字、热键与 IP 地址 */
#ifndef ALGUI_FIELDS_H
#define ALGUI_FIELDS_H

#include <algui/algui_controls.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 月历（algui.calendar）可独立使用，日期框（algui.date_box）用弹层选择日期，不支持直接键入。
   方向键逐日或逐周移动，PageUp 和 PageDown 翻月，Home 和 End 移到周首和周末，T 定位今天。
   点击相邻月份的日期会切换月份并选中该日。点击或 Enter 提交，日期框随后关闭弹层。 */
#define ALGUI_CLASS_CALENDAR       "algui.calendar"
#define ALGUI_CLASS_DATE_BOX       "algui.date_box"
#define ALGUI_CLASS_LUNAR_CALENDAR "algui.lunar_calendar"
#define ALGUI_CLASS_LUNAR_DATE_BOX "algui.lunar_date_box"

/* 日期框的显示格式。 */
#define ALGUI_DATE_FMT_ISO        0   /* 2026-01-15（默认；可排序、无歧义） */
#define ALGUI_DATE_FMT_CN         1   /* 2026年1月15日 */
#define ALGUI_DATE_FMT_ISO_WEEK   2   /* 2026-01-15 周四 */
#define ALGUI_DATE_FMT_CN_LUNAR   3   /* 2026年12月15日 (冬月初七) */

/* 农历换算结果（1900-01-31 至 2100-12-31 精确查表 + 二十四节气 + 传统节日）。 */
typedef struct alg_lunar_date {
    uint32_t struct_size;          /* = sizeof(alg_lunar_date) */
    int32_t  lunar_year;           /* 农历年（如 2026） */
    int32_t  lunar_month;          /* 农历月 1..12 */
    int32_t  lunar_day;            /* 农历日 1..30 */
    int32_t  is_leap;              /* 1 = 闰月，0 = 平月 */
    int32_t  solar_term;           /* 1..24 = 小寒..大寒，0 = 非节气 */
    int32_t  is_festival;          /* 1 = 传统/常用节日，0 = 否 */
    int32_t  weekday;              /* 1 = 周一 .. 7 = 周日 */
    int32_t  month_days;           /* 当月农历天数（29 或 30） */
    int32_t  year_days;            /* 当年农历总天数（353..385） */
    char     ganzhi_utf8[16];      /* 干支年（如 "丙午"） */
    char     zodiac_utf8[16];      /* 属相/生肖（如 "马"） */
    char     month_label_utf8[24]; /* 农历月份文本（如 "正月" / "闰六月" / "冬月"） */
    char     lunar_day_utf8[16];   /* 农历日份文本（如 "初一" .. "三十"） */
    char     solar_term_utf8[16];  /* 节气文本（非节气为空串，如 "冬至"） */
    char     day_label_utf8[24];   /* 日历格副标（优先节日 > 节气 > 闰/月名 > 初二..三十） */
    char     festival_utf8[24];    /* 节日名（非节日为空串） */
    char     full_label_utf8[64];  /* 完整中文农历（如 "丙午马年 冬月初七"） */
} alg_lunar_date;

/* 公历日期运算。month 范围为 1 至 12，weekday 为 1（周一）至 7（周日）。参数无效时返回 0，不写入输出参数。 */
ALG_API int32_t ALG_CALL algui_date_is_leap(int32_t year);
ALG_API int32_t ALG_CALL algui_date_days_in_month(int32_t year, int32_t month);  /* 0 = 非法 */
ALG_API int32_t ALG_CALL algui_date_weekday(int32_t year, int32_t month, int32_t day); /* 0 = 非法 */
ALG_API int32_t ALG_CALL algui_date_today(int32_t* year, int32_t* month, int32_t* day);
/* 公历转农历（1900-01-31 至 2100-12-31）。成功返回 1，越界或非法返回 0。 */
ALG_API int32_t ALG_CALL algui_date_to_lunar(int32_t year, int32_t month, int32_t day,
                                             alg_lunar_date* out);
/* 农历转公历（1900..2100）。is_leap=1 表示闰月；成功返回 1，无此农历日或越界返回 0。 */
ALG_API int32_t ALG_CALL algui_lunar_to_date(int32_t lunar_year, int32_t lunar_month,
                                             int32_t lunar_day, int32_t is_leap,
                                             int32_t* out_year, int32_t* out_month,
                                             int32_t* out_day);
/* 查询某农历年的闰月月份（1..12；无闰月或越界返回 0）。 */
ALG_API int32_t ALG_CALL algui_lunar_leap_month(int32_t lunar_year);
/* 查询某农历年某月天数（29 或 30；无效返回 0）。is_leap=1 表示查询该年闰月。 */
ALG_API int32_t ALG_CALL algui_lunar_month_days(int32_t lunar_year, int32_t lunar_month,
                                                int32_t is_leap);
/* 查询某农历年总天数（353..385；越界返回 0）。 */
ALG_API int32_t ALG_CALL algui_lunar_year_days(int32_t lunar_year);
/* 按格式化模板渲染公历+农历日期文本：
   %Y 干支（丙午）  %S 属相（马）  %M 农历月（冬月/闰六月）  %D 农历日（初七）
   %y 公历年  %m 公历月  %d 公历日  %J 节气  %F 节日；fmt 为空默认 "%Y年(%S)%M%D %y-%m-%d"。 */
ALG_API int32_t ALG_CALL algui_date_format_lunar(int32_t year, int32_t month, int32_t day,
                                                 const char* fmt_utf8, char* buf, int32_t cap);
/* 增加天数或月数。目标月份无对应日期时取当月最后一天。 */
ALG_API int32_t ALG_CALL algui_date_add_days(int32_t year, int32_t month, int32_t day, int32_t n,
                                             int32_t* out_year, int32_t* out_month,
                                             int32_t* out_day);
ALG_API int32_t ALG_CALL algui_date_add_months(int32_t year, int32_t month, int32_t day, int32_t n,
                                               int32_t* out_year, int32_t* out_month,
                                               int32_t* out_day);

/* 月历 */
/* 选中的日期对应键盘光标所在单元格。无效日期调整至合法范围。 */
ALG_API void    ALG_CALL algui_calendar_set_date(alg_widget widget, int32_t year, int32_t month,
                                                 int32_t day);
/* 读取选中日期。三个输出参数均可为 NULL。已选中时返回 1，否则返回 0。 */
ALG_API int32_t ALG_CALL algui_calendar_date(alg_widget widget, int32_t* year, int32_t* month,
                                             int32_t* day);
/* 当前显示的年月。翻月不改变选中日期。 */
ALG_API void    ALG_CALL algui_calendar_set_view(alg_widget widget, int32_t year, int32_t month);
ALG_API void    ALG_CALL algui_calendar_view(alg_widget widget, int32_t* year, int32_t* month);
ALG_API void    ALG_CALL algui_calendar_goto_today(alg_widget widget);   /* 视图 + 选中都到今天 */
/* 键盘光标所在的日期单元格。无键盘光标时返回 0，日期与 set_date 设置的值一致。 */
ALG_API void    ALG_CALL algui_calendar_set_cursor(alg_widget widget, int32_t year, int32_t month,
                                                   int32_t day);
/* 某个日期此刻在不在网格里（含上/下月补位格）；在就给出它的矩形（窗口坐标） */
ALG_API int32_t ALG_CALL algui_calendar_cell_rect(alg_widget widget, int32_t year, int32_t month,
                                                  int32_t day, alg_rect* out_rect);
/* 选中值变了（点、键盘、程序化 set 都算；日期框用它同步文本） */
typedef void (ALG_CALL *algui_calendar_change_fn)(alg_widget widget, int32_t year, int32_t month,
                                                  int32_t day, void* user);
ALG_API void    ALG_CALL algui_calendar_on_change(alg_widget widget, algui_calendar_change_fn fn,
                                                  void* user);
/* 用户点击日期或按 Enter 时触发提交事件。日期框收到提交后关闭弹层，值变化由 on_change 单独通知。 */
typedef void (ALG_CALL *algui_calendar_pick_fn)(alg_widget widget, int32_t year, int32_t month,
                                                int32_t day, void* user);
ALG_API void    ALG_CALL algui_calendar_on_pick(alg_widget widget, algui_calendar_pick_fn fn,
                                                void* user);
/* 农历与二十四节气显示开关（1 = 开启双行公历+农历/节气/节日显示；0 = 纯公历）。 */
ALG_API void    ALG_CALL algui_calendar_set_show_lunar(alg_widget widget, int32_t show);
ALG_API int32_t ALG_CALL algui_calendar_show_lunar(alg_widget widget);
/* 自定义日期格式化模板（支持 %Y/%S/%M/%D/%y/%m/%d/%J/%F）。 */
ALG_API void    ALG_CALL algui_calendar_set_format_text(alg_widget widget, const char* fmt_utf8);
ALG_API int32_t ALG_CALL algui_calendar_format_text(alg_widget widget, char* buf, int32_t cap);

/* 日期框（一个显示日期的字段 + 点它弹出月历） */
ALG_API void    ALG_CALL algui_date_box_set_date(alg_widget widget, int32_t year, int32_t month,
                                                 int32_t day);
ALG_API int32_t ALG_CALL algui_date_box_date(alg_widget widget, int32_t* year, int32_t* month,
                                             int32_t* day);
ALG_API void    ALG_CALL algui_date_box_set_format(alg_widget widget, int32_t format);
ALG_API int32_t ALG_CALL algui_date_box_format(alg_widget widget);
ALG_API void    ALG_CALL algui_date_box_set_show_lunar(alg_widget widget, int32_t show);
ALG_API int32_t ALG_CALL algui_date_box_show_lunar(alg_widget widget);
/* 自定义格式化模板（非空时覆盖 format 下拉选项，支持 %Y/%S/%M/%D/%y/%m/%d/%J/%F）。 */
ALG_API void    ALG_CALL algui_date_box_set_format_text(alg_widget widget, const char* fmt_utf8);
ALG_API int32_t ALG_CALL algui_date_box_format_text(alg_widget widget, char* buf, int32_t cap);
/* 显示的文本（按当前格式渲染）—— 与下拉框的 `selected_text` 同一套约定（返回长度，不含结尾 0） */
ALG_API int32_t ALG_CALL algui_date_box_text(alg_widget widget, char* buf, int32_t cap);
ALG_API int32_t ALG_CALL algui_date_box_is_open(alg_widget widget);
ALG_API void    ALG_CALL algui_date_box_set_open(alg_widget widget, int32_t open);
/* 弹层中的月历控件。弹层关闭时返回 0。 */
ALG_API alg_widget ALG_CALL algui_date_box_popup(alg_widget widget);
typedef void (ALG_CALL *algui_date_box_change_fn)(alg_widget widget, int32_t year, int32_t month,
                                                  int32_t day, void* user);
ALG_API void    ALG_CALL algui_date_box_on_change(alg_widget widget, algui_date_box_change_fn fn,
                                                  void* user);

/* 月历 / 日期框样式属性 */
#define ALGUI_STYLE_CAL_HEADER_H  "cal-header-h"   /* 数：标题条高，默认 32 */
#define ALGUI_STYLE_CAL_WEEK_H    "cal-week-h"     /* 数：星期行高，默认 22 */
#define ALGUI_STYLE_CAL_CELL_W    "cal-cell-w"     /* 数：格宽，<=0 按控件宽 / 7 */
#define ALGUI_STYLE_CAL_CELL_H    "cal-cell-h"     /* 数：格高，<=0 按剩余高 / 6 */
#define ALGUI_STYLE_CAL_DIM       "cal-dim"        /* 色：非本月 / 禁用文字 */
#define ALGUI_STYLE_CAL_WEEKEND   "cal-weekend"    /* 色：周末文字 */
#define ALGUI_STYLE_CAL_TODAY     "cal-today"      /* 色：今天的底（画在数字后面） */
#define ALGUI_STYLE_CAL_HOVER     "cal-hover"      /* 色：悬停/光标的底 */
#define ALGUI_STYLE_CAL_SELECTED       "cal-selected"       /* 色：选中格的底 */
#define ALGUI_STYLE_CAL_SEL_TEXT       "cal-sel-text"       /* 色：选中格的文字 */
#define ALGUI_STYLE_CAL_SHOW_LUNAR     "cal-show-lunar"     /* 数：1 = 显示农历与节气 */
#define ALGUI_STYLE_CAL_LUNAR_COLOR    "cal-lunar-color"    /* 色：农历副标签文字色 */
#define ALGUI_STYLE_CAL_FESTIVAL_COLOR "cal-festival-color" /* 色：节气与传统节日强调色 */
#define ALGUI_STYLE_DATE_ARROW         "date-arrow"         /* 日期框右侧的日历或箭头标记色。 */

/* 数字微调框（algui.number_box）。通过输入框或上下箭头调节整数值。
   按箭头时可在增量回调中修改或取消本次调整。越界时按配置限制到端点或回绕。
   长按箭头可连续调节。支持十进制千位分隔符和十六进制显示。 */
#define ALGUI_CLASS_NUMBER_BOX "algui.number_box"

/* 步长默认为 1，0 按 1 处理。 */
#define ALGUI_STYLE_NUMBER_STEP      "number-step"
/* 数：下界（缺省 0） */
#define ALGUI_STYLE_NUMBER_MIN       "number-min"
/* 数：上界（缺省 100） */
#define ALGUI_STYLE_NUMBER_MAX       "number-max"
/* 数：1 = 越界回绕、0 = 夹取（缺省 0 = 夹取，对应"不写 UDS_WRAP"） */
#define ALGUI_STYLE_NUMBER_WRAP      "number-wrap"
/* 数：1 = 十进制带千分位（缺省 1；写 0 等于 UDS_NOTHOUSANDS） */
#define ALGUI_STYLE_NUMBER_GROUPING  "number-grouping"
/* 数：16 = 十六进制显示（缺省 10 = 十进制），对应 UDM_SETBASE 的两个合法值 */
#define ALGUI_STYLE_NUMBER_BASE      "number-base"
/* 数：箭头块宽度（缺省 18） */
#define ALGUI_STYLE_NUMBER_ARROW_W   "number-arrow-w"
/* 色：箭头块底 / 箭头笔画 */
#define ALGUI_STYLE_NUMBER_ARROW_BG   "number-arrow-bg"
#define ALGUI_STYLE_NUMBER_ARROW_FG   "number-arrow-fg"

/* 创建。`rect` 是整块（含右侧箭头区）：编辑框孩子会自动占 `w - arrow_w`。 */
ALG_API alg_widget ALG_CALL algui_number_box_create(alg_widget parent, const alg_rect* rect);
/* 设置值时按指定范围限制或回绕。 */
ALG_API int32_t ALG_CALL algui_number_box_get(alg_widget widget);
ALG_API void ALG_CALL algui_number_box_set(alg_widget widget, int32_t value);
/* min 大于 max 时按反序调节，向上箭头减小数值。 */
ALG_API void ALG_CALL algui_number_box_set_range(alg_widget widget, int32_t min_value,
                                                 int32_t max_value);
ALG_API int32_t ALG_CALL algui_number_box_min(alg_widget widget);
ALG_API int32_t ALG_CALL algui_number_box_max(alg_widget widget);
/* 步长（0 视为 1） */
ALG_API void ALG_CALL algui_number_box_set_step(alg_widget widget, int32_t step);
ALG_API int32_t ALG_CALL algui_number_box_step(alg_widget widget);
/* 回绕开关（1 = UDS_WRAP 语义） */
ALG_API void ALG_CALL algui_number_box_set_wrap(alg_widget widget, int32_t wrap);
ALG_API int32_t ALG_CALL algui_number_box_wrap(alg_widget widget);
/* 内部编辑框的借用句柄。尚未创建时返回 0。 */
ALG_API alg_widget ALG_CALL algui_number_box_edit(alg_widget widget);
/* 调整前调用，delta 为可修改的增量。返回 0 应用调整，非零值取消。 */
typedef int32_t (ALG_CALL *algui_number_box_delta_fn)(alg_widget widget, int32_t* delta, void* user);
ALG_API void ALG_CALL algui_number_box_on_delta(alg_widget widget, algui_number_box_delta_fn fn,
                                                void* user);
/* 值变化后调用一次，包括通过程序设置的情况。 */
typedef void (ALG_CALL *algui_number_box_change_fn)(alg_widget widget, int32_t value, void* user);
ALG_API void ALG_CALL algui_number_box_on_change(alg_widget widget, algui_number_box_change_fn fn,
                                                 void* user);
/* 查询箭头矩形，使用控件局部坐标。which 为 1 时查询下箭头，为 2 时查询上箭头。 */
ALG_API int32_t ALG_CALL algui_number_box_arrow_rect(alg_widget widget, int32_t which,
                                                     alg_rect* out_rect);

/* 热键框（algui.hotkey_box）。记录主键与修饰键组合，显示时按 Ctrl、Shift、Alt 和键名排列。
   Enter、Tab、空格、Delete、Esc、退格、左右 Windows 键和菜单键清除已有热键。 */
#define ALGUI_CLASS_HOTKEY_BOX "algui.hotkey_box"

/* 修饰键标志与 Win32 HOTKEYF_* 的位值对应。 */
#define ALGUI_HOTKEYF_SHIFT   0x01
#define ALGUI_HOTKEYF_CONTROL 0x02
#define ALGUI_HOTKEYF_ALT     0x04
#define ALGUI_HOTKEYF_EXT     0x08

/* 设为 1 时允许只含修饰键的热键。默认值为 1。 */
#define ALGUI_STYLE_HOTKEY_ALLOW_MOD_ONLY "hotkey-allow-mod-only"
/* 数：1 = 没设热键时画一个提示占位（缺省 1） */
#define ALGUI_STYLE_HOTKEY_SHOW_PLACEHOLDER "hotkey-placeholder"
/* 色：底 / 边框 / 文字 */
#define ALGUI_STYLE_HOTKEY_BG     "hotkey-bg"
#define ALGUI_STYLE_HOTKEY_BORDER "hotkey-border"
#define ALGUI_STYLE_HOTKEY_TEXT   "hotkey-text"

/* 创建热键框。获得焦点后开始捕获按键。 */
ALG_API alg_widget ALG_CALL algui_hotkey_box_create(alg_widget parent, const alg_rect* rect);

/* key_code 与 alg_widget_event_info.key_code 相同。Windows 使用 VK_*，X11 使用 KeySym。
   mods 为 ALGUI_HOTKEYF_* 的组合。原生键码应在对应平台保存和使用。 */
ALG_API void ALG_CALL algui_hotkey_box_set(alg_widget widget, int32_t mods, int32_t key_code);
/* 返回 mods * 256 + key_code，未设置时返回 0。 */
ALG_API int32_t ALG_CALL algui_hotkey_box_hotkey(alg_widget widget);
ALG_API int32_t ALG_CALL algui_hotkey_box_key_code(alg_widget widget);
ALG_API int32_t ALG_CALL algui_hotkey_box_mods(alg_widget widget);
/* 1 = 当前有一个热键（哪怕只有修饰键、`key_code == 0`） */
ALG_API int32_t ALG_CALL algui_hotkey_box_is_set(alg_widget widget);
/* 清空热键。 */
ALG_API void ALG_CALL algui_hotkey_box_clear(alg_widget widget);

/* invalid_mods 指定无效修饰键组合，匹配时改用 default_mods。两者默认为 0。
   规则不适用于功能键或数字小键盘。 */
ALG_API void ALG_CALL algui_hotkey_box_set_rules(alg_widget widget, int32_t invalid_mods,
                                                 int32_t default_mods);
ALG_API int32_t ALG_CALL algui_hotkey_box_invalid_mods(alg_widget widget);
ALG_API int32_t ALG_CALL algui_hotkey_box_default_mods(alg_widget widget);

/* 读取热键名称。缓冲区不足时返回所需字节数，不含结尾 NUL，成功时返回写入的字节数。 */
ALG_API int32_t ALG_CALL algui_hotkey_box_text(alg_widget widget, char* buf, int32_t cap);
/* 将键码转为键名。未知键使用十六进制表示。返回写入的字节数。 */
ALG_API int32_t ALG_CALL algui_hotkey_box_key_name(int32_t key_code, char* buf, int32_t cap);

/* 热键变化后调用一次。 */
typedef void (ALG_CALL *algui_hotkey_box_change_fn)(alg_widget widget, int32_t mods,
                                                    int32_t key_code, void* user);
ALG_API void ALG_CALL algui_hotkey_box_on_change(alg_widget widget, algui_hotkey_box_change_fn fn,
                                                 void* user);

/* IPv4 地址框（algui.ip_address）。四段可单独设置范围，每段最多三位数字。
   输入三位数字后自动跳到下一段。句点或空格提交当前段，左右方向键切换段。
   段首按退格时切换到上一段并删除末位，上一段为空时仅切换焦点。 */

#define ALGUI_CLASS_IP_ADDRESS "algui.ip_address"

/* 段分隔点两侧的额外间距，默认为 0。 */
#define ALGUI_STYLE_IPADDR_PAD "ipaddr-pad"
/* 色：点（分隔符）的颜色 */
#define ALGUI_STYLE_IPADDR_DOT "ipaddr-dot"

/* 创建。`rect` 是整个 IP 框（四个字段由它等分）。 */
ALG_API alg_widget ALG_CALL algui_ip_address_create(alg_widget parent, const alg_rect* rect);

/* out[0..3] 按顺序存放四个字段。-1 表示空字段。设置时按各自范围限制，默认 0 至 255。 */
ALG_API int32_t ALG_CALL algui_ip_address_get(alg_widget widget, int32_t* out4);
ALG_API void ALG_CALL algui_ip_address_set(alg_widget widget, const int32_t* in4);
/* 任一字段为空时返回 1。 */
ALG_API int32_t ALG_CALL algui_ip_address_is_blank(alg_widget widget);
/* 清空四个字段。 */
ALG_API void ALG_CALL algui_ip_address_clear(alg_widget widget);
/* 单字段取/设（`index` 0..3） */
ALG_API int32_t ALG_CALL algui_ip_address_field(alg_widget widget, int32_t index);
ALG_API void ALG_CALL algui_ip_address_set_field(alg_widget widget, int32_t index, int32_t value);
/* 为指定字段设置数值范围。 */
ALG_API void ALG_CALL algui_ip_address_set_field_range(alg_widget widget, int32_t index,
                                                       int32_t low, int32_t high);
ALG_API int32_t ALG_CALL algui_ip_address_field_low(alg_widget widget, int32_t index);
ALG_API int32_t ALG_CALL algui_ip_address_field_high(alg_widget widget, int32_t index);
/* 将焦点移至指定字段。字段为空时返回 0。 */
ALG_API int32_t ALG_CALL algui_ip_address_set_focus_field(alg_widget widget, int32_t index);
/* 当前焦点在第几格（-1 = 焦点不在本控件上） */
ALG_API int32_t ALG_CALL algui_ip_address_focus_field(alg_widget widget);
/* 第 n 个字段的编辑框借用句柄。尚未创建时返回 0。 */
ALG_API alg_widget ALG_CALL algui_ip_address_field_widget(alg_widget widget, int32_t index);
/* 第 n 格的矩形（控件局部）—— 绘制与命中共用同一处几何 */
ALG_API int32_t ALG_CALL algui_ip_address_field_rect(alg_widget widget, int32_t index,
                                                     alg_rect* out_rect);
/* 三个点各自的矩形（控件局部），`index` 0..2 */
ALG_API int32_t ALG_CALL algui_ip_address_dot_rect(alg_widget widget, int32_t index,
                                                   alg_rect* out_rect);

/* 键入、程序设置或清空引起值变化后调用一次。 */
typedef void (ALG_CALL *algui_ip_address_change_fn)(alg_widget widget, const int32_t* addr4,
                                                    void* user);
ALG_API void ALG_CALL algui_ip_address_on_change(alg_widget widget, algui_ip_address_change_fn fn,
                                                 void* user);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* ALGUI_FIELDS_H */
