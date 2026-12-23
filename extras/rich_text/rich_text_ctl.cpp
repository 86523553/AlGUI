#include <algui/algui.h>
#include <algui/algui_extras.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <optional>
#include <string>
#include <unordered_map>

#include "../shared/abi_size.h"
#include "../shared/extras_util.h"
#include "rich_rtf.h"
#include "rich_text_ctl.h"
#include "rich_text_engine.h"
#include "rich_text_layout.h"
#include "../shared/utf8.h"
#ifdef _WIN32
#include "rich_win32.h"
#endif

namespace {

using algrich::RichDoc;
using algrich::RichFormat;
using algrich::RichFormatPatch;
using algrich::RichLayout;
using algrich::RichParaFormatPatch;

// 容量与默认值

// 单个文档的 UTF-8 字节上限。
constexpr int32_t kRichTextCap = 1 * 1024 * 1024;

// 撤销历史容量。
constexpr int32_t kRichUndoCap = 100;
constexpr uint32_t kRichMagic = 0x52545854u;   // 'RTXT'

constexpr alg_color kRichBg[ALG_STATE_COUNT] = {
    {255, 255, 255, 255}, {255, 255, 255, 255}, {255, 255, 255, 255},
    {255, 255, 255, 255}, {246, 247, 249, 255}, {255, 255, 255, 255}};
constexpr alg_color kRichBorder[ALG_STATE_COUNT] = {
    {214, 219, 227, 255}, {214, 219, 227, 255}, {150, 170, 210, 255},
    {176, 184, 198, 255}, {224, 228, 235, 255}, {150, 170, 210, 255}};
constexpr alg_color kRichFg[ALG_STATE_COUNT] = {
    {23, 26, 33, 255}, {23, 26, 33, 255}, {23, 26, 33, 255},
    {23, 26, 33, 255}, {150, 158, 172, 255}, {23, 26, 33, 255}};
constexpr alg_color kRichSelBg{64, 112, 200, 90};
constexpr alg_color kRichSelBgBlur{200, 205, 214, 70};
constexpr alg_color kRichCaret{23, 26, 33, 255};

// 状态

enum class RichEditKind { Text, CharacterFormat, ParagraphFormat };

struct RichFmtSpan {
    int32_t start;
    int32_t end;
    RichFormat format;
};

struct RichParaSpan {
    int32_t start;
    algrich::RichParaFormat format;
};

struct RichUndoEntry {
    RichEditKind kind;
    int32_t at;
    int32_t length;
    int32_t anchor;
    int32_t caret;
    std::string text{};
    std::vector<RichFmtSpan> char_formats{};
    std::vector<RichParaSpan> para_formats{};
    std::vector<algrich::RichImageRun> images{};
};

struct RichCachedImage {
    RichCachedImage(alg_engine engine, std::shared_ptr<const algrich::RichImage> source)
        : image(std::move(source)), handle(alg_image_load_memory(engine, image->bytes.data(),
                                                                image->bytes.size())) {}
    ~RichCachedImage() { if (handle) alg_image_destroy(handle); }
    RichCachedImage(const RichCachedImage&) = delete;
    RichCachedImage& operator=(const RichCachedImage&) = delete;

    std::shared_ptr<const algrich::RichImage> image;
    alg_image handle;
};

using RichImageCache = std::unordered_map<const algrich::RichImage*, RichCachedImage>;

struct RichTextState {
    uint32_t magic = 0;            ///< 必须第一个字段

    RichDoc    doc{};              ///< 文档模型
    RichLayout layout{};
    RichImageCache images;
    algui::extras::Viewport viewport{};
    bool reveal_caret = true;           ///< 显示几何

    // 选择状态。
    int32_t caret = 0;
    int32_t anchor = 0;
    std::optional<RichFormat> insertion_format;
    int32_t insertion_pos = 0;
    bool group_typing = false;
    // 插入符在软折行边界处的归属。
    int32_t caret_affinity = 0;
    // 垂直移动时保留目标列。
    float   goal_x = -1.0f;
    int32_t goal_caret = -1;

    int32_t focused = 0;
    int32_t dragging = 0;
    float caret_phase_ms = 0.0f;

    // 输入法组字状态。
    std::string ime_preedit{};
    /// 组字串内的光标字节偏移。
    int32_t ime_caret = 0;
    int32_t ime_flags = 0;

    // 内核文本对齐（"单一真相源"的判据）
    uint64_t    seen_revision = ~0ull;
    std::string seen_text{};

    // 基础排版（逐 run 画字时要临时改字体，画完恢复）
    uint32_t base_style_rev = ~0u;
    float    base_size = 0.0f;
    int32_t  base_weight = 400;
    int32_t  base_italic = 0;
    std::string base_family{};

    // 撤销（动态栈：避免每个 RichText 静态占用 ~2.46 MB + 12800 个 std::string）
    std::vector<RichUndoEntry> undo;
    std::vector<RichUndoEntry> redo;

