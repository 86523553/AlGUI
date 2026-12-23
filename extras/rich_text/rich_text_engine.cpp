#include "rich_text_engine.h"

#include <algorithm>
#include <cstring>

namespace algrich {

namespace {

// 保留已对齐的位置。位于字符簇内部时取较近的边界，等距时取起点。
size_t snap_cluster(std::string_view s, size_t pos) {
    if (pos == 0) return 0;
    if (pos >= s.size()) return s.size();
    size_t i = 0;
    while (i < s.size()) {
        const size_t next = cluster_next(s, i);
        if (pos == i || pos == next) return pos;      // 已在字符簇边界上
        if (next > pos) {
            return (pos - i) <= (next - pos) ? i : next;
        }
        i = next;
    }
    return i;
}

/// "取字符"时把左端落在簇内部的偏移回退到该簇起点。
size_t floor_cluster(std::string_view s, size_t pos) {
    if (pos == 0) return 0;
    if (pos >= s.size()) return s.size();
    size_t i = 0;
    while (i < s.size()) {
        const size_t next = cluster_next(s, i);
        if (pos == i || pos == next) return pos;
        if (next > pos) return i;
        i = next;
    }
    return i;
}

/// "取字符"时把右端落在簇内部的偏移前进到该簇终点（"碰了这个字就算整个"）。
size_t ceil_cluster(std::string_view s, size_t pos) {
    if (pos == 0) return 0;
    if (pos >= s.size()) return s.size();
    size_t i = 0;
    while (i < s.size()) {
        const size_t next = cluster_next(s, i);
        if (pos == i || pos == next) return pos;
        if (next > pos) return next;
        i = next;
    }
    return i;
}

// 将非空操作区间向外扩展到字符簇边界。
bool clamp_char_range(std::string_view s, int32_t* a, int32_t* b) {
    const int32_t n = static_cast<int32_t>(s.size());
    int32_t lo = *a;
    int32_t hi = *b;
    if (lo > hi) std::swap(lo, hi);
    lo = (lo <= 0) ? 0 : (lo >= n ? n : static_cast<int32_t>(floor_cluster(s, static_cast<size_t>(lo))));
    hi = (hi <= 0) ? 0 : (hi >= n ? n : static_cast<int32_t>(ceil_cluster(s, static_cast<size_t>(hi))));
    if (hi < lo) std::swap(hi, lo);
    *a = lo;
    *b = hi;
    return lo < hi;
}

// 定位到前一个字符簇的起点。
size_t prev_cluster(std::string_view s, size_t pos) {
    if (pos == 0) return 0;
    if (pos > s.size()) pos = s.size();
    size_t j = pos - 1;
    while (j > 0 && (static_cast<unsigned char>(s[j]) & 0xC0u) == 0x80u) --j;
    return j;
}

// 识别 CR、LF 和 CRLF 三种换行。
int32_t line_sep_len_at(std::string_view s, size_t i) {
    if (i >= s.size()) return 0;
    const char c = s[i];
    if (c == '\r') return (i + 1 < s.size() && s[i + 1] == '\n') ? 2 : 1;
    if (c == '\n') return 1;
    return 0;
}

/// 扫一遍文本，列出所有段落起点，包括换行符后的空段。
/// fallback_format 给"旧划分里找不到对应起点"的新段落打底（于是"在段落中间
/// 按回车"新段落会继承原段落的格式）。
void scan_paragraphs(std::string_view text, int32_t fallback_format,
                     const std::vector<RichParaRun>& old_runs, std::vector<RichParaRun>* out) {
    out->clear();
    out->push_back(RichParaRun{0, old_runs.empty() ? fallback_format : old_runs.front().format});
    size_t next = 0;
    size_t p = 0;
    while (p < text.size()) {
        const int32_t sep = line_sep_len_at(text, p);
        if (sep == 0) { ++p; continue; }
        p += static_cast<size_t>(sep);
        const int32_t start = static_cast<int32_t>(p);
        while (next < old_runs.size() && old_runs[next].start < start) ++next;
        const int32_t fmt = next < old_runs.size() && old_runs[next].start == start
                                ? old_runs[next].format : fallback_format;
        out->push_back(RichParaRun{start, fmt});
    }
}

}  // namespace

// 构造：立起"至少一项"的不变式

RichDoc::RichDoc() {
    formats_.push_back(RichFormat{});            // formats_[0] = 默认格式
    runs_.push_back(RichFormatRun{0, 0});        // runs_[0].start == 0
    para_formats_.push_back(RichParaFormat{});
    para_runs_.push_back(RichParaRun{0, 0});
}

// 基本夹取

int32_t RichDoc::clamp(int32_t pos) const {
    if (pos <= 0) return 0;
    if (pos >= size()) return size();
    // clamp_caret 是"回退到簇边界"，对已经合法的位置幂等 ⇒ 可以无条件调。
    return static_cast<int32_t>(clamp_caret(text_, static_cast<size_t>(pos)));
}

/// 字符操作区间用的端点夹取（左端回退、右端前进，非空区间不塌）。
/// 见 clamp_char_range 的说明 —— 它与 clamp()（光标式，只回退）不是一回事。
bool RichDoc::clamp_range(int32_t* a, int32_t* b) const {
    return clamp_char_range(text_, a, b);
}

int32_t RichDoc::run_index_at(int32_t pos) const {
    if (runs_.empty()) return 0;
    int32_t idx = 0;
    for (size_t i = 0; i < runs_.size(); ++i) {
        if (runs_[i].start <= pos) idx = static_cast<int32_t>(i);
        else break;
    }
    return idx;
}

int32_t RichDoc::format_index_at(int32_t pos) const {
    if (runs_.empty()) return 0;
    return runs_[static_cast<size_t>(run_index_at(pos))].format;
}

int32_t RichDoc::para_run_index_at(int32_t pos) const {
    if (para_runs_.empty()) return 0;
    int32_t idx = 0;
    for (size_t i = 0; i < para_runs_.size(); ++i) {
        if (para_runs_[i].start <= pos) idx = static_cast<int32_t>(i);
        else break;
    }
    return idx;
}

int32_t RichDoc::para_format_index_at(int32_t pos) const {
    if (para_runs_.empty()) return 0;
    return para_runs_[static_cast<size_t>(para_run_index_at(pos))].format;
}

// 格式池

int32_t RichDoc::intern_format(const RichFormat& f) {
    for (size_t i = 0; i < formats_.size(); ++i) {
        if (formats_[i] == f) return static_cast<int32_t>(i);
    }
    formats_.push_back(f);
    return static_cast<int32_t>(formats_.size()) - 1;
}

void RichDoc::compact_formats() {
    if (formats_.empty()) formats_.push_back(RichFormat{});
    const std::vector<RichFormat> old = formats_;   // 取副本：下面要边读边重建
    std::vector<RichFormat> fresh;
    fresh.push_back(old[0]);                        // formats_[0] 恒为默认格式
    std::vector<int32_t> index(1, 0);               // 旧下标 → 新下标
    for (size_t i = 1; i < old.size(); ++i) {
        int32_t mapped = -1;
        for (size_t j = 0; j < fresh.size(); ++j) {
            if (fresh[j] == old[i]) { mapped = static_cast<int32_t>(j); break; }
        }
        if (mapped < 0) {
            fresh.push_back(old[i]);
            mapped = static_cast<int32_t>(fresh.size()) - 1;
        }
        index.push_back(mapped);
    }
    for (RichFormatRun& r : runs_) {
        const int32_t fi = r.format;
        r.format = (fi >= 0 && fi < static_cast<int32_t>(index.size())) ? index[fi] : 0;
    }
    formats_.swap(fresh);
}

// 字符 run 的结构维护

void RichDoc::normalize_runs() {
    if (runs_.empty()) {
        runs_.assign(1, RichFormatRun{0, 0});
        return;
    }
    std::vector<RichFormatRun> fresh;
    fresh.reserve(runs_.size());
    fresh.push_back(runs_[0]);
    fresh[0].start = 0;
    for (size_t i = 1; i < runs_.size(); ++i) {
        if (runs_[i].format == fresh.back().format) continue;   // 合并相邻同格式
        if (runs_[i].start <= fresh.back().start) continue;     // 保险：起点必须严格递增
        fresh.push_back(runs_[i]);
    }
    runs_.swap(fresh);
}

// decompose_at：把一个位置两侧的"同格式段"分解出来

void RichDoc::decompose_at(int32_t pos, int32_t* left_start, int32_t* right_end) {
    const int32_t at = clamp(pos);
    if (text_.empty()) {
        if (left_start != nullptr) *left_start = 0;
        if (right_end != nullptr) *right_end = 0;
        return;
    }
    // 插入点两侧可能属于不同的格式段，需分别读取对应的格式。
    const int32_t left_probe =
        (at > 0) ? static_cast<int32_t>(prev_cluster(text_, static_cast<size_t>(at))) : at;

    // 左边：从 at 往回，只要格式 == 左格式就继续（ls = 左段的起点）。
    int32_t ls = at;
    if (at > 0) {
        const int32_t lf = format_index_at(left_probe);
        while (ls > 0) {
            const int32_t prev = static_cast<int32_t>(prev_cluster(text_, static_cast<size_t>(ls)));
            if (prev == ls) break;
            if (format_index_at(prev) != lf) break;
            ls = prev;
        }
    }

    int32_t re = at;
    if (at < size()) {
        const int32_t rf = format_index_at(at);
        while (re < size()) {
            if (format_index_at(re) != rf) break;
            const int32_t nxt = static_cast<int32_t>(cluster_next(text_, static_cast<size_t>(re)));
            if (nxt <= re) break;
            re = nxt;
        }
    }
    if (re > size()) re = size();
    if (left_start != nullptr) *left_start = ls;
    if (right_end != nullptr) *right_end = re;
}

// 段落 run

void RichDoc::rebuild_para_runs_keeping(int32_t anchor_old) {
    if (para_runs_.empty()) para_runs_.assign(1, RichParaRun{0, 0});
    // 新段落继承锚点所在段落的格式。
    const int32_t anchor_format = para_format_index_at(anchor_old);
    std::vector<RichParaRun> fresh;
    const std::vector<RichParaRun> old = para_runs_;   // 取副本：scan 要读旧划分
    scan_paragraphs(text_, anchor_format, old, &fresh);
    para_runs_.swap(fresh);
    if (para_formats_.empty()) para_formats_.push_back(RichParaFormat{});
    for (RichParaRun& r : para_runs_) {
        if (r.format < 0 || r.format >= static_cast<int32_t>(para_formats_.size())) r.format = 0;
    }
}

void RichDoc::rebuild_para_runs() { rebuild_para_runs_keeping(0); }

// 文本动词

bool RichDoc::assign(std::string_view utf8, bool reset_format) {
    if (!reset_format && utf8.size() == text_.size() &&
        std::memcmp(text_.data(), utf8.data(), utf8.size()) == 0) {
        return false;
    }
    text_.assign(utf8.data(), utf8.size());
    images_.clear();
    // 整体替换文本会清除原来的局部格式。
    const RichFormat def = formats_.empty() ? RichFormat{} : formats_[0];
    const RichParaFormat pdef = para_formats_.empty() ? RichParaFormat{} : para_formats_[0];
    formats_.assign(1, def);
    runs_.assign(1, RichFormatRun{0, 0});
    para_formats_.assign(1, pdef);
    para_runs_.clear();
    rebuild_para_runs();
    on_changed();
    return true;
}

int32_t RichDoc::insert(int32_t pos, std::string_view utf8) {
    return replace(pos, pos, utf8);
}

int32_t RichDoc::erase(int32_t from, int32_t to) {
    if (!clamp_range(&from, &to) || from == to) return 0;
    replace_bytes(from, to, {});
    return to - from;
}

int32_t RichDoc::replace(int32_t from, int32_t to, std::string_view utf8) {
    if (from == to) {
        from = to = clamp(from);
    } else {
        clamp_range(&from, &to);
    }
    return replace_bytes(from, to, utf8);
}

int32_t RichDoc::replace_bytes(int32_t from, int32_t to, std::string_view utf8,
                               const RichFormat* insertion_format) {
    if (from == to && utf8.empty()) return 0;
    const int32_t added = static_cast<int32_t>(utf8.size());
    const int32_t delta = added - (to - from);
    const int32_t probe = from == to && from > 0 ? from - 1 : from;
    const int32_t inserted = insertion_format ? intern_format(*insertion_format)
                                               : format_index_at(probe);
    std::vector<RichFormatRun> runs;
    runs.reserve(runs_.size() + 2);
    for (const RichFormatRun& run : runs_) {
        if (run.start >= from) break;
        runs.push_back(run);
    }
    if (added > 0) runs.push_back({from, inserted});
    if (to < size()) runs.push_back({from + added, format_index_at(to)});
    for (const RichFormatRun& run : runs_) {
        if (run.start > to) runs.push_back({run.start + delta, run.format});
    }

    const int32_t paragraph_format = para_format_index_at(from);
    std::vector<RichParaRun> paragraph_positions;
    paragraph_positions.reserve(para_runs_.size());
    for (const RichParaRun& run : para_runs_) {
        if (run.start <= from) paragraph_positions.push_back(run);
        else if (run.start > to) paragraph_positions.push_back({run.start + delta, run.format});
    }

    text_.replace(static_cast<size_t>(from), static_cast<size_t>(to - from), utf8);
    std::erase_if(images_, [from, to](const RichImageRun& run) {
        return run.start >= from && run.start < to;
    });
    for (RichImageRun& run : images_) {
        if (run.start >= to) run.start += delta;
    }
    runs_.swap(runs);
    normalize_runs();
    scan_paragraphs(text_, paragraph_format, paragraph_positions, &para_runs_);
    on_changed();
    return added;
}

void RichDoc::set_inline_image(int32_t pos, std::shared_ptr<const RichImage> image) {
    if (!image || pos < 0 || pos > size() ||
        std::string_view(text_).substr(static_cast<size_t>(pos), kInlineObject.size()) != kInlineObject) return;
    auto it = std::lower_bound(images_.begin(), images_.end(), pos,
                               [](const RichImageRun& run, int32_t at) { return run.start < at; });
    if (it != images_.end() && it->start == pos) it->image = std::move(image);
    else images_.insert(it, {pos, std::move(image)});
    on_changed();
}

// 格式动词

const RichFormat& RichDoc::format_at(int32_t pos) const {
    return formats_[static_cast<size_t>(format_index_at(clamp(pos)))];
}

bool RichDoc::set_format(int32_t from, int32_t to, const RichFormatPatch& patch) {
    if (from == to || !clamp_range(&from, &to)) return false;
    return set_format_bytes(from, to, patch);
}

bool RichDoc::set_format_bytes(int32_t a, int32_t b, const RichFormatPatch& patch) {
    if (a >= b || patch.empty()) return false;
    // Rebuild the format runs with boundaries at both ends of the selection.
    std::vector<RichFormatRun> fresh;
    fresh.reserve(runs_.size() + 2);
    bool changed = false;
    for (size_t i = 0; i < runs_.size(); ++i) {
        const int32_t rs = runs_[i].start;
        const int32_t re = (i + 1 < runs_.size()) ? runs_[i + 1].start : size();
        const int32_t base_fmt = runs_[i].format;
        if (re <= rs) continue;

        // 本 run 被 a/b 切成的段边界（升序、去重、只保留落在 (rs,re) 内的）
        int32_t cut[4] = {rs, re, rs, re};
        int32_t ncut = 2;
        if (a > rs && a < re) cut[ncut++] = a;
        if (b > rs && b < re) cut[ncut++] = b;
        std::sort(cut, cut + ncut);

        for (int32_t k = 0; k + 1 < ncut; ++k) {
            const int32_t seg_start = cut[k];
            const int32_t seg_end = cut[k + 1];
            if (seg_start >= seg_end) continue;
            int32_t fmt = base_fmt;
            if (seg_start >= a && seg_start < b) {
                RichFormat f = formats_[static_cast<size_t>(base_fmt)];
                patch.apply_to(f);
                fmt = intern_format(f);
                // 仅在格式池下标改变后标记文档已修改。
                if (fmt != base_fmt) changed = true;
            }
            fresh.push_back(RichFormatRun{seg_start, fmt});
        }
    }
    if (!changed) {
        // 格式没有变化时保留原有段边界。
        return false;
    }
    runs_.swap(fresh);
    normalize_runs();
    compact_formats();
    on_changed();
    return true;
}

void RichDoc::set_default_format(const RichFormatPatch& patch) {
    if (patch.empty() || formats_.empty()) return;
    RichFormat f = formats_[0];
    patch.apply_to(f);
    if (f == formats_[0]) return;
    formats_[0] = f;
    on_changed();
}

void RichDoc::run_range(int32_t index, int32_t* start, int32_t* end) const {
    if (index < 0 || index >= run_count()) {
        if (start != nullptr) *start = 0;
        if (end != nullptr) *end = 0;
        return;
    }
    if (start != nullptr) *start = runs_[static_cast<size_t>(index)].start;
    if (end != nullptr) {
        *end = (index + 1 < run_count()) ? runs_[static_cast<size_t>(index) + 1].start : size();
    }
}

const RichFormat& RichDoc::run_format(int32_t index) const {
    if (index < 0 || index >= run_count()) return formats_[0];
    const int32_t fi = runs_[static_cast<size_t>(index)].format;
    return formats_[(fi >= 0 && fi < static_cast<int32_t>(formats_.size()))
                        ? static_cast<size_t>(fi) : 0u];
}

void RichDoc::on_changed() {
    ++revision;
    if (runs_.empty()) runs_.assign(1, RichFormatRun{0, 0});
    if (formats_.empty()) formats_.push_back(RichFormat{});
    if (para_runs_.empty()) para_runs_.assign(1, RichParaRun{0, 0});
    if (para_formats_.empty()) para_formats_.push_back(RichParaFormat{});
}

// 段落

void RichDoc::para_range_at(int32_t pos, int32_t* start, int32_t* end) const {
    const int32_t at = clamp(pos);
    int32_t s = 0;
    int32_t e = size();
    size_t p = 0;
    while (p < text_.size()) {
        const int32_t sep = line_sep_len_at(text_, p);
        if (sep == 0) { ++p; continue; }
        const int32_t after = static_cast<int32_t>(p) + sep;
        if (after > at) { e = static_cast<int32_t>(p); break; }
        s = after;
        p += static_cast<size_t>(sep);
    }
    if (start != nullptr) *start = s;
    if (end != nullptr) *end = e;
}

const RichParaFormat& RichDoc::para_format_at(int32_t pos) const {
    const int32_t fi = para_format_index_at(clamp(pos));
    return para_formats_[(fi >= 0 && fi < static_cast<int32_t>(para_formats_.size()))
                             ? static_cast<size_t>(fi) : 0u];
}

bool RichDoc::set_para_format(int32_t from, int32_t to, const RichParaFormatPatch& patch) {
    if (patch.empty()) return false;
    int32_t a = from, b = to;
    if (a > b) std::swap(a, b);
    if (a != b) {
        // 段落格式按整段生效，端点在字内部时扩到整个字即可（段界由下面补 run 边界保证）
        if (!clamp_range(&a, &b)) {
            a = static_cast<int32_t>(floor_cluster(text_, static_cast<size_t>(a)));
            b = static_cast<int32_t>(ceil_cluster(text_, static_cast<size_t>(b)));
        }
    }
    bool changed = false;
    const int32_t first = para_run_index_at(a);
    const int32_t last = para_run_index_at(a == b ? a : b - 1);
    for (int32_t i = first; i <= last; ++i) {
        RichParaRun& run = para_runs_[static_cast<size_t>(i)];
        RichParaFormat format = para_formats_[static_cast<size_t>(run.format)];
        patch.apply_to(format);
        if (format == para_formats_[static_cast<size_t>(run.format)]) continue;
        const auto it = std::find(para_formats_.begin(), para_formats_.end(), format);
        run.format = static_cast<int32_t>(it - para_formats_.begin());
        if (it == para_formats_.end()) para_formats_.push_back(format);
        changed = true;
    }
    if (!changed) return false;
    on_changed();
    return true;
}

void RichDoc::set_default_para_format(const RichParaFormatPatch& patch) {
    if (patch.empty()) return;
    if (para_formats_.empty()) para_formats_.push_back(RichParaFormat{});
    RichParaFormat f = para_formats_[0];
    patch.apply_to(f);
    if (f == para_formats_[0]) return;
    para_formats_[0] = f;
    on_changed();
}

// 序列化

int32_t RichDoc::serialize(char* buf, int32_t cap) const {
    const int32_t need = size();
    if (buf == nullptr || cap <= need) return need;
    if (need > 0) std::memcpy(buf, text_.data(), static_cast<size_t>(need));
    buf[need] = '\0';
    return need;
}

// 文本变动时重新扫描段落边界。

}  // namespace algrich
