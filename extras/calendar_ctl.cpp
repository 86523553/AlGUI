// 月历、日期选择框与公历/农历日期运算。
#include <algui/algui.h>
#include <algui/algui_extras.h>

#include "extras_components.h"
#include "shared/extras_util.h"
#include "shared/widget_access.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <new>
#include <string>
#include <string_view>

namespace {

constexpr uint32_t kCalMagic = 0x43414C21u;     // 'CAL!'
constexpr uint32_t kDateBoxMagic = 0x44425421u; // 'DBT!'

constexpr alg_color kCalDim     {150, 156, 166, 255};
constexpr alg_color kCalWeekend {200, 96, 96, 255};
constexpr alg_color kCalToday   {255, 235, 205, 255};
constexpr alg_color kCalHover   {228, 232, 240, 255};
constexpr alg_color kCalSel     {58, 123, 213, 255};
constexpr alg_color kCalSelText {255, 255, 255, 255};
constexpr alg_color kCalLunar   {108, 118, 134, 255};
constexpr alg_color kCalFest    {225, 29, 72, 255};

// 1900-2100 农历编码表（基准 1900-01-31 = 庚子年正月初一）
// bit 0..3: 闰月（0=无，1..12=闰某月）
// bit 4..15: 农历 12..1 月天数（1=30天，0=29天）
// bit 16: 闰月天数（1=30天，0=29天）
constexpr uint32_t kLunarInfo[201] = {
    0x04bd8,0x04ae0,0x0a570,0x054d5,0x0d260,0x0d950,0x16554,0x056a0,0x09ad0,0x055d2, // 1900-1909
    0x04ae0,0x0a5b6,0x0a4d0,0x0d250,0x1d255,0x0b540,0x0d6a0,0x0ada2,0x095b0,0x14977, // 1910-1919
    0x04970,0x0a4b0,0x0b4b5,0x06a50,0x06d40,0x1ab54,0x02b60,0x09570,0x052f2,0x04970, // 1920-1929
    0x06566,0x0d4a0,0x0ea50,0x06e95,0x05ad0,0x02b60,0x186e3,0x092e0,0x1c8d7,0x0c950, // 1930-1939
    0x0d4a0,0x1d8a6,0x0b550,0x056a0,0x1a5b4,0x025d0,0x092d0,0x0d2b2,0x0a950,0x0b557, // 1940-1949
    0x06ca0,0x0b550,0x15355,0x04da0,0x0a5b0,0x14573,0x052b0,0x0a9a8,0x0e950,0x06aa0, // 1950-1959
    0x0aea6,0x0ab50,0x04b60,0x0aae4,0x0a570,0x05260,0x0f263,0x0d950,0x05b57,0x056a0, // 1960-1969
    0x096d0,0x04dd5,0x04ad0,0x0a4d0,0x0d4d4,0x0d250,0x0d558,0x0b540,0x0b6a0,0x195a6, // 1970-1979
    0x095b0,0x049b0,0x0a974,0x0a4b0,0x0b27a,0x06a50,0x06d40,0x0af46,0x0ab60,0x09570, // 1980-1989
    0x04af5,0x04970,0x064b0,0x074a3,0x0ea50,0x06b58,0x055c0,0x0ab60,0x096d5,0x092e0, // 1990-1999
    0x0c960,0x0d954,0x0d4a0,0x0da50,0x07552,0x056a0,0x0abb7,0x025d0,0x092d0,0x0cab5, // 2000-2009
    0x0a950,0x0b4a0,0x0baa4,0x0ad50,0x055d9,0x04ba0,0x0a5b0,0x15176,0x052b0,0x0a930, // 2010-2019
    0x07954,0x06aa0,0x0ad50,0x05b52,0x04b60,0x0a6e6,0x0a4e0,0x0d260,0x0ea65,0x0d530, // 2020-2029
    0x05aa0,0x076a3,0x096d0,0x04afb,0x04ad0,0x0a4d0,0x1d0b6,0x0d250,0x0d520,0x0dd45, // 2030-2039
    0x0b5a0,0x056d0,0x055b2,0x049b0,0x0a577,0x0a4b0,0x0aa50,0x1b255,0x06d20,0x0ada0, // 2040-2049
    0x14b63,0x09370,0x049f8,0x04970,0x064b0,0x168a6,0x0ea50,0x06b20,0x1a6c4,0x0aae0, // 2050-2059
    0x0a2e0,0x0d2e3,0x0c960,0x0d557,0x0d4a0,0x0da50,0x05d55,0x056a0,0x0a6d0,0x055d4, // 2060-2069
    0x052d0,0x0a9b8,0x0a950,0x0b4a0,0x0b6a6,0x0ad50,0x055a0,0x0aba4,0x0a5b0,0x052b0, // 2070-2079
    0x0b273,0x06930,0x07337,0x06aa0,0x0ad50,0x14b55,0x04b60,0x0a570,0x054e4,0x0d160, // 2080-2089
    0x0e968,0x0d520,0x0daa0,0x16aa6,0x056d0,0x04ae0,0x0a9d4,0x0a2d0,0x0d150,0x0f252, // 2090-2099
    0x0d520                                                                          // 2100
};

constexpr int32_t kSolarTermMinutes[24] = {
    0, 21208, 42467, 63836, 85337, 107014, 128867, 150921,
    173149, 195551, 218072, 240693, 263343, 285989, 308563, 331033,
    353350, 375494, 397447, 419210, 440795, 462224, 483532, 504758
};

constexpr const char* kSolarTermNames[24] = {
    "小寒", "大寒", "立春", "雨水", "惊蛰", "春分", "清明", "谷雨",
    "立夏", "小满", "芒种", "夏至", "小暑", "大暑", "立秋", "处暑",
    "白露", "秋分", "寒露", "霜降", "立冬", "小雪", "大雪", "冬至"
};

int32_t lunar_leap_month(int32_t ly) {
    if (ly < 1900 || ly > 2100) return 0;
    return static_cast<int32_t>(kLunarInfo[ly - 1900] & 0xFu);
}

int32_t lunar_leap_days(int32_t ly) {
    if (lunar_leap_month(ly) == 0) return 0;
    return (kLunarInfo[ly - 1900] & 0x10000u) ? 30 : 29;
}

int32_t lunar_month_days(int32_t ly, int32_t lm) {
    if (ly < 1900 || ly > 2100 || lm < 1 || lm > 12) return 29;
    return (kLunarInfo[ly - 1900] & (0x10000u >> lm)) ? 30 : 29;
}

int32_t lunar_year_days(int32_t ly) {
    if (ly < 1900 || ly > 2100) return 354;
    const uint32_t info = kLunarInfo[ly - 1900];
    int32_t sum = 348;
    for (uint32_t mask = 0x8000u; mask > 0x8u; mask >>= 1) {
        if (info & mask) ++sum;
    }
    return sum + lunar_leap_days(ly);
}

void copy_cstr(char* dst, size_t cap, const char* src) {
    if (!dst || cap == 0) return;
    if (!src) { dst[0] = '\0'; return; }
    const size_t n = std::min(cap - 1, std::strlen(src));
    if (n > 0) std::memcpy(dst, src, n);
    dst[n] = '\0';
}

int32_t copy_truncated_text(std::string_view src, char* buf, int32_t cap) {
    const int32_t n = static_cast<int32_t>(src.size());
    if (buf != nullptr && cap > 0) {
        const int32_t cp = std::min(n, cap - 1);
        if (cp > 0) std::memcpy(buf, src.data(), static_cast<size_t>(cp));
        buf[cp] = '\0';
    }
    return n;
}

// 日期运算。
bool date_leap(int32_t y) {
    return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

int32_t date_days_in_month(int32_t y, int32_t m) {
    static const int32_t days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (m < 1 || m > 12 || y < 1 || y > 9999) return 0;
    if (m == 2 && date_leap(y)) return 29;
    return days[m - 1];
}

bool date_valid(int32_t y, int32_t m, int32_t d) {
    return y >= 1 && y <= 9999 && m >= 1 && m <= 12 && d >= 1 &&
           d <= date_days_in_month(y, m);
}

/// 1 = 周一 .. 7 = 周日（与月历表格的列序一致：一 二 三 四 五 六 日）
int32_t date_weekday(int32_t y, int32_t m, int32_t d) {
    if (!date_valid(y, m, d)) return 0;
    // Sakamoto：0 = 周日
    static const int32_t t[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    const int32_t yy = m < 3 ? y - 1 : y;
    const int32_t w = (yy + yy / 4 - yy / 100 + yy / 400 + t[m - 1] + d) % 7;
    return w == 0 ? 7 : w;
}

// 按 Howard Hinnant 的 days_from_civil 算法在公历日期和连续日序号之间转换。
int32_t date_to_days(int32_t y, int32_t m, int32_t d) {
    y -= m <= 2 ? 1 : 0;
    const int32_t era = (y >= 0 ? y : y - 399) / 400;
    const int32_t yoe = y - era * 400;
    const int32_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const int32_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

void date_from_days(int32_t z, int32_t& y, int32_t& m, int32_t& d) {
    z += 719468;
    const int32_t era = (z >= 0 ? z : z - 146096) / 146097;
    const int32_t doe = z - era * 146097;
    const int32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    y = yoe + era * 400;
    const int32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const int32_t mp = (5 * doy + 2) / 153;
    d = doy - (153 * mp + 2) / 5 + 1;
    m = mp + (mp < 10 ? 3 : -9);
    if (m <= 2) ++y;
}

/// 通过连续日序计算日期偏移。
void date_add_days(int32_t y, int32_t m, int32_t d, int32_t n, int32_t& oy, int32_t& om,
                   int32_t& od) {
    date_from_days(date_to_days(y, m, d) + n, oy, om, od);
}

// 目标月份没有指定日时退到该月最后一天。
void date_add_months(int32_t y, int32_t m, int32_t d, int32_t n, int32_t& oy, int32_t& om,
                     int32_t& od) {
    int32_t total = (y * 12 + (m - 1)) + n;
    if (total < 0) total = 0;
    oy = total / 12;
    om = total % 12 + 1;
    const int32_t dim = date_days_in_month(oy, om);
    od = d > dim ? dim : (d < 1 ? 1 : d);
}

// 使用本地时区的日期。
void date_today(int32_t& y, int32_t& m, int32_t& d) {
    const std::time_t now = std::time(nullptr);
    std::tm tmv{};
#if defined(_WIN32)
    if (localtime_s(&tmv, &now) != 0) { y = 1970; m = 1; d = 1; return; }
#else
    if (localtime_r(&now, &tmv) == nullptr) { y = 1970; m = 1; d = 1; return; }
#endif
    y = tmv.tm_year + 1900;
    m = tmv.tm_mon + 1;
    d = tmv.tm_mday;
}

int32_t date_solar_term_index(int32_t y, int32_t m, int32_t d) {
    if (y < 1900 || y > 2100 || m < 1 || m > 12) return 0;
    const int32_t base_days = date_to_days(1900, 1, 6);
    const int32_t target_days = date_to_days(y, m, d);
    const int32_t i0 = (m - 1) * 2;
    for (int32_t k = 0; k < 2; ++k) {
        const int32_t idx = i0 + k;
        const double sec = 31556925.9747 * static_cast<double>(y - 1900)
                         + static_cast<double>(kSolarTermMinutes[idx]) * 60.0
                         + 2.0 * 3600.0 + 5.0 * 60.0;
        const int32_t day_off = static_cast<int32_t>(std::floor(sec / 86400.0));
        if (base_days + day_off == target_days) return idx + 1;
    }
    return 0;
}

bool date_to_lunar_impl(int32_t y, int32_t m, int32_t d, alg_lunar_date& out) {
    if (!date_valid(y, m, d) || y < 1900 || y > 2100) return false;
    const int32_t base = date_to_days(1900, 1, 31);
    int32_t offset = date_to_days(y, m, d) - base;
    if (offset < 0) return false;

    int32_t ly = 1900;
    while (ly <= 2100 && offset > 0) {
        const int32_t yd = lunar_year_days(ly);
        if (offset < yd) break;
        offset -= yd;
        ++ly;
    }
    if (ly > 2100) return false;

    const int32_t lm_leap = lunar_leap_month(ly);
    bool is_leap = false;
    int32_t lm = 1;
    while (lm <= 12 && offset > 0) {
        int32_t md = 0;
        if (lm_leap > 0 && lm == lm_leap + 1 && !is_leap) {
            --lm;
            is_leap = true;
            md = lunar_leap_days(ly);
        } else {
            md = lunar_month_days(ly, lm);
        }
        if (offset < md) break;
        offset -= md;
        if (is_leap && lm == lm_leap) is_leap = false;
        ++lm;
    }
    if (offset == 0 && lm_leap > 0 && lm == lm_leap + 1) {
        if (is_leap) is_leap = false;
        else { is_leap = true; --lm; }
    }
    const int32_t ld = offset + 1;

    out = {};
    out.struct_size = static_cast<uint32_t>(sizeof(alg_lunar_date));
    out.lunar_year = ly;
    out.lunar_month = lm;
    out.lunar_day = ld;
    out.is_leap = is_leap ? 1 : 0;
    out.solar_term = date_solar_term_index(y, m, d);
    out.weekday = date_weekday(y, m, d);
    out.month_days = is_leap ? lunar_leap_days(ly) : lunar_month_days(ly, lm);
    out.year_days = lunar_year_days(ly);

    static const char* const kGan[10] = {"甲","乙","丙","丁","戊","己","庚","辛","壬","癸"};
    static const char* const kZhi[12] = {"子","丑","寅","卯","辰","巳","午","未","申","酉","戌","亥"};
    static const char* const kZodiac[12] = {"鼠","牛","虎","兔","龙","蛇","马","羊","猴","鸡","狗","猪"};
    static const char* const kMonth[13] = {
        "", "正月", "二月", "三月", "四月", "五月", "六月",
        "七月", "八月", "九月", "十月", "冬月", "腊月"
    };
    static const char* const kDay[31] = {
        "", "初一","初二","初三","初四","初五","初六","初七","初八","初九","初十",
        "十一","十二","十三","十四","十五","十六","十七","十八","十九","二十",
        "廿一","廿二","廿三","廿四","廿五","廿六","廿七","廿八","廿九","三十"
    };

    const int32_t gz_idx = (ly - 4) % 60;
    const int32_t norm = gz_idx < 0 ? gz_idx + 60 : gz_idx;
    std::snprintf(out.ganzhi_utf8, sizeof(out.ganzhi_utf8), "%s%s", kGan[norm % 10], kZhi[norm % 12]);
    copy_cstr(out.zodiac_utf8, sizeof(out.zodiac_utf8), kZodiac[norm % 12]);
    if (out.solar_term >= 1 && out.solar_term <= 24) {
        copy_cstr(out.solar_term_utf8, sizeof(out.solar_term_utf8), kSolarTermNames[out.solar_term - 1]);
    }

    // 识别传统农历节日与常用公历节日
    const char* fest = nullptr;
    if (!is_leap) {
        if (lm == 1 && ld == 1) fest = "春节";
        else if (lm == 1 && ld == 15) fest = "元宵";
        else if (lm == 2 && ld == 2) fest = "龙抬头";
        else if (lm == 5 && ld == 5) fest = "端午";
        else if (lm == 7 && ld == 7) fest = "七夕";
        else if (lm == 7 && ld == 15) fest = "中元";
        else if (lm == 8 && ld == 15) fest = "中秋";
        else if (lm == 9 && ld == 9) fest = "重阳";
        else if (lm == 12 && ld == 8) fest = "腊八";
        else if (lm == 12 && ld == 23) fest = "小年";
        else if (lm == 12 && ld == lunar_month_days(ly, 12)) fest = "除夕";
    }
    if (!fest) {
        if (m == 1 && d == 1) fest = "元旦";
        else if (m == 5 && d == 1) fest = "劳动节";
        else if (m == 10 && d == 1) fest = "国庆";
    }
    if (fest) {
        out.is_festival = 1;
        copy_cstr(out.festival_utf8, sizeof(out.festival_utf8), fest);
    }

    char month_buf[24];
    if (is_leap) std::snprintf(month_buf, sizeof(month_buf), "闰%s", kMonth[std::clamp(lm, 1, 12)]);
    else copy_cstr(month_buf, sizeof(month_buf), kMonth[std::clamp(lm, 1, 12)]);
    const char* day_str = kDay[std::clamp(ld, 1, 30)];
    copy_cstr(out.month_label_utf8, sizeof(out.month_label_utf8), month_buf);
    copy_cstr(out.lunar_day_utf8, sizeof(out.lunar_day_utf8), day_str);

    // 格子副标优先级：传统节日 > 二十四节气 > 初一显示月名 > 普通农历日
    if (fest) {
        copy_cstr(out.day_label_utf8, sizeof(out.day_label_utf8), fest);
    } else if (out.solar_term >= 1 && out.solar_term <= 24) {
        copy_cstr(out.day_label_utf8, sizeof(out.day_label_utf8), kSolarTermNames[out.solar_term - 1]);
    } else if (ld == 1) {
        copy_cstr(out.day_label_utf8, sizeof(out.day_label_utf8), month_buf);
    } else {
        copy_cstr(out.day_label_utf8, sizeof(out.day_label_utf8), day_str);
    }

    std::snprintf(out.full_label_utf8, sizeof(out.full_label_utf8), "%s%s年 %s%s",
                  out.ganzhi_utf8, out.zodiac_utf8, month_buf, day_str);
    return true;
}

bool lunar_to_date_impl(int32_t ly, int32_t lm, int32_t ld, bool is_leap,
                        int32_t& oy, int32_t& om, int32_t& od) {
    if (ly < 1900 || ly > 2100 || lm < 1 || lm > 12) return false;
    const int32_t leap_m = lunar_leap_month(ly);
    if (is_leap && leap_m != lm) return false;
    const int32_t mdays = is_leap ? lunar_leap_days(ly) : lunar_month_days(ly, lm);
    if (mdays <= 0 || ld < 1 || ld > mdays) return false;

    int32_t offset = 0;
    for (int32_t y = 1900; y < ly; ++y) {
        offset += lunar_year_days(y);
    }
    for (int32_t m = 1; m < lm; ++m) {
        offset += lunar_month_days(ly, m);
        if (leap_m > 0 && m == leap_m) offset += lunar_leap_days(ly);
    }
    if (is_leap) {
        offset += lunar_month_days(ly, lm);
    }
    offset += (ld - 1);
    date_from_days(date_to_days(1900, 1, 31) + offset, oy, om, od);
    return date_valid(oy, om, od);
}

std::string format_lunar_date_impl(int32_t y, int32_t m, int32_t d, const char* fmt) {
    alg_lunar_date ld{};
    const bool ok = date_to_lunar_impl(y, m, d, ld);
    const char* tpl = (fmt && *fmt) ? fmt : "%Y年(%S)%M%D %y-%m-%d";
    std::string out;
    out.reserve(64);
    char num[16];
    for (const char* p = tpl; *p; ++p) {
        if (*p == '%' && p[1] != '\0') {
            ++p;
            switch (*p) {
                case 'Y': if (ok) out += ld.ganzhi_utf8; break;
                case 'S': if (ok) out += ld.zodiac_utf8; break;
                case 'M': if (ok) out += ld.month_label_utf8; break;
                case 'D': if (ok) out += ld.lunar_day_utf8; break;
                case 'J': if (ok) out += ld.solar_term_utf8; break;
                case 'F': if (ok) out += ld.festival_utf8; break;
                case 'y': std::snprintf(num, sizeof(num), "%04d", y); out += num; break;
                case 'm': std::snprintf(num, sizeof(num), "%d", m); out += num; break;
                case 'd': std::snprintf(num, sizeof(num), "%d", d); out += num; break;
                case '%': out.push_back('%'); break;
                default: out.push_back('%'); out.push_back(*p); break;
            }
        } else {
            out.push_back(*p);
        }
    }
    return out;
}

// 月历
struct CalendarState {
    uint32_t magic = 0;
    int32_t has_date = 0;              ///< 有没有选中（没选中时键盘从"今天"起算）
    int32_t year = 0, month = 1, day = 1;
    int32_t view_year = 0, view_month = 1;   ///< 正在看哪个月（翻月只改它）
    int32_t show_lunar = 0;            ///< 1 = 显示农历、节气与传统节日
    std::string format_text;           ///< 可选格式化模板（%Y/%S/%M/%D/%y/%m/%d）
    int32_t hover = -1;                ///< 悬停格（0..41）
    int32_t pressed = -1;              ///< 按下格/区域
    int32_t released = -1;             ///< 抬起时落在哪（ACTIVATE 里与 pressed 比）
    int32_t mouse_armed = 0;           ///< 记录 ACTIVATE 的输入设备
    algui_calendar_change_fn on_change = nullptr;
    void* change_user = nullptr;
    algui_calendar_pick_fn on_pick = nullptr;
    void* pick_user = nullptr;
};

// 绘制和命中共用同一份日历网格。
struct CalGrid {
    alg_rect header{};
    alg_rect prev_btn{};
    alg_rect next_btn{};
    alg_rect today_btn{};
    alg_rect week{};
    alg_rect cells[42]{};
    int32_t first_offset = 0;   ///< 第 0 格相对"视图月 1 号"的天偏移（= 1 - 一号是周几）
};

/// 标题条上的三个热区（命中用）
constexpr int32_t kCalZoneNone = -1;
constexpr int32_t kCalZonePrev = -2;
constexpr int32_t kCalZoneNext = -3;
constexpr int32_t kCalZoneToday = -4;

CalGrid cal_layout(alg_widget self, CalendarState& s) {
    const alg_rect body = alg_widget_get_bounds(self);
    CalGrid g{};
    const float hh = style_num(self, ALGUI_STYLE_CAL_HEADER_H, 32.0f);
    const float wh = style_num(self, ALGUI_STYLE_CAL_WEEK_H, 22.0f);
    float cw = style_num(self, ALGUI_STYLE_CAL_CELL_W, 0.0f);
    if (cw <= 0.0f) cw = body.w / 7.0f;
    float ch = style_num(self, ALGUI_STYLE_CAL_CELL_H, 0.0f);
    if (ch <= 0.0f) {
        const float rest = body.h - hh - wh;
        ch = rest > 0.0f ? rest / 6.0f : 0.0f;
    }
    g.header = alg_rect{body.x, body.y, body.w, hh};
    g.prev_btn = alg_rect{body.x + 4.0f, body.y + 2.0f, 20.0f, hh - 4.0f};
    g.next_btn = alg_rect{body.x + body.w - 24.0f, body.y + 2.0f, 20.0f, hh - 4.0f};
    g.today_btn = alg_rect{body.x + body.w - 64.0f, body.y + 2.0f, 36.0f, hh - 4.0f};
    g.week = alg_rect{body.x, body.y + hh, body.w, wh};
    const int32_t wd = date_weekday(s.view_year, s.view_month, 1);
    g.first_offset = 1 - wd;       // 一号在第 (wd-1) 列 → 第 0 格是 wd-1 天前
    for (int32_t i = 0; i < 42; ++i) {
        g.cells[i] = alg_rect{body.x + static_cast<float>(i % 7) * cw,
                              body.y + hh + wh + static_cast<float>(i / 7) * ch, cw, ch};
    }
    return g;
}

// 包括当月前后用于补齐整周的日期。
void cal_cell_date(const CalendarState& s, const CalGrid& g, int32_t i, int32_t& y, int32_t& m,
                   int32_t& d) {
    const int32_t days = date_to_days(s.view_year, s.view_month, 1) + g.first_offset + i;
    date_from_days(days, y, m, d);
}

bool cal_in(const alg_rect& r, float x, float y) {
    return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h;
}

/// 指针局部坐标 → 区域（-2/-3/-4 = 标题条三个按钮，0..41 = 格，-1 = 没命中）。
/// 单元格矩形采用窗口坐标，需加上控件原点。
int32_t cal_hit(alg_widget self, const CalGrid& g, float lx, float ly) {
    const alg_rect body = alg_widget_get_bounds(self);
    const float wx = lx + body.x;
    const float wy = ly + body.y;
    if (cal_in(g.prev_btn, wx, wy)) return kCalZonePrev;
    if (cal_in(g.next_btn, wx, wy)) return kCalZoneNext;
    if (cal_in(g.today_btn, wx, wy)) return kCalZoneToday;
    for (int32_t i = 0; i < 42; ++i) {
        if (cal_in(g.cells[i], wx, wy)) return i;
    }
    return kCalZoneNone;
}

/// 选中某一天（统一入口）：fire_pick = 用户提交（点/回车），fire_change = 值真的变了。
void cal_select(alg_widget self, CalendarState& s, int32_t y, int32_t m, int32_t d, bool fire_pick) {
    const int32_t dim = date_days_in_month(y, m) > 0 ? date_days_in_month(y, m) : 31;
    if (d > dim) d = dim;
    if (d < 1) d = 1;
    if (m < 1) m = 1;
    if (m > 12) m = 12;
    const bool changed = !s.has_date || s.year != y || s.month != m || s.day != d;
    s.has_date = 1;
    s.year = y;
    s.month = m;
    s.day = d;
    alg_widget_invalidate(self);
    if (changed && s.on_change != nullptr) s.on_change(self, y, m, d, s.change_user);
    if (fire_pick && s.on_pick != nullptr) s.on_pick(self, y, m, d, s.pick_user);
}

// 切换显示月份时保留选中日期。
void cal_set_view(alg_widget self, CalendarState& s, int32_t y, int32_t m) {
    while (m < 1) { m += 12; --y; }
    while (m > 12) { m -= 12; ++y; }
    if (y < 1) y = 1;
    if (y > 9999) y = 9999;
    if (y == s.view_year && m == s.view_month) return;
    s.view_year = y;
    s.view_month = m;
    alg_widget_invalidate(self);
}

// 未选中时从今天开始移动，视图跟随选中日期。
void cal_step(alg_widget self, CalendarState& s, int32_t days, int32_t months) {
    int32_t y = s.has_date ? s.year : 0;
    int32_t m = s.has_date ? s.month : 1;
    int32_t d = s.has_date ? s.day : 1;
    if (!s.has_date) date_today(y, m, d);
    if (months != 0) {
        int32_t oy = 0, om = 0, od = 0;
        date_add_months(y, m, d, months, oy, om, od);
        y = oy; m = om; d = od;
    }
    if (days != 0) {
        int32_t oy = 0, om = 0, od = 0;
        date_add_days(y, m, d, days, oy, om, od);
        y = oy; m = om; d = od;
    }
    cal_set_view(self, s, y, m);
    cal_select(self, s, y, m, d, /*fire_pick=*/false);
}

void cal_today(alg_widget self, CalendarState& s, bool pick) {
    int32_t y = 1970, m = 1, d = 1;
    date_today(y, m, d);
    cal_set_view(self, s, y, m);
    cal_select(self, s, y, m, d, pick);
}

/// 绘制实心方向箭头。
void cal_draw_triangle(alg_canvas* canvas, const alg_rect& box, alg_color color, int32_t dir) {
    const float cx = box.x + box.w * 0.5f;
    const float cy = box.y + box.h * 0.5f;
    const float s = 4.0f;
    alg_point tri[3]{};
    if (dir < 0) {                       // ←
        tri[0] = alg_point{cx - s, cy};
        tri[1] = alg_point{cx + s, cy - s};
        tri[2] = alg_point{cx + s, cy + s};
    } else if (dir > 0) {                // →
        tri[0] = alg_point{cx + s, cy};
        tri[1] = alg_point{cx - s, cy - s};
        tri[2] = alg_point{cx - s, cy + s};
    } else {                             // ▼
        tri[0] = alg_point{cx - s, cy - s};
        tri[1] = alg_point{cx + s, cy - s};
        tri[2] = alg_point{cx, cy + s};
    }
    alg_canvas_fill_polygon(canvas, tri, 3, color);
}

int32_t ALG_CALL calendar_proc(alg_widget self, int32_t event,
                               const alg_widget_event_info* info, void* /*user*/) {
    auto raw = alg_widget_user_data(self);
    if (raw == nullptr) return 0;
    if (event == ALG_WE_INIT) {
        auto* fresh = new (raw) CalendarState();
        fresh->magic = kCalMagic;
        int32_t y = 1970, m = 1, d = 1;
        date_today(y, m, d);
        fresh->view_year = y;
        fresh->view_month = m;
        // 初始"看今天"，但不替调用方选中（与单选钮同一条约定：库不挑默认值）
        return 1;
    }
    auto* s = static_cast<CalendarState*>(raw);
    if (event == ALG_WE_DESTROY) {
        if (s->magic == kCalMagic) s->~CalendarState();
        return 0;
    }
    if (s->magic != kCalMagic) return 0;

    switch (event) {
        case ALG_WE_PAINT: {
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;
            const CalGrid g = cal_layout(self, *s);
            int32_t ty = 1970, tm = 1, td = 1;
            date_today(ty, tm, td);
            const alg_color fg = alg_widget_style_color(self, ALG_STYLE_TEXT_COLOR,
                                                        alg_color{34, 38, 44, 255},
                                                        ALG_STYLE_ANY_STATE);
            const alg_color title_bg = alg_widget_style_color(self, ALG_STYLE_BACKGROUND,
                                                              alg_color{0, 0, 0, 0},
                                                              ALG_STYLE_ANY_STATE);
            const alg_color line = alg_widget_style_color(self, ALG_STYLE_BORDER_COLOR,
                                                          alg_color{216, 222, 230, 255},
                                                          ALG_STYLE_ANY_STATE);
            if (title_bg.a > 0) alg_canvas_fill_rect(canvas, &g.header, title_bg);
            const bool show_lunar = (s->show_lunar != 0) ||
                (style_num(self, ALGUI_STYLE_CAL_SHOW_LUNAR, 0.0f) >= 0.5f);
            // 标题 + 三个按钮（‹ › 今天）
            char title[96];
            if (show_lunar) {
                alg_lunar_date mid{};
                if (date_to_lunar_impl(s->view_year, s->view_month, 15, mid)) {
                    std::snprintf(title, sizeof(title), "%d年%d月 · %s%s年",
                                  s->view_year, s->view_month, mid.ganzhi_utf8, mid.zodiac_utf8);
                } else {
                    std::snprintf(title, sizeof(title), "%d年%d月", s->view_year, s->view_month);
                }
            } else {
                std::snprintf(title, sizeof(title), "%d年%d月", s->view_year, s->view_month);
            }
            alg_rect tr{g.prev_btn.x + g.prev_btn.w + 4.0f, g.header.y,
                        g.today_btn.x - (g.prev_btn.x + g.prev_btn.w + 8.0f), g.header.h};
            if (tr.w > 0.0f) {
                alg_canvas_draw_text(canvas, self, title, &tr, fg, ALG_ALIGN_LEFT,
                                     ALG_VALIGN_MIDDLE);
            }
            cal_draw_triangle(canvas, g.prev_btn, fg, -1);
            cal_draw_triangle(canvas, g.next_btn, fg, 1);
            alg_canvas_draw_text(canvas, self, "今天", &g.today_btn, fg, ALG_ALIGN_CENTER,
                                 ALG_VALIGN_MIDDLE);
            static const char* const kWeek[7] = {"一", "二", "三", "四", "五", "六", "日"};
            const alg_color weekend = alg_widget_style_color(self, ALGUI_STYLE_CAL_WEEKEND,
                                                            kCalWeekend, ALG_STYLE_ANY_STATE);
            const float cw = g.cells[1].x - g.cells[0].x;
            for (int32_t i = 0; i < 7; ++i) {
                alg_rect wr{g.week.x + static_cast<float>(i) * cw, g.week.y, cw, g.week.h};
                alg_canvas_draw_text(canvas, self, kWeek[i], &wr, i >= 5 ? weekend : fg,
                                     ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE);
            }
            if (line.a > 0 && g.week.h > 1.0f) {
                const alg_rect ln{g.week.x, g.week.y + g.week.h - 1.0f, g.week.w, 1.0f};
                alg_canvas_fill_rect(canvas, &ln, line);
            }
            // 42 格
            const alg_color dim = alg_widget_style_color(self, ALGUI_STYLE_CAL_DIM, kCalDim,
                                                         ALG_STYLE_ANY_STATE);
            const alg_color hover = alg_widget_style_color(self, ALGUI_STYLE_CAL_HOVER, kCalHover,
                                                           ALG_STYLE_ANY_STATE);
            const alg_color today_bg = alg_widget_style_color(self, ALGUI_STYLE_CAL_TODAY,
                                                              kCalToday, ALG_STYLE_ANY_STATE);
            const alg_color sel = alg_widget_style_color(self, ALGUI_STYLE_CAL_SELECTED, kCalSel,
                                                         ALG_STYLE_ANY_STATE);
            const alg_color sel_fg = alg_widget_style_color(self, ALGUI_STYLE_CAL_SEL_TEXT,
                                                            kCalSelText, ALG_STYLE_ANY_STATE);
            const alg_color lunar_fg = alg_widget_style_color(self, ALGUI_STYLE_CAL_LUNAR_COLOR,
                                                              kCalLunar, ALG_STYLE_ANY_STATE);
            const alg_color fest_fg = alg_widget_style_color(self, ALGUI_STYLE_CAL_FESTIVAL_COLOR,
                                                             kCalFest, ALG_STYLE_ANY_STATE);
            for (int32_t i = 0; i < 42; ++i) {
                if (g.cells[i].w <= 0.0f || g.cells[i].h <= 0.0f) continue;
                int32_t cy = 1970, cm = 1, cd = 1;
                cal_cell_date(*s, g, i, cy, cm, cd);
                const bool in_month = cm == s->view_month && cy == s->view_year;
                const bool is_sel = s->has_date && s->year == cy && s->month == cm && s->day == cd;
                const bool is_today = cy == ty && cm == tm && cd == td;
                const bool is_hover = i == s->hover;
                alg_rect box = g.cells[i];
                box.x += 2.0f;
                box.y += 1.0f;
                box.w -= 4.0f;
                box.h -= 2.0f;
                if (is_sel) {
                    alg_canvas_fill_round_rect(canvas, &box, 4.0f, sel);
                } else if (is_hover) {
                    alg_canvas_fill_round_rect(canvas, &box, 4.0f, hover);
                } else if (is_today) {
                    alg_canvas_fill_round_rect(canvas, &box, 4.0f, today_bg);
                }
                const int32_t col = i % 7;
                alg_color cell_fg = fg;
                if (is_sel) cell_fg = sel_fg;
                else if (!in_month) cell_fg = dim;
                else if (col >= 5) cell_fg = weekend;
                char num[8];
                std::snprintf(num, sizeof(num), "%d", cd);
                if (show_lunar && g.cells[i].h >= 24.0f) {
                    alg_lunar_date ld{};
                    const bool has_lunar = date_to_lunar_impl(cy, cm, cd, ld);
                    const float top_h = g.cells[i].h * 0.56f;
                    const alg_rect top_r{g.cells[i].x, g.cells[i].y + 1.0f, g.cells[i].w, top_h};
                    const alg_rect bot_r{g.cells[i].x, g.cells[i].y + top_h - 1.0f,
                                         g.cells[i].w, g.cells[i].h - top_h};
                    const float day_pt = std::clamp(top_h * 0.66f, 10.5f, 13.5f);
                    const float lun_pt = std::clamp(bot_r.h * 0.68f, 8.5f, 10.5f);
                    alg_canvas_draw_text_sized(canvas, self, num, &top_r, cell_fg,
                                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, day_pt);
                    if (has_lunar && ld.day_label_utf8[0] != '\0') {
                        alg_color sub_fg = lunar_fg;
                        const bool accent = (ld.is_festival != 0 || ld.solar_term > 0 || ld.lunar_day == 1);
                        if (is_sel) {
                            sub_fg = alg_color{sel_fg.r, sel_fg.g, sel_fg.b,
                                               static_cast<uint8_t>(accent ? 255 : 220)};
                        } else if (!in_month) {
                            sub_fg = alg_color{dim.r, dim.g, dim.b, 180};
                        } else if (ld.is_festival != 0 || ld.solar_term > 0) {
                            sub_fg = fest_fg;
                        } else if (ld.lunar_day == 1) {
                            sub_fg = sel;
                        }
                        alg_canvas_draw_text_sized(canvas, self, ld.day_label_utf8, &bot_r, sub_fg,
                                                   ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, lun_pt);
                    }
                } else {
                    alg_canvas_draw_text(canvas, self, num, &g.cells[i], cell_fg, ALG_ALIGN_CENTER,
                                         ALG_VALIGN_MIDDLE);
                }
            }
            return 1;
        }

        case ALG_WE_POINTER_MOVE: {
            const CalGrid g = cal_layout(self, *s);
            const int32_t hit = cal_hit(self, g, info->x, info->y);
            const int32_t hover = hit >= 0 ? hit : -1;
            if (hover != s->hover) {
                s->hover = hover;
                alg_widget_invalidate(self);
            }
            return 1;
        }

        case ALG_WE_POINTER_LEAVE:
            if (s->hover != -1) {
                s->hover = -1;
                alg_widget_invalidate(self);
            }
            return 0;

        case ALG_WE_POINTER_DOWN: {
            const CalGrid g = cal_layout(self, *s);
            s->pressed = cal_hit(self, g, info->x, info->y);
            s->mouse_armed = 1;
            return s->pressed != kCalZoneNone ? 1 : 0;
        }

        case ALG_WE_POINTER_UP: {
            const CalGrid g = cal_layout(self, *s);
            s->released = cal_hit(self, g, info->x, info->y);
            return 1;
        }

        case ALG_WE_ACTIVATE: {
            // 鼠标来的 ACTIVATE：按下与抬起落在同一处才算数（拖走取消），
            // 与工具栏/按钮同一套手感；键鼠两条路在这里合流，避免"点一次提交两回"。
            const CalGrid g = cal_layout(self, *s);
            int32_t zone = kCalZoneNone;
            if (s->mouse_armed) {
                s->mouse_armed = 0;
                if (s->released != s->pressed) return 1;
                zone = s->pressed;
            } else {
                // 通过空格或回车提交当前日期。
                if (!s->has_date) {
                    cal_today(self, *s, true);
                    return 1;
                }
                cal_select(self, *s, s->year, s->month, s->day, /*fire_pick=*/true);
                return 1;
            }
            if (zone == kCalZonePrev || zone == kCalZoneNext) {
                int32_t y = 0, m = 0, d = 0;
                date_add_months(s->view_year, s->view_month, 1, zone == kCalZonePrev ? -1 : 1, y, m,
                                d);
                cal_set_view(self, *s, y, m);          // 翻月不提交选择
                return 1;
            }
            if (zone == kCalZoneToday) {
                cal_today(self, *s, /*pick=*/true);
                return 1;
            }
            if (zone >= 0) {
                int32_t y = 1970, m = 1, d = 1;
                cal_cell_date(*s, g, zone, y, m, d);
                // 选中相邻月份的日期时同时切换月份。
                cal_set_view(self, *s, y, m);
                cal_select(self, *s, y, m, d, /*fire_pick=*/true);
                return 1;
            }
            return 1;
        }

        case ALG_WE_KEY_DOWN: {
            switch (info->key) {
                case ALG_KEY_LEFT:  cal_step(self, *s, -1, 0); return 1;
                case ALG_KEY_RIGHT: cal_step(self, *s, 1, 0); return 1;
                case ALG_KEY_UP:    cal_step(self, *s, -7, 0); return 1;
                case ALG_KEY_DOWN:  cal_step(self, *s, 7, 0); return 1;
                case ALG_KEY_HOME:  cal_step(self, *s, 0, -1); return 1;   // 内核没有 PageUp/Down
                case ALG_KEY_END:   cal_step(self, *s, 0, 1); return 1;
                default: return 0;
            }
        }

        default:
            return 0;
    }
}

// 日期框（显示 + 弹层宿主）
struct DateBoxState {
    uint32_t magic = 0;
    int32_t has_date = 0;
    int32_t year = 0, month = 1, day = 1;
    int32_t format = ALGUI_DATE_FMT_ISO;
    int32_t show_lunar = 0;
    std::string format_text;  ///< 自定义格式化模板（非空时覆盖 format）
    alg_widget popup =  0;    ///< 弹层容器（懒建，挂在宿主窗口上）
    alg_widget cal =  0;      ///< 里面的月历
    algui_date_box_change_fn on_change = nullptr;
    void* change_user = nullptr;
};

/// 弹层里那个月历还活着吗（句柄过魔数校验，关掉后自然为假）
alg_widget date_box_live_cal(DateBoxState& s) {
    if (s.cal == 0 || state_of(s.cal, kCalMagic) == 0) {
        s.cal = 0;
        s.popup = 0;
        return 0;
    }
    return s.cal;
}

/// 按当前格式渲染文本（日期→文本只在这一个地方，绘制与查询都用它）
std::string date_box_render(const DateBoxState& s) {
    if (!s.has_date) return std::string();
    if (!s.format_text.empty()) {
        return format_lunar_date_impl(s.year, s.month, s.day, s.format_text.c_str());
    }
    char buf[128];
    switch (s.format) {
        case ALGUI_DATE_FMT_CN:
            std::snprintf(buf, sizeof(buf), "%d年%d月%d日", s.year, s.month, s.day);
            break;
        case ALGUI_DATE_FMT_ISO_WEEK: {
            static const char* const kWeek[8] = {"", "周一", "周二", "周三", "周四",
                                                 "周五", "周六", "周日"};
            const int32_t wd = date_weekday(s.year, s.month, s.day);
            std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d %s", s.year, s.month, s.day,
                          (wd >= 1 && wd <= 7) ? kWeek[wd] : "");
            break;
        }
        case ALGUI_DATE_FMT_CN_LUNAR: {
            alg_lunar_date ld{};
            if (date_to_lunar_impl(s.year, s.month, s.day, ld)) {
                const char* tail = std::strchr(ld.full_label_utf8, ' ');
                const char* sub = (ld.is_festival || ld.solar_term > 0)
                                      ? ld.day_label_utf8
                                      : (tail ? tail + 1 : ld.day_label_utf8);
                std::snprintf(buf, sizeof(buf), "%d年%d月%d日 (%s)", s.year, s.month, s.day, sub);
            } else {
                std::snprintf(buf, sizeof(buf), "%d年%d月%d日", s.year, s.month, s.day);
            }
            break;
        }
        default:
            std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d", s.year, s.month, s.day);
            break;
    }
    return std::string(buf);
}

void date_box_set_value(alg_widget self, DateBoxState& s, int32_t y, int32_t m, int32_t d,
                        bool fire) {
    const int32_t dim = date_days_in_month(y, m);
    if (dim <= 0) return;
    if (d > dim) d = dim;
    if (d < 1) d = 1;
    const bool changed = !s.has_date || s.year != y || s.month != m || s.day != d;
    s.has_date = 1;
    s.year = y;
    s.month = m;
    s.day = d;
    alg_widget_invalidate(self);
    if (changed && fire && s.on_change != nullptr) s.on_change(self, y, m, d, s.change_user);
}

// 从月历向日期框同步选中值。
void ALG_CALL date_box_cal_change(alg_widget /*cal*/, int32_t y, int32_t m, int32_t d, void* user) {
    auto self = alg_widget_from_user(user);
    auto* s = static_cast<DateBoxState*>(state_of(self, kDateBoxMagic));
    if (s == nullptr) return;
    date_box_set_value(self, *s, y, m, d, /*fire=*/true);
}

// 点选或按回车提交日期后关闭弹层。
void ALG_CALL date_box_cal_pick(alg_widget /*cal*/, int32_t y, int32_t m, int32_t d, void* user) {
    auto self = alg_widget_from_user(user);
    auto* s = static_cast<DateBoxState*>(state_of(self, kDateBoxMagic));
    if (s == nullptr) return;
    date_box_set_value(self, *s, y, m, d, /*fire=*/true);
    if (date_box_live_cal(*s) != 0 && s->popup != 0) algui_popup_close(s->popup);
}

void date_box_close(DateBoxState& s) {
    if (s.popup != 0) algui_popup_close(s.popup);
    s.popup = 0;
    s.cal = 0;
}

void date_box_open(alg_widget self, DateBoxState& s) {
    if (date_box_live_cal(s) != 0) return;
    const alg_rect body = alg_widget_get_bounds(self);
    const bool show_lunar = (s.show_lunar != 0) ||
        (style_num(self, ALGUI_STYLE_CAL_SHOW_LUNAR, 0.0f) >= 0.5f) ||
        (s.format == ALGUI_DATE_FMT_CN_LUNAR);
    float cw = style_num(self, ALGUI_STYLE_CAL_CELL_W, show_lunar ? 38.0f : 30.0f);
    if (cw <= 0.0f) cw = show_lunar ? 38.0f : 30.0f;
    const float hh = style_num(self, ALGUI_STYLE_CAL_HEADER_H, 32.0f);
    const float wh = style_num(self, ALGUI_STYLE_CAL_WEEK_H, 22.0f);
    float ch = style_num(self, ALGUI_STYLE_CAL_CELL_H, show_lunar ? 34.0f : 24.0f);
    if (ch <= 0.0f) ch = show_lunar ? 34.0f : 24.0f;
    const float pw = cw * 7.0f + 2.0f;
    const float ph = hh + wh + ch * 6.0f + 2.0f;

    // 先试下方；放不下翻到上方（与下拉框同一套判据：拿窗口根控件的矩形当屏幕）
    const alg_rect root_rect = alg_widget_get_bounds(top_ancestor(self));
    const float gap = 2.0f;
    float y = body.y + body.h + gap;
    const float below = root_rect.y + root_rect.h - y;
    float h = ph;
    if (below < ph) {
        const float above = body.y - gap - root_rect.y;
        if (above > below) {
            h = above < ph ? above : ph;
            y = body.y - gap - h;
        } else {
            h = below;
        }
    }
    if (h < hh + wh + ch) h = hh + wh + ch;

    alg_popup_desc desc{};
    desc.struct_size = sizeof(desc);
    desc.owner = self;
    desc.x = body.x;
    desc.y = y;
    desc.w = pw;
    desc.h = h;
    desc.close_on_outside = 1;
    alg_widget panel = algui_popup_open(&desc);
    if (panel == 0) return;
    s.popup = panel;
    // 弹层中的子控件用窗口坐标定位。
    const float pad = style_num(panel, ALGUI_STYLE_POPUP_PAD, 1.0f);
    const alg_rect cal_rect{desc.x + pad, desc.y + pad, pw - pad * 2.0f, h - pad * 2.0f};
    s.cal = alg_widget_create_ex(panel, ALGUI_CLASS_CALENDAR, &cal_rect);
    if (s.cal == 0) {
        algui_popup_close(panel);
        s.popup = 0;
        return;
    }
    if (show_lunar) algui_calendar_set_show_lunar(s.cal, 1);
    if (s.has_date) algui_calendar_set_date(s.cal, s.year, s.month, s.day);
    algui_calendar_on_change(s.cal, &date_box_cal_change, alg_widget_to_user(self));
    algui_calendar_on_pick(s.cal, &date_box_cal_pick, alg_widget_to_user(self));
    algui_layout_apply(panel);
    alg_widget_set_focus(s.cal);       // 方向键直接能用
}

int32_t ALG_CALL date_box_proc(alg_widget self, int32_t event,
                               const alg_widget_event_info* info, void* /*user*/) {
    auto raw = alg_widget_user_data(self);
    if (raw == nullptr) return 0;
    if (event == ALG_WE_INIT) {
        auto* fresh = new (raw) DateBoxState();
        fresh->magic = kDateBoxMagic;
        return 1;
    }
    auto* s = static_cast<DateBoxState*>(raw);
    if (event == ALG_WE_DESTROY) {
        if (s->magic == kDateBoxMagic) {
            s->popup = 0;        // 弹层自己会随宿主窗口拆掉，这里只清句柄
            s->cal = 0;
            s->~DateBoxState();
        }
        return 0;
    }
    if (s->magic != kDateBoxMagic) return 0;

    switch (event) {
        case ALG_WE_PAINT: {
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;
            const alg_rect body = alg_widget_get_bounds(self);
            const int32_t slot = edit_slot(self);
            const float radius = style_num(self, ALG_STYLE_BORDER_RADIUS, 8.0f);
            const alg_color bg = alg_widget_style_color(self, ALG_STYLE_BACKGROUND,
                                                        alg_color{255, 255, 255, 255}, slot);
            const alg_color border = alg_widget_style_color(self, ALG_STYLE_BORDER_COLOR,
                                                            alg_color{200, 206, 216, 255}, slot);
            const alg_color fg = alg_widget_style_color(self, ALG_STYLE_TEXT_COLOR,
                                                        alg_color{34, 38, 44, 255}, slot);
            const float bw = style_num(self, ALG_STYLE_BORDER_WIDTH, 1.0f);
            if (bg.a > 0) alg_canvas_fill_round_rect(canvas, &body, radius, bg);
            if (border.a > 0 && bw > 0.0f) {
                alg_canvas_stroke_round_rect(canvas, &body, radius, border, bw);
            }
            const bool open = date_box_live_cal(*s) != 0;
            const float arrow_w = 22.0f;
            alg_rect tr{body.x + 10.0f, body.y, body.w - 10.0f - arrow_w, body.h};
            const std::string text = date_box_render(*s);
            if (!text.empty() && tr.w > 0.0f) {
                alg_canvas_draw_text(canvas, self, text.c_str(), &tr, fg, ALG_ALIGN_LEFT,
                                     ALG_VALIGN_MIDDLE);
            } else if (tr.w > 0.0f) {
                const alg_color dim = alg_widget_style_color(self, ALGUI_STYLE_CAL_DIM, kCalDim,
                                                             ALG_STYLE_ANY_STATE);
                alg_canvas_draw_text(canvas, self, "未设置", &tr, dim, ALG_ALIGN_LEFT,
                                     ALG_VALIGN_MIDDLE);
            }
            const alg_color arrow = alg_widget_style_color(self, ALGUI_STYLE_DATE_ARROW, fg,
                                                           open ? ALG_STATE_HOVER
                                                                : ALG_STYLE_ANY_STATE);
            const alg_rect ab{body.x + body.w - arrow_w, body.y, arrow_w - 6.0f, body.h};
            cal_draw_triangle(canvas, ab, arrow, 0);
            return 1;
        }

        case ALG_WE_ACTIVATE: {
            // 点/回车/空格 = 开↔关弹层（与下拉框同一套手感）
            if (date_box_live_cal(*s) != 0) {
                date_box_close(*s);
            } else {
                date_box_open(self, *s);
            }
            alg_widget_invalidate(self);
            return 1;
        }

        case ALG_WE_POINTER_LEAVE:
            alg_widget_invalidate(self);
            return 0;

        case ALG_WE_KEY_DOWN: {
            // 左右键按天移动，上下键按周移动，Home 和 End 按月移动。
            if (info->key == ALG_KEY_ESCAPE) {
                if (date_box_live_cal(*s) != 0) {
                    date_box_close(*s);
                    alg_widget_invalidate(self);
                    return 1;
                }
                return 0;
            }
            if (!s->has_date) {
                int32_t y = 1970, m = 1, d = 1;
                date_today(y, m, d);
                date_box_set_value(self, *s, y, m, d, /*fire=*/false);
            }
            int32_t step_days = 0, step_months = 0;
            switch (info->key) {
                case ALG_KEY_LEFT:  step_days = -1; break;
                case ALG_KEY_RIGHT: step_days = 1; break;
                case ALG_KEY_UP:    step_days = -7; break;
                case ALG_KEY_DOWN:  step_days = 7; break;
                case ALG_KEY_HOME:  step_months = -1; break;
                case ALG_KEY_END:   step_months = 1; break;
                default: return 0;
            }
            int32_t y = 0, m = 0, d = 0;
            if (step_months != 0) {
                date_add_months(s->year, s->month, s->day, step_months, y, m, d);
            } else {
                date_add_days(s->year, s->month, s->day, step_days, y, m, d);
            }
            date_box_set_value(self, *s, y, m, d, /*fire=*/true);
            // 弹层开着时，步进要跟着走（不然键盘改的值与弹层里显示的对不上）
            if (alg_widget cal = date_box_live_cal(*s)) {
                algui_calendar_set_date(cal, s->year, s->month, s->day);
            }
            return 1;
        }

        default:
            return 0;
    }
}

CalendarState* calendar_of(alg_widget widget) {
    return static_cast<CalendarState*>(state_of(widget, kCalMagic));
}

DateBoxState* date_box_of(alg_widget widget) {
    return static_cast<DateBoxState*>(state_of(widget, kDateBoxMagic));
}

// 农历月历和农历日期框复用底层过程，初始化时默认启用农历与干支格式。
int32_t ALG_CALL lunar_calendar_proc(alg_widget self, int32_t event,
                                     const alg_widget_event_info* info, void* user) {
    const int32_t r = calendar_proc(self, event, info, user);
    if (event == ALG_WE_INIT) {
        if (auto* s = calendar_of(self)) {
            s->show_lunar = 1;
            if (!s->has_date) {
                date_today(s->year, s->month, s->day);
                s->has_date = 1;
                s->view_year = s->year;
                s->view_month = s->month;
            }
        }
    }
    return r;
}

int32_t ALG_CALL lunar_date_box_proc(alg_widget self, int32_t event,
                                     const alg_widget_event_info* info, void* user) {
    const int32_t r = date_box_proc(self, event, info, user);
    if (event == ALG_WE_INIT) {
        if (auto* s = date_box_of(self)) {
            s->show_lunar = 1;
            s->format = ALGUI_DATE_FMT_CN_LUNAR;
            s->format_text = "%Y年(%S)%M%D %y-%m-%d";
            if (!s->has_date) {
                date_today(s->year, s->month, s->day);
                s->has_date = 1;
            }
        }
    }
    return r;
}

bool register_calendar_class(alg_engine engine, const char* name, uint32_t user_data_size,
                             alg_widget_proc proc) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = name;
    cls.user_data_size = user_data_size;
    cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE;
    cls.cursor = ALG_CURSOR_HAND;
    cls.proc = proc;
    cls.user = nullptr;
    return algui_register_scroll_host(engine, &cls, nullptr) != 0;
}

} // namespace

extern "C" {

int32_t ALG_CALL algui_date_is_leap(int32_t year) {
    return (year >= 1 && year <= 9999 && date_leap(year)) ? 1 : 0;
}

int32_t ALG_CALL algui_date_days_in_month(int32_t year, int32_t month) {
    return date_days_in_month(year, month);
}

int32_t ALG_CALL algui_date_weekday(int32_t year, int32_t month, int32_t day) {
    return date_weekday(year, month, day);
}

int32_t ALG_CALL algui_date_today(int32_t* year, int32_t* month, int32_t* day) {
    int32_t y = 0, m = 0, d = 0;
    date_today(y, m, d);
    if (year != nullptr) *year = y;
    if (month != nullptr) *month = m;
    if (day != nullptr) *day = d;
    return 1;
}

int32_t ALG_CALL algui_date_to_lunar(int32_t year, int32_t month, int32_t day, alg_lunar_date* out) {
    if (out == nullptr) return 0;
    return date_to_lunar_impl(year, month, day, *out) ? 1 : 0;
}

int32_t ALG_CALL algui_lunar_to_date(int32_t lunar_year, int32_t lunar_month,
                                     int32_t lunar_day, int32_t is_leap,
                                     int32_t* out_year, int32_t* out_month,
                                     int32_t* out_day) {
    int32_t y = 0, m = 0, d = 0;
    if (!lunar_to_date_impl(lunar_year, lunar_month, lunar_day, is_leap != 0, y, m, d)) return 0;
    if (out_year != nullptr) *out_year = y;
    if (out_month != nullptr) *out_month = m;
    if (out_day != nullptr) *out_day = d;
    return 1;
}

int32_t ALG_CALL algui_lunar_leap_month(int32_t lunar_year) {
    return lunar_leap_month(lunar_year);
}

int32_t ALG_CALL algui_lunar_month_days(int32_t lunar_year, int32_t lunar_month, int32_t is_leap) {
    if (lunar_year < 1900 || lunar_year > 2100 || lunar_month < 1 || lunar_month > 12) return 0;
    if (is_leap != 0) {
        return lunar_leap_month(lunar_year) == lunar_month ? lunar_leap_days(lunar_year) : 0;
    }
    return lunar_month_days(lunar_year, lunar_month);
}

int32_t ALG_CALL algui_lunar_year_days(int32_t lunar_year) {
    if (lunar_year < 1900 || lunar_year > 2100) return 0;
    return lunar_year_days(lunar_year);
}

int32_t ALG_CALL algui_date_format_lunar(int32_t year, int32_t month, int32_t day,
                                         const char* fmt_utf8, char* buf, int32_t cap) {
    if (!date_valid(year, month, day)) return 0;
    const std::string s = format_lunar_date_impl(year, month, day, fmt_utf8);
    return copy_truncated_text(s, buf, cap);
}

int32_t ALG_CALL algui_date_add_days(int32_t year, int32_t month, int32_t day, int32_t n,
                                     int32_t* out_year, int32_t* out_month, int32_t* out_day) {
    if (!date_valid(year, month, day)) return 0;
    int32_t y = 0, m = 0, d = 0;
    date_add_days(year, month, day, n, y, m, d);
    if (out_year != nullptr) *out_year = y;
    if (out_month != nullptr) *out_month = m;
    if (out_day != nullptr) *out_day = d;
    return 1;
}

int32_t ALG_CALL algui_date_add_months(int32_t year, int32_t month, int32_t day, int32_t n,
                                       int32_t* out_year, int32_t* out_month, int32_t* out_day) {
    if (!date_valid(year, month, day)) return 0;
    int32_t y = 0, m = 0, d = 0;
    date_add_months(year, month, day, n, y, m, d);
    if (out_year != nullptr) *out_year = y;
    if (out_month != nullptr) *out_month = m;
    if (out_day != nullptr) *out_day = d;
    return 1;
}

void ALG_CALL algui_calendar_set_date(alg_widget widget, int32_t year, int32_t month, int32_t day) {
    auto* s = calendar_of(widget);
    if (s == nullptr) return;
    if (date_days_in_month(year, month) <= 0) return;
    cal_set_view(widget, *s, year, month);     // 选中值改了，视图跟着走（不然选中项看不见）
    cal_select(widget, *s, year, month, day, /*fire_pick=*/false);
}

int32_t ALG_CALL algui_calendar_date(alg_widget widget, int32_t* year, int32_t* month,
                                     int32_t* day) {
    const auto* s = static_cast<const CalendarState*>(state_of(widget, kCalMagic));
    if (s == nullptr || !s->has_date) return 0;
    if (year != nullptr) *year = s->year;
    if (month != nullptr) *month = s->month;
    if (day != nullptr) *day = s->day;
    return 1;
}

void ALG_CALL algui_calendar_set_view(alg_widget widget, int32_t year, int32_t month) {
    auto* s = calendar_of(widget);
    if (s != nullptr) cal_set_view(widget, *s, year, month);
}

void ALG_CALL algui_calendar_view(alg_widget widget, int32_t* year, int32_t* month) {
    const auto* s = static_cast<const CalendarState*>(state_of(widget, kCalMagic));
    if (s == nullptr) return;
    if (year != nullptr) *year = s->view_year;
    if (month != nullptr) *month = s->view_month;
}

void ALG_CALL algui_calendar_goto_today(alg_widget widget) {
    auto* s = calendar_of(widget);
    if (s != nullptr) cal_today(widget, *s, /*pick=*/false);
}

void ALG_CALL algui_calendar_set_cursor(alg_widget widget, int32_t year, int32_t month,
                                        int32_t day) {
    algui_calendar_set_date(widget, year, month, day);   // 光标即当前选中日期。
}

int32_t ALG_CALL algui_calendar_cell_rect(alg_widget widget, int32_t year, int32_t month,
                                          int32_t day, alg_rect* out_rect) {
    auto* s = calendar_of(widget);
    if (s == nullptr || out_rect == nullptr) return 0;
    const CalGrid g = cal_layout(widget, *s);
    for (int32_t i = 0; i < 42; ++i) {
        int32_t cy = 1970, cm = 1, cd = 1;
        cal_cell_date(*s, g, i, cy, cm, cd);
        if (cy == year && cm == month && cd == day) {
            *out_rect = g.cells[i];
            return 1;
        }
    }
    return 0;
}

void ALG_CALL algui_calendar_on_change(alg_widget widget, algui_calendar_change_fn fn,
                                       void* user) {
    auto* s = calendar_of(widget);
    if (s == nullptr) return;
    s->on_change = fn;
    s->change_user = user;
}

void ALG_CALL algui_calendar_on_pick(alg_widget widget, algui_calendar_pick_fn fn, void* user) {
    auto* s = calendar_of(widget);
    if (s == nullptr) return;
    s->on_pick = fn;
    s->pick_user = user;
}

void ALG_CALL algui_calendar_set_show_lunar(alg_widget widget, int32_t show) {
    auto* s = calendar_of(widget);
    if (s == nullptr) return;
    const int32_t v = show != 0 ? 1 : 0;
    if (s->show_lunar != v) {
        s->show_lunar = v;
        alg_widget_invalidate(widget);
    }
}

int32_t ALG_CALL algui_calendar_show_lunar(alg_widget widget) {
    const auto* s = static_cast<const CalendarState*>(state_of(widget, kCalMagic));
    return s != nullptr ? s->show_lunar : 0;
}

void ALG_CALL algui_calendar_set_format_text(alg_widget widget, const char* fmt_utf8) {
    auto* s = calendar_of(widget);
    if (s == nullptr) return;
    s->format_text = fmt_utf8 ? fmt_utf8 : "";
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_calendar_format_text(alg_widget widget, char* buf, int32_t cap) {
    const auto* s = static_cast<const CalendarState*>(state_of(widget, kCalMagic));
    if (s == nullptr) return 0;
    return copy_truncated_text(s->format_text, buf, cap);
}

void ALG_CALL algui_date_box_set_date(alg_widget widget, int32_t year, int32_t month,
                                      int32_t day) {
    auto* s = date_box_of(widget);
    if (s == nullptr) return;
    date_box_set_value(widget, *s, year, month, day, /*fire=*/false);   // 程序化设置不发回调
    if (alg_widget cal = date_box_live_cal(*s)) {
        algui_calendar_set_date(cal, s->year, s->month, s->day);
    }
}

int32_t ALG_CALL algui_date_box_date(alg_widget widget, int32_t* year, int32_t* month,
                                     int32_t* day) {
    const auto* s = static_cast<const DateBoxState*>(state_of(widget, kDateBoxMagic));
    if (s == nullptr || !s->has_date) return 0;
    if (year != nullptr) *year = s->year;
    if (month != nullptr) *month = s->month;
    if (day != nullptr) *day = s->day;
    return 1;
}

void ALG_CALL algui_date_box_set_format(alg_widget widget, int32_t format) {
    auto* s = date_box_of(widget);
    if (s == nullptr) return;
    if (format < ALGUI_DATE_FMT_ISO || format > ALGUI_DATE_FMT_CN_LUNAR) return;
    s->format = format;
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_date_box_format(alg_widget widget) {
    const auto* s = static_cast<const DateBoxState*>(state_of(widget, kDateBoxMagic));
    return s != nullptr ? s->format : ALGUI_DATE_FMT_ISO;
}

void ALG_CALL algui_date_box_set_show_lunar(alg_widget widget, int32_t show) {
    auto* s = date_box_of(widget);
    if (s == nullptr) return;
    s->show_lunar = show != 0 ? 1 : 0;
    if (alg_widget cal = date_box_live_cal(*s)) {
        algui_calendar_set_show_lunar(cal, s->show_lunar);
    }
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_date_box_show_lunar(alg_widget widget) {
    const auto* s = static_cast<const DateBoxState*>(state_of(widget, kDateBoxMagic));
    return s != nullptr ? s->show_lunar : 0;
}

void ALG_CALL algui_date_box_set_format_text(alg_widget widget, const char* fmt_utf8) {
    auto* s = date_box_of(widget);
    if (s == nullptr) return;
    s->format_text = fmt_utf8 ? fmt_utf8 : "";
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_date_box_format_text(alg_widget widget, char* buf, int32_t cap) {
    const auto* s = static_cast<const DateBoxState*>(state_of(widget, kDateBoxMagic));
    if (s == nullptr) return 0;
    return copy_truncated_text(s->format_text, buf, cap);
}

int32_t ALG_CALL algui_date_box_text(alg_widget widget, char* buf, int32_t cap) {
    const auto* s = static_cast<const DateBoxState*>(state_of(widget, kDateBoxMagic));
    if (s == nullptr) return 0;
    const std::string text = date_box_render(*s);
    const int32_t n = static_cast<int32_t>(text.size());
    if (buf != nullptr && cap > n) {
        std::memcpy(buf, text.data(), static_cast<size_t>(n));
        buf[n] = '\0';
    }
    return n;
}

int32_t ALG_CALL algui_date_box_is_open(alg_widget widget) {
    auto* s = date_box_of(widget);
    return (s != 0 && date_box_live_cal(*s) != 0) ? 1 : 0;
}

void ALG_CALL algui_date_box_set_open(alg_widget widget, int32_t open) {
    auto* s = date_box_of(widget);
    if (s == nullptr) return;
    if (open != 0) date_box_open(widget, *s);
    else date_box_close(*s);
    alg_widget_invalidate(widget);
}

alg_widget ALG_CALL algui_date_box_popup(alg_widget widget) {
    auto* s = date_box_of(widget);
    if (s == 0) return 0;
    return date_box_live_cal(*s);
}

void ALG_CALL algui_date_box_on_change(alg_widget widget, algui_date_box_change_fn fn,
                                       void* user) {
    auto* s = date_box_of(widget);
    if (s == nullptr) return;
    s->on_change = fn;
    s->change_user = user;
}

} // extern "C"

int32_t algui_calendar_ctl_register_self(alg_engine engine) {
    int32_t registered = 0;
    if (register_calendar_class(engine, ALGUI_CLASS_CALENDAR,
                                static_cast<uint32_t>(sizeof(CalendarState)), &calendar_proc)) {
        ++registered;
    }
    if (register_calendar_class(engine, ALGUI_CLASS_DATE_BOX,
                                static_cast<uint32_t>(sizeof(DateBoxState)), &date_box_proc)) {
        ++registered;
    }
    if (register_calendar_class(engine, ALGUI_CLASS_LUNAR_CALENDAR,
                                static_cast<uint32_t>(sizeof(CalendarState)), &lunar_calendar_proc)) {
        ++registered;
    }
    if (register_calendar_class(engine, ALGUI_CLASS_LUNAR_DATE_BOX,
                                static_cast<uint32_t>(sizeof(DateBoxState)), &lunar_date_box_proc)) {
        ++registered;
    }
    return registered;
}