    int32_t readonly = 0;
};
static_assert(sizeof(RichTextState) < 2048, "RichTextState must not embed multi-MB static buffers");

RichTextState* rich_state(alg_widget widget) {
    auto* raw = static_cast<RichTextState*>(alg_widget_user_data(widget));
    if (raw == nullptr || raw->magic != kRichMagic) return nullptr;
    return raw;
}

alg_rect rich_inner_rect(alg_widget widget) {
    const alg_rect body = alg_widget_get_bounds(widget);
    const float px = style_num(widget, ALG_STYLE_PADDING_X, 10.0f);
    const float py = style_num(widget, ALG_STYLE_PADDING_Y, 6.0f);
    return alg_rect{px, py, std::max(1.0f, body.w - px * 2.0f),
                    std::max(1.0f, body.h - py * 2.0f)};
}

// 仅识别显式协议或 www. 前缀，忽略裸域名。
// 去掉链接末尾属于句子的标点和括号，命中范围包含端点。

bool rich_url_starts_at(std::string_view t, size_t i, size_t* len) {
    auto eq_ci = [&](size_t at, const char* lit) {
        const size_t n = std::strlen(lit);
        if (at + n > t.size()) return false;
        for (size_t k = 0; k < n; ++k) {
            char a = t[at + k];
            char b = lit[k];
            if (a >= 'A' && a <= 'Z') a = static_cast<char>(a - 'A' + 'a');
            if (b >= 'A' && b <= 'Z') b = static_cast<char>(b - 'A' + 'a');
            if (a != b) return false;
        }
        return true;
    };
    static const char* kPrefixes[] = {"http://", "https://", "ftp://", "file://",
                                      "mailto:", "www."};
    for (const char* p : kPrefixes) {
        const size_t n = std::strlen(p);
        if (!eq_ci(i, p)) continue;
        // 前缀后面必须有东西（"http://" 单独一个不算 URL）
        if (i + n >= t.size()) continue;
        // 前缀出现在单词内部时不识别为链接。
        if (i > 0) {
            const unsigned char prev = static_cast<unsigned char>(t[i - 1]);
            const bool word_char = (prev >= 'a' && prev <= 'z') || (prev >= 'A' && prev <= 'Z') ||
                                   (prev >= '0' && prev <= '9') || prev == '_';
            if (word_char) continue;
        }
        // 扫到"不可能在 URL 里"的字符为止
        size_t j = i;
        while (j < t.size()) {
            const unsigned char ch = static_cast<unsigned char>(t[j]);
            if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r') break;
            if (ch == '<' || ch == '>' || ch == '"') break;
            if (ch >= 0x80) break;                 // CJK / 全角标点（UTF-8 首字节 >= 0x80）
            ++j;
        }
        // 尾部修剪
        static const char* kTrail = ".,;:!?)]}>'\"";
        while (j > i && std::strchr(kTrail, t[j - 1]) != nullptr) --j;
        // 修剪之后前缀后面还得有东西（"www." 被修完就没了）
        if (j <= i + n) continue;
        *len = j - i;
        return true;
    }
    return false;
}

/// 找 pos 所在的 URL。命中返回 true 并写回 [start, end)。
bool rich_url_at(std::string_view t, int32_t pos, int32_t* start, int32_t* end) {
    size_t i = 0;
    while (i < t.size()) {
        size_t len = 0;
        if (rich_url_starts_at(t, i, &len)) {
            const int32_t s = static_cast<int32_t>(i);
            const int32_t e = static_cast<int32_t>(i + len);
            // 包含链接端点。
            if (pos >= s && pos <= e) {
                if (start != nullptr) *start = s;
                if (end != nullptr) *end = e;
                return true;
            }
            i += len;
            continue;
        }
        // 往前跳过一个字符簇（URL 只含 ASCII 前缀，但正文里有 CJK）
        const size_t n = cluster_next(t, i);
        i = n > i ? n : i + 1;
    }
    return false;
}

// 与"内核文本 = 纯文本唯一真相源"对齐

void rich_clear_preedit(RichTextState* state) {
    state->ime_preedit.clear();
    state->ime_caret = 0;
    state->ime_flags = 0;
}

void rich_reset_document(RichTextState* state, std::string_view text, bool reset_format) {
    state->doc.assign(text, reset_format);
    rich_clear_preedit(state);
    state->viewport.y = 0.0f;
    state->reveal_caret = true;
    state->caret = state->anchor = 0;
    state->insertion_format.reset();
    state->group_typing = false;
    state->caret_affinity = 0;
    state->goal_caret = -1;
    state->goal_x = -1.0f;
    state->undo.clear();
    state->redo.clear();
    state->layout.invalidate();
}

bool rich_settle(alg_widget widget, RichTextState* state) {
    const uint64_t rev = alg_widget_text_revision(widget);
    if (rev == state->seen_revision) return false;
    const char* incoming = alg_widget_get_text(widget);
    const std::string_view sv =
        incoming != nullptr ? std::string_view(incoming) : std::string_view{};
    if (sv.size() == state->seen_text.size() &&
        std::memcmp(sv.data(), state->seen_text.data(), sv.size()) == 0) {
        // 内容与上次同步时一致。
        state->seen_revision = rev;
        return false;
    }
    rich_reset_document(state, sv, false);
    state->seen_text = sv;
    state->seen_revision = rev;
    return true;
}

void rich_publish(alg_widget widget, RichTextState* state) {
    alg_widget_set_text(widget, state->doc.text().c_str());
    state->seen_text = state->doc.text();
    state->seen_revision = alg_widget_text_revision(widget);
    state->layout.invalidate();
    alg_widget_invalidate(widget);
}

void rich_capture_base_font(alg_widget widget, RichTextState* state) {
    const uint32_t rev = alg_widget_style_revision(widget);
    if (rev == state->base_style_rev) return;
    state->base_style_rev = rev;
    state->base_size = style_num(widget, ALG_STYLE_FONT_SIZE, 15.0f);
    state->base_weight =
        static_cast<int32_t>(style_num(widget, ALG_STYLE_FONT_WEIGHT, 400.0f) + 0.5f);
    state->base_italic = style_on(widget, ALG_STYLE_FONT_ITALIC, false) ? 1 : 0;
    const char* fam =
        alg_widget_style_string(widget, ALG_STYLE_FONT_FAMILY, "", ALG_STYLE_ANY_STATE);
    state->base_family = (fam != nullptr && fam[0] != '\0') ? std::string(fam) : std::string();
}

void rich_apply_format(alg_widget widget, RichTextState* state, const RichFormat& f) {
    const float size = (f.font_size == static_cast<float>(algrich::kFormatInherit))
                           ? state->base_size
                           : f.font_size;
    const char* family = f.font_family.empty() ? state->base_family.c_str() : f.font_family.c_str();
    algui_rich_text_set_run_font(widget, size > 0.0f ? size : state->base_size,
                                algrich::RichFormat::eff_flag(f.bold) ? 700 : state->base_weight,
                                algrich::RichFormat::eff_flag(f.italic) || state->base_italic != 0,
                                family);
}

void rich_restore_base_font(alg_widget widget, RichTextState* state) {
    algui_rich_text_set_run_font(widget, state->base_size, state->base_weight,
                                state->base_italic != 0, state->base_family.c_str());
    state->base_style_rev = alg_widget_style_revision(widget);
}

alg_color rich_effective_fg(alg_widget widget, const RichFormat& f, int32_t slot) {
    if (f.fg.a != 0) return f.fg;
    return alg_widget_style_color(widget, ALG_STYLE_TEXT_COLOR, kRichFg[slot], slot);
}

void rich_ensure_layout(alg_widget widget, RichTextState* state) {
    if (state->base_style_rev != alg_widget_style_revision(widget)) {
        rich_capture_base_font(widget, state);
        state->layout.invalidate();
    }
    const alg_rect inner = rich_inner_rect(widget);
    const float avail = inner.w > 0.0f ? inner.w : 1.0f;
    const bool wrap = true;      // 富文本框默认折行。
    if (state->layout.valid() && state->layout.key_revision == state->doc.revision &&
        state->layout.key_width == avail && state->layout.key_wrap == wrap) {
        return;
    }
    // 测量前启用与实际绘制相同的折行选项。
    alg_widget_set_text_wrap(widget, 1);

    alg_window win = alg_widget_window(widget);
    if (win == 0) {
        state->layout.invalidate();
        return;
    }
    std::unordered_map<std::string_view, alg_size> short_measurements;
    auto measure = [win, widget, &short_measurements](std::string_view text, float max_width,
                                                     float* w, float* h) {
        alg_size size{};
        if (text.size() <= 24) {
            const auto cached = short_measurements.find(text);
            if (cached != short_measurements.end()) size = cached->second;
            else {
                size = alg_window_measure_text(win, widget, std::string(text).c_str(), max_width);
                short_measurements.emplace(text, size);
            }
        } else {
            size = alg_window_measure_text(win, widget, std::string(text).c_str(), max_width);
        }
        if (w != nullptr) *w = size.w;
        if (h != nullptr) *h = size.h;
    };
    auto line_height = [win, widget]() -> float {
        // 使用汉字测量行高。
        const alg_rect inner2 = rich_inner_rect(widget);
        const float avail2 = inner2.w > 0.0f ? inner2.w : 1.0f;
        const alg_size lh = alg_window_measure_text(win, widget, "\xE6\xB1\x89", avail2);
        if (lh.h > 0.0f) return lh.h;
        return style_num(widget, ALG_STYLE_FONT_SIZE, 15.0f) * 1.4f;
    };
    // 以文本引擎返回的行数决定是否折行。
    auto measure_lines = [win, widget](std::string_view text, float max_width, int32_t* lines,
                                       float* widest) -> bool {
        const std::string buf(text);
        return alg_window_measure_text_lines(win, widget, buf.c_str(), max_width, lines,
                                             widest) == 1;
    };
    // 先应用当前文本段的字体和字号，再测量宽度。
    int32_t measured_format = -1;
    auto prepare = [widget, state, &short_measurements, &measured_format](
                       std::string_view, size_t byte_at) {
        const int32_t format = state->doc.format_index_at(static_cast<int32_t>(byte_at));
        if (format == measured_format) return;
        measured_format = format;
        short_measurements.clear();
        rich_apply_format(widget, state, state->doc.formats()[static_cast<size_t>(format)]);
    };
    std::vector<algrich::RichInlineSize> inline_sizes;
    if (!state->images.empty() || !state->doc.images().empty()) {
        RichImageCache current;
        const alg_engine engine = alg_widget_engine(widget);
        for (const auto& run : state->doc.images()) {
            auto image = state->images.extract(run.image.get());
            if (!image.empty()) current.insert(std::move(image));
            else current.try_emplace(run.image.get(), engine, run.image);
            const float scale = std::min(1.0f, avail / run.image->width);
            inline_sizes.push_back({run.start, run.image->width * scale, run.image->height * scale});
        }
        state->images.swap(current);
    }
    state->layout.rebuild(state->doc.text(), avail, wrap, measure, line_height, measure_lines,
                          prepare, inline_sizes);
    // 量完必须恢复基础排版（绘制路径自己也会按 run 换，但别把状态留脏）
    rich_restore_base_font(widget, state);
    state->layout.key_revision = state->doc.revision;
    state->layout.key_width = avail;
    state->layout.key_wrap = wrap;
}

// 选择

int32_t rich_sel_min(const RichTextState* s) { return s->caret < s->anchor ? s->caret : s->anchor; }
int32_t rich_sel_max(const RichTextState* s) { return s->caret > s->anchor ? s->caret : s->anchor; }
bool rich_has_sel(const RichTextState* s) { return s->caret != s->anchor; }

int32_t rich_clamp(const RichTextState* s, int32_t pos) {
    if (pos <= 0) return 0;
    const int32_t n = s->doc.size();
    if (pos >= n) return n;
    return static_cast<int32_t>(clamp_caret(s->doc.text(), static_cast<size_t>(pos)));
}

void rich_move_selection(RichTextState* s, int32_t anchor, int32_t caret) {
    anchor = rich_clamp(s, anchor);
    caret = rich_clamp(s, caret);
    if (s->anchor != anchor || s->caret != caret) {
        s->insertion_format.reset();
        s->group_typing = false;
    }
    s->anchor = anchor;
    s->caret = caret;
    s->reveal_caret = true;
}

void rich_set_selection(RichTextState* s, int32_t cp_min, int32_t cp_most) {
    rich_move_selection(s, cp_min, cp_most);
    s->caret_affinity = 0;
    s->goal_caret = -1;
    s->goal_x = -1.0f;
}

const RichFormat& rich_insertion_format(const RichTextState* s, int32_t pos) {
    if (s->insertion_format && s->insertion_pos == pos) return *s->insertion_format;
    return s->doc.format_at(pos > 0 ? pos - 1 : 0);
}

/// 某一行因为段落对齐要加的 x 偏移（相对内容区左边界）
float rich_line_align_dx(const RichTextState* state, int32_t line_index, float avail_w) {
    const algrich::RichLine& ln = state->layout.line(line_index);
    const algrich::RichParaFormat& pf = state->doc.para_format_at(ln.start);
    const float slack = avail_w - ln.width;
    if (slack <= 0.0f) return 0.0f;              // 行比可用宽还宽（长词/窄控件）⇒ 不加
    switch (pf.align) {
        case algrich::RichAlign::Center: return slack * 0.5f;
        case algrich::RichAlign::Right:  return slack;
        default:                          return 0.0f;   // Left 与 Justify（见上）
    }
}

float rich_line_x(const RichTextState* state, const algrich::RichLine& line, int32_t pos) {
    return pos >= line.end ? line.width : state->layout.x_at(pos);
}

struct RichPreeditGeometry {
    int32_t line = -1;
    float width = 0.0f;
    float caret_advance = 0.0f;
};

void rich_paint_text(alg_widget widget, RichTextState* state, alg_canvas* canvas,
                     const alg_rect& inner, alg_color sel_bg, const RichPreeditGeometry& preedit) {
    const std::string& text = state->doc.text();
    const float ox = inner.x;
    const float oy = inner.y - state->viewport.y;
    const int32_t first_line = state->layout.line_index_at_y(state->viewport.y);
    const int32_t last_line = state->layout.line_index_at_y(state->viewport.y + inner.h);
    const float avail_w = inner.w;      // 段落对齐算偏移要用它
    const int32_t slot = edit_slot(widget);
    const float line_h = state->layout.line_height();

    // 先绘制选中背景，再绘制文字。
    if (rich_has_sel(state)) {
        const int32_t smin = rich_sel_min(state);
        const int32_t smax = rich_sel_max(state);
        for (int32_t li = first_line; li <= last_line; ++li) {
            const algrich::RichLine& ln = state->layout.line(li);
            const int32_t a = smin > ln.start ? smin : ln.start;
            const int32_t b = smax < ln.end ? smax : ln.end;
            if (a >= b) continue;
            // 选中背景也需要叠加段落的对齐偏移。
            const float dx = rich_line_align_dx(state, li, avail_w);
            const float shift = li == preedit.line && a >= state->caret ? preedit.width : 0.0f;
            const float x0 = ox + dx + rich_line_x(state, ln, a) + shift;
            float x1 = ox + dx + rich_line_x(state, ln, b) + shift;
            if (x1 <= x0) x1 = x0 + line_h * 0.5f;   // 行尾选中：给个可见块
            const alg_rect r{x0, oy + ln.y, x1 - x0, ln.h};
            alg_canvas_fill_rect(canvas, &r, sel_bg);
        }
    }

    for (int32_t ri = 0; ri < state->doc.run_count(); ++ri) {
        int32_t rs = 0, re = 0;
        state->doc.run_range(ri, &rs, &re);
        if (rs >= re) continue;
        const RichFormat& f = state->doc.run_format(ri);
        const alg_color fg = rich_effective_fg(widget, f, slot);

        const int32_t begin = std::max(first_line, state->layout.line_index_at(rs));
        for (int32_t li = begin; li <= last_line; ++li) {
            const algrich::RichLine& ln = state->layout.line(li);
            if (ln.start >= re) break;
            const int32_t seg_start = std::max(rs, ln.start);
            const int32_t seg_end = std::min(re, ln.end);
            if (seg_start >= seg_end) continue;
            const float line_x = ox + rich_line_align_dx(state, li, avail_w);
            const float y = oy + ln.y + (ln.h - ln.text_h);
            const bool ul = RichFormat::eff_flag(f.underline) != 0;
            const bool so = RichFormat::eff_flag(f.strike) != 0;
            rich_apply_format(widget, state, f);
            const auto draw_text_span = [&](int32_t from, int32_t to, float offset) {
                if (from >= to) return;
                const std::string piece = text.substr(static_cast<size_t>(from),
                                                      static_cast<size_t>(to - from));
                const float x = line_x + rich_line_x(state, ln, from) + offset;
                const alg_rect box{x, y, 1.0e6f, ln.text_h};
                alg_canvas_draw_text(canvas, widget, piece.c_str(), &box, fg, ALG_ALIGN_LEFT, ALG_VALIGN_TOP);
                if (ul || so) {
                    const float width = rich_line_x(state, ln, to) - rich_line_x(state, ln, from);
                    if (ul) {
                        const alg_rect r{x, y + ln.text_h - 2.0f, width, 1.0f};
                        alg_canvas_fill_rect(canvas, &r, fg);
                    }
                    if (so) {
                        const alg_rect r{x, y + ln.text_h * 0.5f, width, 1.0f};
                        alg_canvas_fill_rect(canvas, &r, fg);
                    }
                }
            };
            const auto draw_span = [&](int32_t from, int32_t to, float offset) {
                const auto& images = state->doc.images();
                auto image = std::lower_bound(images.begin(), images.end(), from,
                    [](const algrich::RichImageRun& run, int32_t at) { return run.start < at; });
                for (; image != images.end() && image->start < to; ++image) {
                    draw_text_span(from, image->start, offset);
                    const auto& asset = *image->image;
                    const float scale = std::min(1.0f, std::max(1.0f, avail_w) / asset.width);
                    const float h = asset.height * scale;
                    const float x = line_x + rich_line_x(state, ln, image->start) + offset;
                    const alg_rect box{x, oy + ln.y + ln.h - h, asset.width * scale, h};
                    const auto cached = state->images.find(&asset);
                    if (cached != state->images.end() && cached->second.handle) {
                        alg_canvas_draw_image(canvas, cached->second.handle, &box, 255);
                    }
                    from = image->start + static_cast<int32_t>(algrich::kInlineObject.size());
                }
                draw_text_span(from, to, offset);
            };

            // Reserve space in the painted line for the uncommitted IME text.
            if (li == preedit.line) {
                const int32_t split = std::clamp(state->caret, seg_start, seg_end);
                draw_span(seg_start, split, 0.0f);
                draw_span(split, seg_end, preedit.width);
            } else {
                draw_span(seg_start, seg_end, 0.0f);
            }
        }
    }
    rich_restore_base_font(widget, state);
}

/// 光标所在行下标（含折行归属）。
int32_t rich_caret_line(const RichTextState* state) {
    int32_t li = state->layout.line_index_at(state->caret);
    if (state->caret_affinity != 0 && li > 0 && state->layout.line(li).start == state->caret &&
        state->layout.line(li - 1).end == state->caret) {
        li -= 1;
    }
    return li;
}

float rich_blink_ms(alg_widget widget) {
    return std::max(0.0f, style_num(widget, ALGUI_STYLE_CARET_BLINK, 500.0f));
}

void rich_reset_caret_blink(alg_widget widget, RichTextState* state) {
    state->caret_phase_ms = 0.0f;
    const float half = rich_blink_ms(widget);
    if (state->focused && half > 0.0f) {
        alg_widget_request_frame(widget, std::clamp(half, 16.0f, 80.0f));
    }
}

void rich_sync_viewport(alg_widget widget, RichTextState* state, const alg_rect& inner) {
    rich_ensure_layout(widget, state);
    auto& viewport = state->viewport;
    vp_style(widget, viewport);
    viewport.step = state->layout.line_height();
    viewport.set_view(inner.w, inner.h);
    viewport.set_content(inner.w, state->layout.height());
    if (state->reveal_caret && state->layout.valid()) {
        const auto& line = state->layout.line(rich_caret_line(state));
        if (line.y < viewport.y) viewport.y = line.y;
        else if (line.y + line.h > viewport.y + inner.h) viewport.y = line.y + line.h - inner.h;
        state->reveal_caret = false;
        rich_reset_caret_blink(widget, state);
    }
    viewport.clamp();
}

alg_rect rich_caret_geometry(const RichTextState* state, const alg_rect& inner) {
    const int32_t li = rich_caret_line(state);
    const auto& line = state->layout.line(li);
    const float dx = rich_line_align_dx(state, li, inner.w);
    return {inner.x + dx + rich_line_x(state, line, state->caret),
            inner.y + line.y - state->viewport.y, 1.5f, line.h};
}

void rich_paint_caret(alg_widget widget, RichTextState* state, alg_canvas* canvas,
                      const alg_rect& inner, float preedit_advance) {
    if (!state->focused || rich_has_sel(state) ||
        !alg_window_is_active(alg_widget_window(widget))) return;
    const float half = rich_blink_ms(widget);
    if (half > 0.0f && state->caret_phase_ms >= half) return;
    alg_rect caret = rich_caret_geometry(state, inner);
    caret.x += preedit_advance;
    const alg_color color = alg_widget_style_color(widget, ALGUI_STYLE_CARET_COLOR,
                                                  kRichCaret, edit_slot(widget));
    alg_canvas_fill_rect(canvas, &caret, color);
}

RichPreeditGeometry rich_measure_preedit(alg_widget widget, RichTextState* state) {
    if (state->ime_preedit.empty() || (state->ime_flags & ALG_IME_SYSTEM_DRAWN)) return {};
    const alg_window win = alg_widget_window(widget);
    if (!win) return {};

    rich_apply_format(widget, state, rich_insertion_format(state, state->caret));
    const float width =
        alg_window_measure_text(win, widget, state->ime_preedit.c_str(), 1.0e6f).w;
    const std::string prefix = state->ime_preedit.substr(0, static_cast<size_t>(state->ime_caret));
    const float advance = prefix.empty() ? 0.0f
                            : alg_window_measure_text(win, widget, prefix.c_str(), 1.0e6f).w;
    rich_restore_base_font(widget, state);
    return {rich_caret_line(state), width, advance};
}

void rich_paint_preedit(alg_widget widget, RichTextState* state, alg_canvas* canvas,
                        const alg_rect& inner, const RichPreeditGeometry& preedit) {
    if (preedit.width <= 0.0f) return;
    const alg_rect caret = rich_caret_geometry(state, inner);
    const RichFormat& format = rich_insertion_format(state, state->caret);
    const alg_color fg = rich_effective_fg(widget, format, edit_slot(widget));
    rich_apply_format(widget, state, format);

    const alg_rect box{caret.x, caret.y, 1.0e6f, caret.h};
    alg_canvas_draw_text(canvas, widget, state->ime_preedit.c_str(), &box, fg,
                         ALG_ALIGN_LEFT, ALG_VALIGN_TOP);
    const alg_rect underline{caret.x, caret.y + caret.h - 1.0f, preedit.width, 1.0f};
    alg_canvas_fill_rect(canvas, &underline, fg);
    rich_restore_base_font(widget, state);
}

int32_t rich_paint(alg_widget widget, RichTextState* state, alg_canvas* canvas) {
    if (canvas == nullptr) return 0;
    rich_settle(widget, state);

    const int32_t slot = edit_slot(widget);
    const alg_rect body = alg_widget_get_bounds(widget);
    const alg_color bg = alg_widget_style_color(widget, ALG_STYLE_BACKGROUND, kRichBg[slot], slot);
    const alg_color border =
        alg_widget_style_color(widget, ALG_STYLE_BORDER_COLOR, kRichBorder[slot], slot);
    const float radius = style_num(widget, ALG_STYLE_BORDER_RADIUS, 6.0f);
    const float border_w = style_num(widget, ALG_STYLE_BORDER_WIDTH, 1.0f);

    alg_canvas_fill_round_rect(canvas, &body, radius, bg);
    if (border_w > 0.0f && border.a > 0) {
        alg_canvas_stroke_round_rect(canvas, &body, radius, border, border_w);
    }

    alg_rect inner = rich_inner_rect(widget);
    rich_sync_viewport(widget, state, inner);
    inner.x += body.x;
    inner.y += body.y;
    const RichPreeditGeometry preedit = rich_measure_preedit(widget, state);
    alg_canvas_push_clip_rect(canvas, &inner);
    rich_paint_text(widget, state, canvas, inner, state->focused ? kRichSelBg : kRichSelBgBlur, preedit);
    rich_paint_preedit(widget, state, canvas, inner, preedit);
    rich_paint_caret(widget, state, canvas, inner, preedit.caret_advance);
    if (state->viewport.needs_v()) {
        const alg_color bar = alg_widget_style_color(widget, ALGUI_STYLE_SCROLLBAR_COLOR,
                                                    alg_color{120, 131, 152, 180}, ALG_STYLE_ANY_STATE);
        state->viewport.paint_bar(canvas, true, inner, bar);
    }
    alg_canvas_pop_clip(canvas);
    return 1;
}

RichUndoEntry rich_capture_edit(const RichTextState* s, RichEditKind kind,
                                int32_t from, int32_t to) {
    RichUndoEntry entry{kind, from, to - from, s->anchor, s->caret};
    if (kind == RichEditKind::Text) {
        entry.text = s->doc.text().substr(static_cast<size_t>(from), static_cast<size_t>(to - from));
        for (const auto& image : s->doc.images()) {
            if (image.start >= to) break;
            if (image.start >= from) entry.images.push_back(image);
        }
    }
    if (kind != RichEditKind::ParagraphFormat && from < to) {
        for (int32_t i = 0; i < s->doc.run_count(); ++i) {
            int32_t start = 0, end = 0;
            s->doc.run_range(i, &start, &end);
            if (start >= to) break;
            if (end > from) {
                entry.char_formats.push_back({std::max(start, from), std::min(end, to),
                                              s->doc.run_format(i)});
            }
        }
    }
    if (kind != RichEditKind::CharacterFormat) {
        int32_t first = 0;
        s->doc.para_range_at(from, &first, nullptr);
        const int32_t last = kind == RichEditKind::ParagraphFormat && from < to ? to - 1 : to;
        for (int32_t i = 0; i < s->doc.para_count(); ++i) {
            const int32_t start = s->doc.para_start(i);
            if (start > last) break;
            if (start >= first) entry.para_formats.push_back({start, s->doc.para_format(i)});
        }
    }
    return entry;
}

void rich_record_edit(RichTextState* s, RichUndoEntry entry) {
    s->redo.clear();
    if (static_cast<int32_t>(s->undo.size()) >= kRichUndoCap) s->undo.erase(s->undo.begin());
    s->undo.push_back(std::move(entry));
    s->group_typing = false;
}

algrich::RichFormatPatch rich_patch_from_format(const algrich::RichFormat& f) {
    algrich::RichFormatPatch p;
    const auto flag = [](int32_t v, bool* has, int32_t* dst) {
        *has = true;
        *dst = v;                                // 0 / 1 / kFormatInherit 原样写回
    };
    flag(f.bold, &p.has_bold, &p.bold);
    flag(f.italic, &p.has_italic, &p.italic);
    flag(f.underline, &p.has_underline, &p.underline);
    flag(f.strike, &p.has_strike, &p.strike);
    p.has_font_size = true;
    p.font_size = f.font_size;                   // kFormatInherit 原样写回 = 恢复"继承"
    p.has_font_family = true;
    p.font_family = f.font_family;
    p.has_fg = true;
    p.fg = f.fg;                                 // a == 0 原样写回 = 恢复"继承"
    return p;
}

void rich_restore_formats(RichTextState* s, const RichUndoEntry& entry) {
    for (const auto& image : entry.images) s->doc.set_inline_image(image.start, image.image);
    for (const RichFmtSpan& span : entry.char_formats) {
        s->doc.set_format_bytes(span.start, span.end, rich_patch_from_format(span.format));
    }
    for (const RichParaSpan& span : entry.para_formats) {
        RichParaFormatPatch patch;
        patch.has_align = patch.has_indent_left = patch.has_indent_right = true;
        patch.align = span.format.align;
        patch.indent_left = span.format.indent_left;
        patch.indent_right = span.format.indent_right;
        s->doc.set_para_format(span.start, span.start, patch);
    }
}

void rich_apply_fragment(RichDoc& doc, int32_t offset, const RichDoc& fragment) {
    for (const auto& image : fragment.images()) doc.set_inline_image(offset + image.start, image.image);
    for (int32_t i = 0; i < fragment.run_count(); ++i) {
        int32_t from = 0, to = 0;
        fragment.run_range(i, &from, &to);
        doc.set_format_bytes(offset + from, offset + to, rich_patch_from_format(fragment.run_format(i)));
    }
    for (int32_t i = 0; i < fragment.para_count(); ++i) {
        const auto& format = fragment.para_format(i);
        const int32_t from = fragment.para_start(i);
        if (from >= fragment.size()) break;
        RichParaFormatPatch patch;
        patch.has_align = patch.has_indent_left = patch.has_indent_right = true;
        patch.align = format.align;
        patch.indent_left = format.indent_left;
        patch.indent_right = format.indent_right;
        doc.set_para_format(offset + from, offset + from, patch);
    }
}

int32_t rich_replay_edit(alg_widget widget, RichTextState* state,
                         std::vector<RichUndoEntry>& source, std::vector<RichUndoEntry>& target) {
    if (source.empty()) return 0;
    RichUndoEntry& entry = source.back();
    RichUndoEntry inverse = rich_capture_edit(state, entry.kind, entry.at, entry.at + entry.length);
    if (entry.kind == RichEditKind::Text) {
        inverse.length = state->doc.replace_bytes(entry.at, entry.at + entry.length, entry.text);
    }
    rich_restore_formats(state, entry);
    rich_set_selection(state, entry.anchor, entry.caret);
    state->insertion_format.reset();
    state->group_typing = false;
    target.push_back(std::move(inverse));
    source.pop_back();
    rich_publish(widget, state);
    return 1;
}

int32_t rich_apply_replace(alg_widget widget, RichTextState* state, int32_t from, int32_t to,
                           std::string_view text, bool typing = false, const RichDoc* fragment = nullptr) {
    if (state->readonly || (from == to && text.empty())) return 0;
    if (fragment && !fragment->images().empty()) {
        RichImageCache decoded;
        const alg_engine engine = alg_widget_engine(widget);
        for (const auto& run : fragment->images()) {
            if (state->images.contains(run.image.get())) continue;
            const auto slot = decoded.try_emplace(run.image.get(), engine, run.image).first;
            if (!slot->second.handle) return 0;
        }
        state->images.merge(decoded);
    }
    const RichFormat* format = nullptr;
    if (from == to && state->insertion_format && state->insertion_pos == from) {
        format = &*state->insertion_format;
    }
    RichUndoEntry entry = rich_capture_edit(state, RichEditKind::Text, from, to);
    const int32_t added = state->doc.replace_bytes(from, to, text, format);
    if (fragment && added > 0) rich_apply_fragment(state->doc, from, *fragment);
    entry.length = added;
    RichUndoEntry* previous = state->group_typing && !state->undo.empty()
                                  ? &state->undo.back() : nullptr;
    // Consecutive typing can extend its undo record. Backspace within that text can shrink it.
    if (typing && previous && from == to && from == previous->at + previous->length) {
        previous->length += added;
        state->redo.clear();
    } else if (typing && previous && added == 0 && from >= previous->at &&
               to == previous->at + previous->length) {
        previous->length -= to - from;
        if (previous->length == 0 && previous->text.empty()) state->undo.pop_back();
        state->redo.clear();
    } else {
        rich_record_edit(state, std::move(entry));
    }
    state->group_typing = typing && !state->undo.empty();
    state->caret = rich_clamp(state, from + added);
    state->anchor = state->caret;
    if (format) {
        state->insertion_pos = state->caret;
    } else {
        state->insertion_format.reset();
    }
    state->caret_affinity = 0;
    state->goal_caret = -1;
    state->reveal_caret = true;
    rich_publish(widget, state);
    return added;
}

// 插入前检查文档容量。
bool rich_can_insert(const RichTextState* s, int32_t added, int32_t removed) {
    return static_cast<int64_t>(s->doc.size()) - removed + added <= kRichTextCap;
}

// 编辑动作

// 输入文字替换当前选区。
void rich_insert_text(alg_widget widget, RichTextState* state, std::string_view text,
                      bool typing = false) {
    if (text.empty() || text.size() > static_cast<size_t>(kRichTextCap)) return;
    const int32_t sel = rich_has_sel(state) ? rich_sel_max(state) - rich_sel_min(state) : 0;
    if (!rich_can_insert(state, static_cast<int32_t>(text.size()), sel)) return;
    const int32_t from = rich_has_sel(state) ? rich_sel_min(state) : state->caret;
    const int32_t to = rich_has_sel(state) ? rich_sel_max(state) : state->caret;
    rich_apply_replace(widget, state, from, to, text, typing);
}

void rich_backspace(alg_widget widget, RichTextState* state, bool by_word, bool typing = false) {
    const bool extend_group = typing && state->group_typing && !rich_has_sel(state) && !by_word;
    int32_t from = 0, to = 0;
    if (rich_has_sel(state)) {
        from = rich_sel_min(state);
        to = rich_sel_max(state);
    } else {
        to = state->caret;
        if (to <= 0) return;
        const std::string& t = state->doc.text();
        if (by_word) {
            from = static_cast<int32_t>(word_prev_start(t, static_cast<size_t>(to)));
        } else {
            // 退格删除前一个字符簇，CRLF 作为整体处理。
            size_t p = static_cast<size_t>(to);
            if (p >= 2 && t[p - 1] == '\n' && t[p - 2] == '\r') p -= 2;
            else p = cluster_prev(t, p);
            from = static_cast<int32_t>(p);
        }
        if (from >= to) return;
    }
    rich_apply_replace(widget, state, from, to, {}, extend_group);
}

void rich_delete_forward(alg_widget widget, RichTextState* state, bool by_word) {
    int32_t from = 0, to = 0;
    if (rich_has_sel(state)) {
        from = rich_sel_min(state);
        to = rich_sel_max(state);
    } else {
        from = state->caret;
        if (from >= state->doc.size()) return;
        const std::string& t = state->doc.text();
        if (by_word) {
            to = static_cast<int32_t>(word_next_start(t, static_cast<size_t>(from)));
        } else {
            size_t p = static_cast<size_t>(from);
            if (p + 1 < t.size() && t[p] == '\r' && t[p + 1] == '\n') p += 2;
            else p = cluster_next(t, p);
            to = static_cast<int32_t>(p);
        }
        if (to <= from) return;
    }
    rich_apply_replace(widget, state, from, to, {});
}

void rich_insert_para(alg_widget widget, RichTextState* state) {
    rich_insert_text(widget, state, "\n");
}

// 窗口坐标转换为文档字节偏移。
int32_t rich_pos_at(alg_widget widget, RichTextState* state, float lx, float ly) {
    const alg_rect inner = rich_inner_rect(widget);
    const float rel_y = ly - inner.y + state->viewport.y;
    const int32_t li = state->layout.line_index_at_y(rel_y);
    const float dx = rich_line_align_dx(state, li, inner.w);
    return state->layout.pos_at(lx - inner.x - dx, rel_y);
}

int32_t rich_line_home(const RichTextState* s, int32_t pos) {
    return s->layout.line(s->layout.line_index_at(pos)).start;
}
int32_t rich_line_end(const RichTextState* s, int32_t pos) {
    return s->layout.line(s->layout.line_index_at(pos)).end;
}

enum class RichFlagKind { Bold, Italic, Underline };

void rich_move_horizontal(alg_widget widget, RichTextState* state, bool left, bool by_word,
                          bool extend) {
    int32_t pos = state->caret;
    const std::string& t = state->doc.text();
    if (!extend && rich_has_sel(state)) {
        // 非扩展移动时按方向将选区收起到对应端点。
        pos = left ? rich_sel_min(state) : rich_sel_max(state);
        rich_set_selection(state, pos, pos);
        alg_widget_invalidate(widget);
        return;
    }
    if (left) {
        if (by_word) {
            pos = static_cast<int32_t>(word_prev_start(t, static_cast<size_t>(pos)));
        } else if (pos > 0) {
            const size_t p = static_cast<size_t>(pos);
            if (p >= 2 && t[p - 1] == '\n' && t[p - 2] == '\r') pos -= 2;
            else pos = static_cast<int32_t>(cluster_prev(t, p));
        }
        state->caret_affinity = 0;
    } else {
        if (by_word) {
            pos = static_cast<int32_t>(word_next_start(t, static_cast<size_t>(pos)));
        } else if (pos < state->doc.size()) {
            const size_t p = static_cast<size_t>(pos);
            size_t n = p;
            if (p + 1 < t.size() && t[p] == '\r' && t[p + 1] == '\n') n = p + 2;
            else n = cluster_next(t, p);
            pos = static_cast<int32_t>(n);
        }
        state->caret_affinity = extend ? 1 : 0;
    }
    if (extend) {
        rich_move_selection(state, state->anchor, pos);
    } else {
        rich_set_selection(state, pos, pos);
    }
    alg_widget_invalidate(widget);
}

void rich_move_vertical(alg_widget widget, RichTextState* state, int32_t rows, bool extend) {
    const auto inner = rich_inner_rect(widget);
    rich_sync_viewport(widget, state, inner);
    const int32_t li = rich_caret_line(state);
    const auto& line = state->layout.line(li);
    float goal = state->goal_x;
    if (goal < 0.0f || state->goal_caret != state->caret) {
        goal = rich_line_x(state, line, state->caret) + rich_line_align_dx(state, li, inner.w);
    }
    const int32_t target = std::clamp(li + rows, 0, state->layout.line_count() - 1);
    if (target != li) {
        const auto& next = state->layout.line(target);
        const float local_x = goal - rich_line_align_dx(state, target, inner.w);
        const int32_t pos = state->layout.pos_at(local_x, next.y + next.h * 0.5f);
        rich_move_selection(state, extend ? state->anchor : pos, pos);
        state->caret_affinity = pos > next.start && pos == next.end ? 1 : 0;
        state->goal_x = goal;
        state->goal_caret = state->caret;
    }
    alg_widget_invalidate(widget);
}

bool rich_format_range(alg_widget widget, RichTextState* state, int32_t from, int32_t to,
                       const RichFormatPatch& patch) {
    if (state->readonly || patch.empty()) return false;
    state->group_typing = false;
    if (from == to) {
        RichFormat format = rich_insertion_format(state, from);
        patch.apply_to(format);
        state->insertion_format = std::move(format);
        state->insertion_pos = from;
        return true;
    }
    RichUndoEntry entry = rich_capture_edit(state, RichEditKind::CharacterFormat, from, to);
    if (!state->doc.set_format(from, to, patch)) return false;
    rich_record_edit(state, std::move(entry));
    rich_publish(widget, state);
    return true;
}

bool rich_toggle_flag(alg_widget widget, RichTextState* state, RichFlagKind kind) {
    const int32_t from = rich_sel_min(state);
    const int32_t to = rich_sel_max(state);
    const RichFormat& format = from == to ? rich_insertion_format(state, from)
                                         : state->doc.format_at(from);
    const int32_t flag = kind == RichFlagKind::Bold ? format.bold
                         : kind == RichFlagKind::Italic ? format.italic : format.underline;
    const bool on = RichFormat::eff_flag(flag);
    RichFormatPatch p;
    const int32_t want = on ? 0 : 1;
    if (kind == RichFlagKind::Bold) {
        p.has_bold = true;
        p.bold = want;
    } else if (kind == RichFlagKind::Italic) {
        p.has_italic = true;
        p.italic = want;
    } else {
        p.has_underline = true;
        p.underline = want;
    }
    return rich_format_range(widget, state, from, to, p);
}

int32_t ALG_CALL rich_text_proc(alg_widget self, int32_t event,
                                const alg_widget_event_info* info, void* /*user*/) {
    auto* raw = static_cast<RichTextState*>(alg_widget_user_data(self));
    if (raw == nullptr) return 0;

    // 生命周期两条必须在 magic 闸门之前
    if (event == ALG_WE_INIT) {
        auto* fresh = new (raw) RichTextState();
        fresh->magic = kRichMagic;
        alg_widget_set_cursor(self, ALG_CURSOR_TEXT);
        alg_widget_set_text_wrap(self, 1);
        return 1;
    }
    if (event == ALG_WE_DESTROY) {
        auto* s = static_cast<RichTextState*>(raw);
        if (s->magic == kRichMagic) {
            s->~RichTextState();
            s->magic = 0;
        }
        return 0;
    }

    RichTextState* state = rich_state(self);
    if (state == nullptr) return 0;

    switch (event) {
        case ALG_WE_PAINT:
            return rich_paint(self, state, info->canvas);

        case ALG_WE_FOCUS_IN:
            state->focused = 1;
            rich_reset_caret_blink(self, state);
            alg_widget_invalidate(self);
            return 1;

        case ALG_WE_FOCUS_OUT:
            state->focused = 0;
            state->group_typing = false;
            state->dragging = 0;
            state->viewport.dragging = 0;
            state->viewport.release_bar_press();
            if (!state->ime_preedit.empty()) {
                rich_clear_preedit(state);
                if (alg_window win = alg_widget_window(self)) alg_window_ime_notify(win, 0);
            }
            alg_widget_invalidate(self);
            return 1;

        case ALG_WE_TEXT_INPUT: {
            rich_settle(self, state);
            const std::string_view text = info->text_utf8 ? info->text_utf8 : "";
            if (info->ctrl && !info->alt) {
                switch (text.size() == 1 ? text.front() : '\0') {
                    case 0x01: algui_rich_text_select_all(self); return 1;
                    case 0x03: algui_rich_text_copy(self); return 1;
                    case 0x18: algui_rich_text_cut(self); return 1;
                    case 0x16: algui_rich_text_paste(self); return 1;
                    case 0x1a:
                        if (info->shift) algui_rich_text_redo(self);
                        else algui_rich_text_undo(self);
                        return 1;
                    case 0x19: algui_rich_text_redo(self); return 1;
                    default: return 0;
                }
            }
            if (!text.empty()) rich_clear_preedit(state);
            rich_insert_text(self, state, text, true);
            alg_widget_invalidate(self);
            return 1;
        }

        case ALG_WE_KEY_DOWN: {
            rich_settle(self, state);
            const bool shift = info->shift != 0;
            const bool ctrl = info->ctrl != 0;
            const bool alt = info->alt != 0;

            if (!state->ime_preedit.empty()) {
                if (info->key == ALG_KEY_BACKSPACE) {
                    const size_t end = static_cast<size_t>(state->ime_caret);
                    const size_t start = cluster_prev(state->ime_preedit, end);
                    state->ime_preedit.erase(start, end - start);
                    state->ime_caret = static_cast<int32_t>(start);
                    alg_widget_invalidate(self);
                    return 1;
                }
                if (info->key == ALG_KEY_ESCAPE) {
                    rich_clear_preedit(state);
                    if (alg_window win = alg_widget_window(self)) alg_window_ime_notify(win, 0);
                    alg_widget_invalidate(self);
                    return 1;
                }
            }
            // Formatting shortcuts are handled by key-down. Win32 filters Ctrl+I's Tab character.
            if (ctrl && !alt) {
                switch (alg_accel_normalize_key_code(info->key_code)) {
                    case 'B':   // Ctrl+B 切换粗体
                        return rich_toggle_flag(self, state, RichFlagKind::Bold);
                    case 'I':   // Ctrl+I 斜体
                        return rich_toggle_flag(self, state, RichFlagKind::Italic);
                    case 'U':   // Ctrl+U 下划线
                        return rich_toggle_flag(self, state, RichFlagKind::Underline);
                    default:
                        break;
                }
            }

            switch (info->key) {
                case ALG_KEY_LEFT:
                    rich_move_horizontal(self, state, true, ctrl, shift);
                    return 1;
                case ALG_KEY_RIGHT:
                    rich_move_horizontal(self, state, false, ctrl, shift);
                    return 1;
                case ALG_KEY_UP:
                    rich_move_vertical(self, state, -1, shift);
                    return 1;
                case ALG_KEY_DOWN:
                    rich_move_vertical(self, state, 1, shift);
                    return 1;
                case ALG_KEY_PAGE_UP:
                case ALG_KEY_PAGE_DOWN: {
                    rich_ensure_layout(self, state);
                    const float height = std::max(1.0f, state->layout.line_height());
                    const int32_t rows = std::max(1, static_cast<int32_t>(rich_inner_rect(self).h / height) - 1);
                    rich_move_vertical(self, state, info->key == ALG_KEY_PAGE_UP ? -rows : rows, shift);
                    return 1;
                }
                case ALG_KEY_HOME: {
                    rich_ensure_layout(self, state);
                    const int32_t p = ctrl ? 0 : rich_line_home(state, state->caret);
                    if (shift) rich_move_selection(state, state->anchor, p);
                    else rich_set_selection(state, p, p);
                    state->caret_affinity = 0;
                    alg_widget_invalidate(self);
                    return 1;
                }
                case ALG_KEY_END: {
                    rich_ensure_layout(self, state);
                    const int32_t p =
                        ctrl ? state->doc.size() : rich_line_end(state, state->caret);
                    if (shift) rich_move_selection(state, state->anchor, p);
                    else rich_set_selection(state, p, p);
                    alg_widget_invalidate(self);
                    return 1;
                }
                case ALG_KEY_BACKSPACE:
                    rich_backspace(self, state, ctrl, true);
                    alg_widget_invalidate(self);
                    return 1;
                case ALG_KEY_DELETE:
                    rich_delete_forward(self, state, ctrl);
                    alg_widget_invalidate(self);
                    return 1;
                case ALG_KEY_ENTER:
                    rich_insert_para(self, state);
                    alg_widget_invalidate(self);
                    return 1;
                default:
                    break;
            }
            return 0;   // 其余键不认领（Tab/Escape 之类让内核继续处理）
        }

        case ALG_WE_IME_START:
            // 组字开始时需要提供当前插入符位置。
            state->ime_preedit.clear();
            state->ime_caret = 0;
            state->ime_flags = info->ime_flags;
            alg_widget_invalidate(self);
            return 1;

        case ALG_WE_IME_COMPOSITION:
            state->ime_preedit = info->text_utf8 != nullptr ? info->text_utf8 : "";
            state->ime_caret = static_cast<int32_t>(clamp_caret(
                state->ime_preedit, static_cast<size_t>(std::max(0, info->caret))));
            state->ime_flags = info->ime_flags;
            alg_widget_invalidate(self);
            return 1;

        case ALG_WE_IME_CANCEL:
            // 丢弃未提交的组字内容。
            rich_clear_preedit(state);
            alg_widget_invalidate(self);
            return 1;

        case ALG_WE_WHEEL: {
            rich_settle(self, state);
            rich_sync_viewport(self, state, rich_inner_rect(self));
            const float previous = state->viewport.y;
            state->viewport.y -= info->delta * state->viewport.step;
            state->viewport.clamp();
            if (previous == state->viewport.y) return 0;
            state->viewport.poke();
            alg_widget_request_frame(self, 8.0f);
            alg_widget_invalidate(self);
            return 1;
        }

        case ALG_WE_POINTER_DOWN: {
            alg_widget_set_focus(self);
            rich_settle(self, state);
            const auto inner = rich_inner_rect(self);
            rich_sync_viewport(self, state, inner);
            auto& viewport = state->viewport;
            if (viewport.needs_v()) {
                alg_rect thumb{};
                const int32_t hit = viewport.hit_bar(true, inner, info->x, info->y, &thumb);
                using namespace algui::extras;
                if (hit != kVpHitNone) {
                    if (hit == kVpHitThumb) viewport.begin_drag(1, info->y);
                    else if (hit == kVpHitTrack) viewport.press_track(true, info->y > thumb.y ? 1 : -1);
                    else viewport.press_arrow(true, hit == kVpHitArrowFwd ? 1 : -1);
                    alg_widget_request_frame(self, 8.0f);
                    alg_widget_invalidate(self);
                    return 1;
                }
            }
            const int32_t pos = rich_pos_at(self, state, info->x, info->y);
            state->dragging = 1;
            rich_set_selection(state, info->shift ? state->anchor : pos, pos);
            alg_widget_invalidate(self);
            return 1;
        }

        case ALG_WE_POINTER_MOVE: {
            auto& viewport = state->viewport;
            const auto inner = rich_inner_rect(self);
            if (viewport.dragging) {
                viewport.drag_to(true, inner, info->y);
                alg_widget_invalidate(self);
                return 1;
            }
            if (viewport.set_hot(viewport.needs_v() && viewport.in_bar_zone(true, inner, info->x, info->y))) {
                alg_widget_request_frame(self, 8.0f);
                alg_widget_invalidate(self);
            }
            if (!state->dragging) return 0;
            rich_sync_viewport(self, state, inner);
            rich_move_selection(state, state->anchor, rich_pos_at(self, state, info->x, info->y));
            alg_widget_invalidate(self);
            return 1;
        }

        case ALG_WE_CURSOR_QUERY: {
            // 在光标查询事件中设置形状。
            rich_settle(self, state);
            const auto inner = rich_inner_rect(self);
            rich_sync_viewport(self, state, inner);
            if (state->viewport.needs_v() &&
                state->viewport.in_bar_zone(true, inner, info->x, info->y)) return ALG_CURSOR_ARROW;
            const int32_t pos = rich_pos_at(self, state, info->x, info->y);
            int32_t us = 0, ue = 0;
            return rich_url_at(state->doc.text(), pos, &us, &ue) ? ALG_CURSOR_HAND : -1;
        }

        case ALG_WE_POINTER_UP: {
            const bool handled = state->dragging || state->viewport.dragging ||
                                 state->viewport.arrow_dir || state->viewport.track_press_axis;
            state->dragging = 0;
            state->viewport.dragging = 0;
            state->viewport.release_bar_press();
            if (handled) alg_widget_invalidate(self);
            return handled ? 1 : 0;
        }

        case ALG_WE_TICK: {
            if (state->viewport.tick(info->delta)) {
                alg_widget_request_frame(self, 8.0f);
                alg_widget_invalidate(self);
            }
            const float half = rich_blink_ms(self);
            if (state->focused && half > 0.0f) {
                const bool was_visible = state->caret_phase_ms < half;
                const float period = half * 2.0f;
                state->caret_phase_ms = std::fmod(state->caret_phase_ms +
                                                std::max(0.0f, info->delta), period);
                if (was_visible != (state->caret_phase_ms < half)) alg_widget_invalidate(self);
                const float next_edge = (state->caret_phase_ms < half ? half : period) -
                                        state->caret_phase_ms;
                alg_widget_request_frame(self, std::clamp(next_edge, 16.0f, 80.0f));
            }
            return 0;
        }

        case ALG_WE_DOUBLE_CLICK: {
            rich_settle(self, state);
            rich_sync_viewport(self, state, rich_inner_rect(self));
            state->dragging = 0;
            const int32_t pos = rich_clamp(state, rich_pos_at(self, state, info->x, info->y));
            size_t a = 0, b = 0;
            word_range_at(state->doc.text(), static_cast<size_t>(pos), a, b);
            rich_set_selection(state, info->shift ? state->anchor : static_cast<int32_t>(a),
                               static_cast<int32_t>(b));
            alg_widget_invalidate(self);
            return 1;
        }

        case ALG_WE_CARET_RECT: {
            if (info->rect == nullptr) return 0;
            alg_rect r{};
            if (algui_rich_text_caret_rect(self, &r) != 1) return 0;
            info->rect->x = r.x;
            info->rect->y = r.y;
            info->rect->w = r.w;
            info->rect->h = r.h;
            return 1;
        }

        default:
            return 0;
    }
}

}  // namespace

