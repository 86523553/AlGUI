#include "rich_text_layout.h"

#include "../shared/utf8.h"

#include <algorithm>

namespace algrich {

namespace {

// CRLF 按一个分隔符处理。
int32_t sep_len_at(std::string_view s, size_t i) {
    if (i >= s.size()) return 0;
    const char c = s[i];
    if (c == '\r') return (i + 1 < s.size() && s[i + 1] == '\n') ? 2 : 1;
    if (c == '\n') return 1;
    return 0;
}

/// 从 q 前进一个字符簇的字节数（至少 1，避免死循环）。
size_t step_at(std::string_view s, size_t q) {
    if (q >= s.size()) return 0;
    const size_t n = cluster_next(s, q);
    return n > q ? n - q : 1;
}

const RichLine kNoLine{};

}  // namespace

const RichLine& RichLayout::line(int32_t i) const {
    if (i < 0 || i >= line_count()) return kNoLine;
    return lines_[static_cast<size_t>(i)];
}

int32_t RichLayout::line_index_at(int32_t pos) const {
    if (lines_.empty()) return 0;
    int32_t idx = 0;
    for (size_t i = 0; i < lines_.size(); ++i) {
        if (lines_[i].start <= pos) idx = static_cast<int32_t>(i);
        else break;
    }
    return idx;
}

int32_t RichLayout::line_index_at_y(float y) const {
    if (lines_.empty()) return 0;
    // 不同行可能具有不同高度。
    int32_t idx = 0;
    for (size_t i = 0; i < lines_.size(); ++i) {
        if (lines_[i].y <= y) idx = static_cast<int32_t>(i);
        else break;
    }
    return idx;
}

float RichLayout::x_at(int32_t pos) const {
    if (lines_.empty() || xs_.empty()) return 0.0f;
    const int32_t li = line_index_at(pos);
    const RichLine& ln = lines_[static_cast<size_t>(li)];
    const LineX& lx = xs_[static_cast<size_t>(li)];
    if (lx.x.empty()) return 0.0f;
    if (pos >= ln.end) return lx.width;          // 行尾（含 EOP）：给行宽
    size_t k = 0;
    for (size_t i = 0; i < lx.byte.size(); ++i) {
        if (lx.byte[i] <= pos) k = i;
        else break;
    }
    return lx.x[k];
}

float RichLayout::y_at(int32_t pos) const {
    if (lines_.empty()) return 0.0f;
    return lines_[static_cast<size_t>(line_index_at(pos))].y;
}

int32_t RichLayout::pos_at(float x, float y) const {
    if (lines_.empty() || xs_.empty()) return 0;
    // 由纵坐标查找视觉行。
    int32_t li = 0;
    for (size_t i = 0; i < lines_.size(); ++i) {
        if (lines_[i].y <= y) li = static_cast<int32_t>(i);
        else break;
    }
    const RichLine& ln = lines_[static_cast<size_t>(li)];
    const LineX& lx = xs_[static_cast<size_t>(li)];
    if (lx.x.empty()) return ln.start;
    if (x <= 0.0f) return ln.start;
    if (x >= lx.width) return ln.end;

    size_t k = 0;
    for (size_t i = 0; i + 1 < lx.x.size(); ++i) {
        if (lx.x[i] <= x) k = i;
        else break;
    }
    const float x0 = lx.x[k];
    const float x1 = (k + 1 < lx.x.size()) ? lx.x[k + 1] : lx.width;
    const float glyph_w = x1 - x0;
    // 按字符中点确定插入符落在左侧还是右侧。
    if (glyph_w > 0.0f && (x - x0) > glyph_w * 0.5f) {
        return (k + 1 < lx.byte.size()) ? lx.byte[k + 1] : ln.end;
    }
    return lx.byte[k];
}

void RichLayout::rebuild(std::string_view text, float avail_width, bool wrap,
                         const MeasureFn& measure, const LineHeightFn& line_height,
                         const MeasureLinesFn& measure_lines, const PrepareFn& prepare,
                         std::span<const RichInlineSize> images) {
    lines_.clear();
    xs_.clear();
    width_ = 0.0f;
    height_ = 0.0f;
    line_h_ = 0.0f;
    valid_ = false;

    // prepare 让"逐簇量宽度"与"逐 run 画字"用同一份排版（见 PrepareFn 的说明）。
    // 包一层是为了所有调用点都自动带上它 —— 漏掉任何一处就会退回"字形画错位"。
    auto M = [&](std::string_view t, size_t byte_at, float max_width, float* w, float* h) {
        if (prepare != nullptr) prepare(t, byte_at);
        measure(t, max_width, w, h);
    };

    const float lh = line_height != nullptr ? line_height() : 0.0f;
    line_h_ = lh > 0.0f ? lh : 1.0f;
    const float max_w = avail_width > 0.0f ? avail_width : 1.0f;
    auto image_at_or_after = [&](size_t at) {
        return std::lower_bound(images.begin(), images.end(), at,
            [](const RichInlineSize& image, size_t offset) {
                return static_cast<size_t>(image.start) < offset;
            });
    };
    auto measure_cluster = [&](size_t at, size_t end, float& width, float& height) {
        const auto image = image_at_or_after(at);
        if (image != images.end() && static_cast<size_t>(image->start) == at) {
            width = image->width;
            height = image->height;
            return true;
        }
        M(text.substr(at, end - at), at, max_w, &width, &height);
        return false;
    };

    // 空文档仍保留一行供插入符定位。
    if (text.empty()) {
        RichLine ln;
        ln.h = ln.text_h = line_h_;
        ln.first_in_para = true;
        lines_.push_back(ln);
        LineX lx;
        lx.byte.push_back(0);
        lx.x.push_back(0.0f);
        xs_.push_back(std::move(lx));
        height_ = line_h_;
        valid_ = true;
        return;
    }

    float y = 0.0f;
    size_t p = 0;
    bool first_in_para = true;
    for (;;) {
        if (p > text.size()) break;

        // 本行的终点
        size_t line_end = text.size();
        int32_t sep = 0;
        float line_w = 0.0f;

        size_t hard = text.size();
        if (wrap) {
            for (size_t q = p; q < text.size(); q += step_at(text, q)) {
                if (sep_len_at(text, q) > 0) { hard = q; break; }
            }
        }
        const auto first_image = image_at_or_after(p);
        const bool mixed = first_image != images.end() &&
                           static_cast<size_t>(first_image->start) < hard;
        if (mixed) {
            line_end = p;
            size_t last_space = p;
            for (size_t r = p; r < hard;) {
                const size_t next = r + step_at(text, r);
                float w = 0.0f, h = 0.0f;
                measure_cluster(r, next, w, h);
                if (wrap && r > p && line_w + w > max_w) {
                    if (last_space > p) line_end = last_space;
                    break;
                }
                line_w += w;
                if (text[r] == ' ' || text[r] == '\t') last_space = next;
                r = line_end = next;
            }
        } else if (!wrap) {
            // 单行模式：整篇一行（\n 当普通字符）。
            M(text, 0, max_w, &line_w, nullptr);
        } else {
            // 按引擎返回的实际行数决定折行位置。
            int32_t nlines = 1;
            float widest = 0.0f;
            bool have_lines = false;
            if (measure_lines != nullptr) {
                have_lines = measure_lines(text.substr(p, hard - p), max_w, &nlines, &widest);
            }
            const bool fits_one_line = have_lines ? (nlines <= 1) : [&] {
                float w0 = 0.0f;
                M(text.substr(p, hard - p), p, max_w, &w0, nullptr);
                return w0 <= max_w;
            }();

            if (fits_one_line) {
                // 这一硬行整个放得下 ⇒ 到硬行末尾（宽度按整行量准）
                line_end = hard;
                M(text.substr(p, hard - p), p, max_w, &line_w, nullptr);
            } else if (have_lines) {
                // 二分查找能够排在同一行的最长前缀，减少引擎测量次数。
                size_t lo = p;      // 已知一行
                size_t hi = hard;   // 已知不止一行
                while (hi > lo + 1) {
                    size_t mid = lo + (hi - lo) / 2;
                    // 对齐到字符簇边界（mid 落在簇内部时往前退）
                    while (mid > p && (static_cast<unsigned char>(text[mid]) & 0xC0u) == 0x80u) {
                        --mid;
                    }
                    if (mid <= lo) { mid = lo + step_at(text, lo); }
                    if (mid >= hi) break;
                    int32_t n = 1;
                    float wd = 0.0f;
                    if (measure_lines(text.substr(p, mid - p), max_w, &n, &wd) && n > 1) {
                        hi = mid;
                    } else {
                        lo = mid;
                    }
                }
                size_t fit = lo;
                if (fit <= p) fit = p + step_at(text, p);   // 至少一个簇，防死循环
                // 从 fit 往回找最近的空白（"空白归上一行"，与引擎断点习惯一致）
                size_t sp = fit;
                while (sp > p && text[sp - 1] != ' ' && text[sp - 1] != '\t') --sp;
                line_end = (sp > p && sp < fit) ? sp : fit;
                // 行宽以引擎整段测量为准，逐簇累加仅用于生成横坐标表。
                M(text.substr(p, line_end - p), p, max_w, &line_w, nullptr);
            } else {
                // 后端未提供行数时，按字符簇累计宽度并回退到空白处。
                size_t last_fit = p;
                size_t last_space = p;
                size_t r = p;
                while (r < hard) {
                    const size_t nxt = r + step_at(text, r);
                    float w = 0.0f;
                    M(text.substr(p, nxt - p), p, max_w, &w, nullptr);
                    if (w > max_w) break;
                    last_fit = nxt;
                    if (text[r] == ' ' || text[r] == '\t') last_space = nxt;
                    r = nxt;
                }
                if (last_space > p && last_space < last_fit) {
                    line_end = last_space;
                } else {
                    line_end = (last_fit > p) ? last_fit : p + step_at(text, p);
                }
                M(text.substr(p, line_end - p), p, max_w, &line_w, nullptr);
            }
        }

        // 硬换行跳过整个分隔符，CRLF 算一次。软换行和单行模式不跳过任何字节。
        sep = 0;
        if (wrap && line_end < text.size()) {
            sep = sep_len_at(text, line_end);
        }
        // 落在文末时 line_end == size ⇒ sep_len_at 给 0，不用特判。

        RichLine ln;
        ln.start = static_cast<int32_t>(p);
        ln.end = static_cast<int32_t>(line_end);
        ln.eop = sep;
        ln.y = y;
        ln.h = ln.text_h = line_h_;
        ln.width = line_w;
        ln.first_in_para = first_in_para;

        // 每个字符簇的横坐标相对于文本起点。
        LineX lx;
        lx.width = line_w;
        if (line_end > p) {
            float acc = 0.0f;
            size_t r = p;
            while (r < line_end) {
                const size_t nxt = (r + step_at(text, r) < line_end) ? r + step_at(text, r) : line_end;
                float w = 0.0f, h = 0.0f;
                bool is_image = false;
                if (mixed) {
                    is_image = measure_cluster(r, nxt, w, h);
                } else {
                    M(text.substr(r, nxt - r), r, max_w, &w, &h);
                }
                ln.h = std::max(ln.h, h);
                if (!is_image) ln.text_h = std::max(ln.text_h, h);
                lx.byte.push_back(static_cast<int32_t>(r));
                lx.x.push_back(acc);
                acc += w;
                r = nxt;
            }
            if (mixed) line_w = acc;
        }
        ln.width = lx.width = line_w;
        lines_.push_back(ln);
        lx.byte.push_back(static_cast<int32_t>(line_end));
        lx.x.push_back(line_w);          // 行尾强制取引擎给的行宽（见上面说明）
        xs_.push_back(std::move(lx));

        width_ = std::max(width_, line_w);
        y += ln.h;
        first_in_para = (sep > 0);

        if (line_end >= text.size()) break;      // 到文末
        p = line_end + static_cast<size_t>(sep);
    }

    height_ = y > 0.0f ? y : line_h_;
    valid_ = true;
}

}  // namespace algrich