const char* algui_rich_text_class_name() {
    static_assert(sizeof(ALGUI_CLASS_RICH_TEXT) == sizeof("algui.rich_text"),
                  "公共宏 ALGUI_CLASS_RICH_TEXT 的值变了 —— 内核的 kind 标签映射要跟着改");
    return ALGUI_CLASS_RICH_TEXT;
}

int32_t algui_rich_text_register_builtin(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_RICH_TEXT;
    cls.user_data_size = static_cast<uint32_t>(sizeof(RichTextState));
    cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE;
    cls.cursor = ALG_CURSOR_TEXT;
    cls.proc = &rich_text_proc;
    cls.user = nullptr;
    return alg_widget_class_register(engine, &cls) ? 1 : 0;
}

// 文本

void ALG_CALL algui_rich_text_set_text(alg_widget widget, const char* text_utf8) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr) return;
    rich_reset_document(state, text_utf8 != nullptr ? text_utf8 : "", true);
    rich_publish(widget, state);
}

void ALG_CALL algui_rich_text_sync(alg_widget widget) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr) return;
    if (rich_settle(widget, state)) alg_widget_invalidate(widget);
}

const char* ALG_CALL algui_rich_text_get_text(alg_widget widget) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr) return "";
    rich_settle(widget, state);
    return state->doc.text().c_str();
}

int32_t ALG_CALL algui_rich_text_length(alg_widget widget) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr) return 0;
    rich_settle(widget, state);
    return state->doc.size();
}

uint32_t ALG_CALL algui_rich_text_revision(alg_widget widget) {
    RichTextState* state = rich_state(widget);
    return state == nullptr ? 0u : state->doc.revision;
}

int32_t ALG_CALL algui_rich_text_capacity(void) { return kRichTextCap; }

int32_t ALG_CALL algui_rich_text_serialize(alg_widget widget, char* buf, int32_t cap) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr) {
        if (buf != nullptr && cap > 0) buf[0] = '\0';
        return 0;
    }
    rich_settle(widget, state);
    return state->doc.serialize(buf, cap);
}

int32_t ALG_CALL algui_rich_text_deserialize(alg_widget widget, const char* buf, int32_t len) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr || buf == nullptr || len < 0) return 0;
    const std::string text(buf, static_cast<size_t>(len));
    algui_rich_text_set_text(widget, text.c_str());
    return 1;
}

// 选择与光标

int32_t ALG_CALL algui_rich_text_caret(alg_widget widget) {
    RichTextState* state = rich_state(widget);
    return state == nullptr ? 0 : state->caret;
}

void ALG_CALL algui_rich_text_set_caret(alg_widget widget, int32_t pos) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr) return;
    rich_settle(widget, state);
    rich_set_selection(state, pos, pos);
    alg_widget_invalidate(widget);
}

void ALG_CALL algui_rich_text_selection(alg_widget widget, int32_t* out_anchor,
                                        int32_t* out_caret) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr) {
        if (out_anchor != nullptr) *out_anchor = 0;
        if (out_caret != nullptr) *out_caret = 0;
        return;
    }
    if (out_anchor != nullptr) *out_anchor = state->anchor;
    if (out_caret != nullptr) *out_caret = state->caret;
}

void ALG_CALL algui_rich_text_set_selection(alg_widget widget, int32_t cp_min, int32_t cp_most) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr) return;
    rich_settle(widget, state);
    rich_set_selection(state, cp_min, cp_most);
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_rich_text_caret_rect(alg_widget widget, alg_rect* out) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr || out == nullptr) return 0;
    rich_settle(widget, state);
    const auto inner = rich_inner_rect(widget);
    rich_sync_viewport(widget, state, inner);
    if (!state->layout.valid()) return 0;
    *out = rich_caret_geometry(state, inner);
    return 1;
}

namespace {

/// 把一对端点规范化成"合法、有序、落在字符簇边界上"的区间。
void rich_range(const RichTextState* s, int32_t from, int32_t to, int32_t* out_a,
                int32_t* out_b) {
    int32_t a = from;
    int32_t b = to;
    if (a > b) std::swap(a, b);
    a = rich_clamp(s, a);
    b = rich_clamp(s, b);
    *out_a = a;
    *out_b = b;
}

}  // namespace

int32_t ALG_CALL algui_rich_text_range_get_text(alg_widget widget, int32_t from, int32_t to,
                                                char* buf, int32_t cap) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr) {
        if (buf != nullptr && cap > 0) buf[0] = '\0';
        return 0;
    }
    rich_settle(widget, state);
    int32_t a = 0, b = 0;
    rich_range(state, from, to, &a, &b);
    const int32_t len = b - a;
    // buf == nullptr 或装不下 ⇒ 只报需要多少，一个字节都不写
    // 避免写入不完整的 UTF-8 字符。
    if (buf == nullptr || cap <= len) return len;
    if (len > 0) std::memcpy(buf, state->doc.text().data() + a, static_cast<size_t>(len));
    buf[len] = '\0';
    return len;
}

int32_t ALG_CALL algui_rich_text_range_get_format(alg_widget widget, int32_t from, int32_t to,
                                                  alg_rich_format* out) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr || !algui::abi::output_fits(out)) return 0;
    rich_settle(widget, state);
    int32_t a = 0, b = 0;
    rich_range(state, from, to, &a, &b);
    const RichFormat& f = a == b ? rich_insertion_format(state, a) : state->doc.format_at(a);
    out->struct_size = sizeof(alg_rich_format);
    out->font_size = (f.font_size == static_cast<float>(algrich::kFormatInherit)) ? 0.0f
                                                                                 : f.font_size;
    out->bold = f.bold;
    out->italic = f.italic;
    out->underline = f.underline;
    out->strike = f.strike;
    out->fg = f.fg;
    return 1;
}

int32_t ALG_CALL algui_rich_text_range_set_format(alg_widget widget, int32_t from, int32_t to,
                                                  const alg_rich_format_patch* fmt,
                                                  int32_t* out_from, int32_t* out_to) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr || fmt == nullptr) return 0;
    rich_settle(widget, state);
    if (state->readonly) return 0;
    int32_t a = 0, b = 0;
    rich_range(state, from, to, &a, &b);
    if (out_from != nullptr) *out_from = a;
    if (out_to != nullptr) *out_to = b;

    RichFormatPatch p;
    // has_X 写入属性值，remove_X 恢复控件默认值。两者都要传递。
    if (fmt->has_bold) {
        p.has_bold = true;
        // 正值表示开启，零和负值表示继承。
        p.bold = (fmt->bold > 0) ? 1 : algrich::kFormatInherit;
    }
    if (fmt->has_italic) {
        p.has_italic = true;
        p.italic = (fmt->italic > 0) ? 1 : algrich::kFormatInherit;
    }
    if (fmt->has_underline) {
        p.has_underline = true;
        p.underline = (fmt->underline > 0) ? 1 : algrich::kFormatInherit;
    }
    if (fmt->has_strike) {
        p.has_strike = true;
        p.strike = (fmt->strike > 0) ? 1 : algrich::kFormatInherit;
    }
    if (fmt->has_font_size) {
        p.has_font_size = true;
        // 字号为零表示继承控件的默认字号。
        p.font_size = (fmt->font_size > 0.0f) ? fmt->font_size
                                              : static_cast<float>(algrich::kFormatInherit);
    }
    if (fmt->has_fg) {
        p.has_fg = true;
        p.fg = fmt->fg;   // a == 0 本身就是"继承"哨兵，原样透传
    }
    if (fmt->remove_bold) p.remove_bold = true;
    if (fmt->remove_italic) p.remove_italic = true;
    if (fmt->remove_underline) p.remove_underline = true;
    if (fmt->remove_strike) p.remove_strike = true;
    if (fmt->remove_font_size) p.remove_font_size = true;
    if (fmt->remove_fg) p.remove_fg = true;
    if (p.empty()) return 0;
    return rich_format_range(widget, state, a, b, p) ? 1 : 0;
}

int32_t ALG_CALL algui_rich_text_range_get_para_format(alg_widget widget, int32_t from,
                                                       alg_rich_para_format* out) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr || !algui::abi::output_fits(out)) return 0;
    rich_settle(widget, state);
    const int32_t pos = rich_clamp(state, from);
    const algrich::RichParaFormat& pf = state->doc.para_format_at(pos);
    out->struct_size = sizeof(alg_rich_para_format);
    out->align = static_cast<alg_rich_align>(static_cast<int32_t>(pf.align));
    out->indent_left = pf.indent_left;
    out->indent_right = pf.indent_right;
    return 1;
}

int32_t ALG_CALL algui_rich_text_range_set_align(alg_widget widget, int32_t from, int32_t to,
                                                 int32_t align) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr || state->readonly) return 0;
    if (align < 0 || align > 3) return 0;
    rich_settle(widget, state);
    int32_t a = 0, b = 0;
    rich_range(state, from, to, &a, &b);
    RichParaFormatPatch p;
    p.has_align = true;
    p.align = static_cast<algrich::RichAlign>(align);
    RichUndoEntry entry = rich_capture_edit(state, RichEditKind::ParagraphFormat, a, b);
    if (!state->doc.set_para_format(a, b, p)) return 0;
    rich_record_edit(state, std::move(entry));
    rich_publish(widget, state);
    alg_widget_invalidate(widget);
    return 1;
}

namespace {

/// 对选区应用格式，返回是否有改动。
bool rich_apply_patch(alg_widget widget, RichTextState* state, const alg_rich_format_patch& p) {
    const int32_t a = rich_has_sel(state) ? rich_sel_min(state) : state->caret;
    const int32_t b = rich_has_sel(state) ? rich_sel_max(state) : state->caret;
    return algui_rich_text_range_set_format(widget, a, b, &p, nullptr, nullptr) == 1;
}

}  // namespace

void ALG_CALL algui_rich_text_set_bold(alg_widget widget, int32_t on) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr) return;
    alg_rich_format_patch p{};
    p.has_bold = 1;
    p.bold = on ? 1 : 0;
    rich_apply_patch(widget, state, p);
}

void ALG_CALL algui_rich_text_set_italic(alg_widget widget, int32_t on) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr) return;
    alg_rich_format_patch p{};
    p.has_italic = 1;
    p.italic = on ? 1 : 0;
    rich_apply_patch(widget, state, p);
}

void ALG_CALL algui_rich_text_set_underline(alg_widget widget, int32_t on) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr) return;
    alg_rich_format_patch p{};
    p.has_underline = 1;
    p.underline = on ? 1 : 0;
    rich_apply_patch(widget, state, p);
}

void ALG_CALL algui_rich_text_set_strike(alg_widget widget, int32_t on) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr) return;
    alg_rich_format_patch p{};
    p.has_strike = 1;
    p.strike = on ? 1 : 0;
    rich_apply_patch(widget, state, p);
}

void ALG_CALL algui_rich_text_set_font_size(alg_widget widget, float px) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr || px <= 0.0f) return;
    alg_rich_format_patch p{};
    p.has_font_size = 1;
    p.font_size = px;
    rich_apply_patch(widget, state, p);
}

void ALG_CALL algui_rich_text_set_color(alg_widget widget, alg_color color) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr) return;
    alg_rich_format_patch p{};
    p.has_fg = 1;
    p.fg = color;
    rich_apply_patch(widget, state, p);
}

void ALG_CALL algui_rich_text_clear_format(alg_widget widget) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr || state->readonly || !rich_has_sel(state)) return;
    alg_rich_format_patch p{};
    // 清除显式格式，使选区继承默认值。
    p.remove_bold = p.remove_italic = p.remove_underline = p.remove_strike = 1;
    p.remove_font_size = 1;
    p.remove_fg = 1;
    rich_apply_patch(widget, state, p);
}

void ALG_CALL algui_rich_text_set_align(alg_widget widget, int32_t align) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr) return;
    const int32_t a = rich_has_sel(state) ? rich_sel_min(state) : state->caret;
    const int32_t b = rich_has_sel(state) ? rich_sel_max(state) : state->caret;
    algui_rich_text_range_set_align(widget, a, b, align);
}

// 编辑动作

void ALG_CALL algui_rich_text_insert(alg_widget widget, const char* text_utf8) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr || text_utf8 == nullptr) return;
    rich_settle(widget, state);
    rich_insert_text(widget, state, text_utf8, true);
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_rich_text_insert_rtf(alg_widget widget, const char* rtf, size_t rtf_size) {
    RichTextState* state = rich_state(widget);
    if (!state || state->readonly || !rtf || rtf_size > algrich::kRtfLimit) return 0;
    RichDoc fragment;
    if (!algrich::read_rtf({rtf, rtf_size}, fragment, kRichTextCap) || fragment.empty()) return 0;
    rich_settle(widget, state);
    const int32_t from = rich_sel_min(state), to = rich_sel_max(state);
    if (!rich_can_insert(state, fragment.size(), to - from)) return 0;
    return rich_apply_replace(widget, state, from, to, fragment.text(), false, &fragment) > 0;
}

int32_t ALG_CALL algui_rich_text_insert_image(alg_widget widget, const void* encoded, size_t size,
                                             float width, float height) {
    RichTextState* state = rich_state(widget);
    if (!state || state->readonly || !encoded || size > algrich::kRichImageLimit) return 0;
    auto image = algrich::make_rich_image(std::string(static_cast<const char*>(encoded), size),
                                          width, height);
    if (!image) return 0;
    rich_settle(widget, state);
    const int32_t from = rich_sel_min(state), to = rich_sel_max(state);
    RichDoc fragment;
    fragment.assign(algrich::kInlineObject);
    if (!rich_can_insert(state, fragment.size(), to - from)) return 0;
    fragment.set_inline_image(0, std::move(image));
    return rich_apply_replace(widget, state, from, to, fragment.text(), false, &fragment) > 0;
}

void ALG_CALL algui_rich_text_backspace(alg_widget widget, int32_t by_word) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr) return;
    rich_settle(widget, state);
    rich_backspace(widget, state, by_word != 0, true);
    alg_widget_invalidate(widget);
}

void ALG_CALL algui_rich_text_delete_forward(alg_widget widget, int32_t by_word) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr) return;
    rich_settle(widget, state);
    rich_delete_forward(widget, state, by_word != 0);
    alg_widget_invalidate(widget);
}

void ALG_CALL algui_rich_text_insert_paragraph(alg_widget widget) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr) return;
    rich_settle(widget, state);
    rich_insert_para(widget, state);
    alg_widget_invalidate(widget);
}

// 撤销 / 重做

int32_t ALG_CALL algui_rich_text_can_undo(alg_widget widget) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr) return 0;
    rich_settle(widget, state);
    return !state->undo.empty();
}

int32_t ALG_CALL algui_rich_text_can_redo(alg_widget widget) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr) return 0;
    rich_settle(widget, state);
    return !state->redo.empty();
}

int32_t ALG_CALL algui_rich_text_undo(alg_widget widget) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr || state->readonly) return 0;
    rich_settle(widget, state);
    return rich_replay_edit(widget, state, state->undo, state->redo);
}

int32_t ALG_CALL algui_rich_text_redo(alg_widget widget) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr || state->readonly) return 0;
    rich_settle(widget, state);
    return rich_replay_edit(widget, state, state->redo, state->undo);
}

void ALG_CALL algui_rich_text_clear_undo(alg_widget widget) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr) return;
    state->undo.clear();
    state->redo.clear();
    state->group_typing = false;
}

// 剪贴板
namespace {
thread_local RichDoc rich_clipboard;
#ifdef _WIN32
thread_local uint32_t rich_clipboard_sequence = 0;
thread_local bool rich_clipboard_published = false;
#endif

void rich_copy_fragment(const RichTextState* state, int32_t from, int32_t to, RichDoc& fragment) {
    const RichUndoEntry selection = rich_capture_edit(state, RichEditKind::Text, from, to);
    fragment.assign(selection.text, true);
    for (const auto& image : selection.images) fragment.set_inline_image(image.start - from, image.image);
    for (const auto& span : selection.char_formats) {
        fragment.set_format_bytes(span.start - from, span.end - from, rich_patch_from_format(span.format));
    }
    for (const auto& span : selection.para_formats) {
        const int32_t at = std::max(0, span.start - from);
        if (at >= fragment.size()) break;
        RichParaFormatPatch patch;
        patch.has_align = patch.has_indent_left = patch.has_indent_right = true;
        patch.align = span.format.align;
        patch.indent_left = span.format.indent_left;
        patch.indent_right = span.format.indent_right;
        fragment.set_para_format(at, at, patch);
    }
}
}  // namespace

int32_t ALG_CALL algui_rich_text_copy(alg_widget widget) {
    RichTextState* state = rich_state(widget);
    if (!state) return 0;
    rich_settle(widget, state);
    if (!rich_has_sel(state)) return 0;
    rich_copy_fragment(state, rich_sel_min(state), rich_sel_max(state), rich_clipboard);
    const alg_window window = alg_widget_window(widget);
    const auto& text = rich_clipboard.text();
    const auto rtf = algrich::write_rtf(rich_clipboard);
    const alg_clipboard_item formats[] = {
        {sizeof(alg_clipboard_item), ALG_MIME_RTF, rtf.data(), static_cast<int32_t>(rtf.size())},
        {sizeof(alg_clipboard_item), ALG_MIME_TEXT, text.data(), static_cast<int32_t>(text.size())},
    };
    bool published = window && alg_clipboard_set_data(window, formats, 2);
    if (!published && window) published = alg_clipboard_set_text(window, text.c_str()) == 1;
#ifdef _WIN32
    rich_clipboard_published = published;
    rich_clipboard_sequence = algrich::win32::clipboard_sequence();
#endif
    return 1;
}

int32_t ALG_CALL algui_rich_text_cut(alg_widget widget) {
    RichTextState* state = rich_state(widget);
    if (!state || state->readonly || !algui_rich_text_copy(widget)) return 0;
    rich_apply_replace(widget, state, rich_sel_min(state), rich_sel_max(state), {});
    return 1;
}

int32_t ALG_CALL algui_rich_text_paste(alg_widget widget) {
    RichTextState* state = rich_state(widget);
    if (!state || state->readonly) return 0;
    rich_settle(widget, state);
    const int32_t from = rich_sel_min(state);
    const int32_t to = rich_sel_max(state);
    const int32_t capacity = kRichTextCap - state->doc.size() + to - from;
    if (capacity <= 0) return 0;
    const alg_window window = alg_widget_window(widget);
    bool use_local = !rich_clipboard.empty();
    bool read_system = window != 0;
#ifdef _WIN32
    use_local = use_local && algrich::win32::clipboard_sequence() == rich_clipboard_sequence;
    read_system = read_system && (!use_local || rich_clipboard_published);
#endif
    std::string rtf;
    if (read_system && algrich::clipboard_get_rtf(window, rtf)) {
#ifndef _WIN32
        // An accessible X11 selection supersedes the process-local copy even
        // if the new owner only supplies text.
        use_local = false;
#endif
        RichDoc formatted;
        if (algrich::read_rtf(rtf, formatted, capacity) && !formatted.empty()) {
            if (rich_apply_replace(widget, state, from, to, formatted.text(), false, &formatted) > 0)
                return 1;
#ifdef _WIN32
            return 0;
#endif
        }
    }
    std::string plain;
    if (read_system) {
        const int32_t need = alg_clipboard_get_text(window, nullptr, 0);
        if (need > capacity) return 0;
        if (need > 0) {
            plain.resize(static_cast<size_t>(need) + 1);
            const int32_t length = alg_clipboard_get_text(window, plain.data(), need + 1);
            plain.resize(length > 0 ? static_cast<size_t>(length) : 0);
        }
    }
    if (use_local && (plain.empty() || plain == rich_clipboard.text())) {
        if (rich_clipboard.size() > capacity) return 0;
        return rich_apply_replace(widget, state, from, to, rich_clipboard.text(), false, &rich_clipboard) > 0;
    }
    if (plain.empty()) return 0;
    return rich_apply_replace(widget, state, from, to, plain) > 0;
}

void ALG_CALL algui_rich_text_select_all(alg_widget widget) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr) return;
    rich_settle(widget, state);
    rich_set_selection(state, 0, state->doc.size());
    alg_widget_invalidate(widget);
}

void ALG_CALL algui_rich_text_set_readonly(alg_widget widget, int32_t on) {
    RichTextState* state = rich_state(widget);
    if (state != nullptr) state->readonly = on != 0;
}

int32_t ALG_CALL algui_rich_text_readonly(alg_widget widget) {
    RichTextState* state = rich_state(widget);
    return state == nullptr ? 0 : state->readonly;
}

void ALG_CALL algui_rich_text_focus(alg_widget widget) {
    if (rich_state(widget) == nullptr) return;
    alg_widget_set_focus(widget);
}

// 几何读数

int32_t ALG_CALL algui_rich_text_measure(alg_widget widget, alg_size* out) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr || out == nullptr) {
        if (out != nullptr) *out = alg_size{0.0f, 0.0f};
        return 0;
    }
    rich_settle(widget, state);
    rich_ensure_layout(widget, state);
    if (!state->layout.valid()) {
        *out = alg_size{0.0f, 0.0f};
        return 0;
    }
    *out = alg_size{state->layout.width(), state->layout.height()};
    return 1;
}

int32_t ALG_CALL algui_rich_text_line_count(alg_widget widget) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr) return 0;
    rich_ensure_layout(widget, state);
    return state->layout.line_count();
}

int32_t ALG_CALL algui_rich_text_ime_preedit(alg_widget widget, char* buf, int32_t cap) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr) {
        if (buf != nullptr && cap > 0) buf[0] = '\0';
        return 0;
    }
    const int32_t need = static_cast<int32_t>(state->ime_preedit.size());
    // 缓冲区不足时不写入。
    if (buf == nullptr || cap <= need) return need;
    if (need > 0) std::memcpy(buf, state->ime_preedit.data(), static_cast<size_t>(need));
    buf[need] = '\0';
    return need;
}

int32_t ALG_CALL algui_rich_text_ime_caret(alg_widget widget) {
    RichTextState* state = rich_state(widget);
    return state == nullptr ? 0 : state->ime_caret;
}

int32_t ALG_CALL algui_rich_text_ime_flags(alg_widget widget) {
    RichTextState* state = rich_state(widget);
    return state == nullptr ? 0 : state->ime_flags;
}

int32_t ALG_CALL algui_rich_text_url_at(alg_widget widget, int32_t pos, int32_t* out_start,
                                        int32_t* out_end) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr) return 0;
    rich_settle(widget, state);
    int32_t s = 0, e = 0;
    if (!rich_url_at(state->doc.text(), pos, &s, &e)) return 0;
    if (out_start != nullptr) *out_start = s;
    if (out_end != nullptr) *out_end = e;
    return 1;
}

int32_t ALG_CALL algui_rich_text_url_count(alg_widget widget) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr) return 0;
    rich_settle(widget, state);
    const std::string_view t = state->doc.text();
    int32_t n = 0;
    size_t i = 0;
    while (i < t.size()) {
        size_t len = 0;
        if (rich_url_starts_at(t, i, &len)) {
            ++n;
            i += len;
            continue;
        }
        const size_t nx = cluster_next(t, i);
        i = nx > i ? nx : i + 1;
    }
    return n;
}

int32_t ALG_CALL algui_rich_text_url_enum(alg_widget widget, int32_t index, int32_t* out_start,
                                         int32_t* out_end) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr || index < 0) return 0;
    rich_settle(widget, state);
    const std::string_view t = state->doc.text();
    int32_t n = 0;
    size_t i = 0;
    while (i < t.size()) {
        size_t len = 0;
        if (rich_url_starts_at(t, i, &len)) {
            if (n == index) {
                if (out_start != nullptr) *out_start = static_cast<int32_t>(i);
                if (out_end != nullptr) *out_end = static_cast<int32_t>(i + len);
                return 1;
            }
            ++n;
            i += len;
            continue;
        }
        const size_t nx = cluster_next(t, i);
        i = nx > i ? nx : i + 1;
    }
    return 0;
}

int32_t ALG_CALL algui_rich_text_a11y_role(alg_widget widget) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr) return ALG_RICH_A11Y_ROLE_TEXT;
    // 只读内容按文本公开，可编辑内容按文档公开。
    return state->readonly ? ALG_RICH_A11Y_ROLE_TEXT : ALG_RICH_A11Y_ROLE_DOCUMENT;
}

int32_t ALG_CALL algui_rich_text_a11y_state(alg_widget widget) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr) return 0;
    int32_t bits = ALG_RICH_A11Y_MULTILINE;      // 本控件恒支持多段
    if (state->readonly == 0) bits |= ALG_RICH_A11Y_EDITABLE;
    if (rich_has_sel(state)) bits |= ALG_RICH_A11Y_HAS_SEL;
    // 从窗口查询实际焦点。
    if (state->focused != 0 && alg_window_focused_widget(alg_widget_window(widget)) == widget) {
        bits |= ALG_RICH_A11Y_FOCUSED;
    }
    if (algui_rich_text_url_count(widget) > 0) bits |= ALG_RICH_A11Y_HAS_URL;
    return bits;
}

int32_t ALG_CALL algui_rich_text_a11y_value(alg_widget widget, char* buf, int32_t cap) {
    RichTextState* state = rich_state(widget);
    if (state == nullptr) {
        if (buf != nullptr && cap > 0) buf[0] = '\0';
        return 0;
    }
    rich_settle(widget, state);
    return state->doc.serialize(buf, cap);      // 缓冲区不足时不写入。
}
