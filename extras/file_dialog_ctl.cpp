#include <algui/algui.h>
#include <algui/algui_extras.h>

#include "extras_components.h"
#include "shared/abi_size.h"
#include "shared/surface_color.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <new>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace fs = std::filesystem;

constexpr uint32_t kFileDlgMagic  = 0x46494C44u; // 'FILD'
constexpr uint32_t kEditFileMagic = 0x4544464Cu; // 'EDFL'

constexpr int32_t kFileDlgDefW       = 660;
constexpr int32_t kFileDlgDefH       = 440;
constexpr int32_t kFileDlgNoPlacesW  = 560;
constexpr float   kDlgFontSize       = 12.0f;
constexpr float   kEditFileBtnW      = 26.0f;

constexpr alg_color kClassicFace{236, 233, 216, 255};
constexpr alg_color kClassicBorder{160, 160, 160, 255};
constexpr alg_color kClassicText{24, 24, 24, 255};

// UTF-8 与文件系统路径之间的转换。

fs::path path_from_utf8(std::string_view s) {
    if (s.empty()) return {};
    std::u8string u8(reinterpret_cast<const char8_t*>(s.data()), s.size());
    return fs::path(u8);
}

std::string path_to_utf8(const fs::path& p) {
    const std::u8string u8 = p.u8string();
    return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
}

std::string normalize_dir_utf8(const fs::path& raw) {
    std::error_code ec;
    fs::path p = raw;
    if (!p.empty() && p.is_relative()) {
        fs::path abs_p = fs::absolute(p, ec);
        if (!ec && !abs_p.empty()) p = abs_p;
    }
    p = p.lexically_normal();
    std::string s = path_to_utf8(p);
    while (s.size() > 1 && (s.back() == '\\' || s.back() == '/')) {
        if (s.size() == 3 && s[1] == ':') break; // 保留 "C:\"
        s.pop_back();
    }
    return s;
}

char ascii_lower(char c) {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

std::string ascii_lower_str(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) out.push_back(ascii_lower(c));
    return out;
}

std::string trim_ascii(std::string_view s) {
    size_t b = 0;
    size_t e = s.size();
    while (b < e && (s[b] == ' ' || s[b] == '\t' || s[b] == '\r' || s[b] == '\n')) ++b;
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r' || s[e - 1] == '\n')) --e;
    return std::string(s.substr(b, e - b));
}

bool paths_equal_norm(const std::string& a, const std::string& b) {
#ifdef _WIN32
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        char ca = a[i] == '/' ? '\\' : ascii_lower(a[i]);
        char cb = b[i] == '/' ? '\\' : ascii_lower(b[i]);
        if (ca != cb) return false;
    }
    return true;
#else
    return a == b;
#endif
}

int32_t copy_str_out(const std::string& src, char* buf, int32_t cap) {
    const int32_t n = static_cast<int32_t>(src.size());
    if (buf != nullptr && cap > 0) {
        const int32_t take = n < (cap - 1) ? n : (cap - 1);
        if (take > 0) std::memcpy(buf, src.data(), static_cast<size_t>(take));
        buf[take] = '\0';
    }
    return n;
}

void copy_fixed_buf(char* dst, size_t cap, std::string_view src) {
    if (dst == nullptr || cap == 0) return;
    const size_t take = src.size() < (cap - 1) ? src.size() : (cap - 1);
    if (take > 0) std::memcpy(dst, src.data(), take);
    dst[take] = '\0';
}

size_t utf8_next(std::string_view s, size_t i) {
    if (i >= s.size()) return s.size();
    const unsigned char c = static_cast<unsigned char>(s[i]);
    if (c < 0x80u) return i + 1;
    if ((c & 0xE0u) == 0xC0u) return std::min(s.size(), i + 2);
    if ((c & 0xF0u) == 0xE0u) return std::min(s.size(), i + 3);
    if ((c & 0xF8u) == 0xF0u) return std::min(s.size(), i + 4);
    return i + 1;
}

/// 单模式通配匹配（'*' 匹配任意串，'?' 匹配单个 UTF-8 码点，ASCII 大小写不敏感）
bool glob_match_single(std::string_view text, std::string_view pat) {
    if (pat.empty() || pat == "*" || pat == "*.*") return true;
    size_t ti = 0;
    size_t pi = 0;
    size_t star_pi = std::string_view::npos;
    size_t star_ti = 0;
    while (ti < text.size()) {
        if (pi < pat.size() && pat[pi] == '*') {
            star_pi = pi++;
            star_ti = ti;
        } else if (pi < pat.size() && pat[pi] == '?') {
            ++pi;
            ti = utf8_next(text, ti);
        } else if (pi < pat.size() && ascii_lower(pat[pi]) == ascii_lower(text[ti])) {
            ++pi;
            ++ti;
        } else if (star_pi != std::string_view::npos) {
            pi = star_pi + 1;
            star_ti = utf8_next(text, star_ti);
            ti = star_ti;
        } else {
            return false;
        }
    }
    while (pi < pat.size() && pat[pi] == '*') ++pi;
    return pi == pat.size();
}

bool pattern_match_multi(std::string_view filename, std::string_view pattern) {
    if (pattern.empty()) return true;
    size_t pos = 0;
    bool any_token = false;
    while (pos <= pattern.size()) {
        size_t semi = pattern.find(';', pos);
        if (semi == std::string_view::npos) semi = pattern.size();
        const std::string tok = trim_ascii(pattern.substr(pos, semi - pos));
        if (!tok.empty()) {
            any_token = true;
            if (glob_match_single(filename, tok)) return true;
        }
        if (semi == pattern.size()) break;
        pos = semi + 1;
    }
    return !any_token;
}

// 从筛选模式中提取第一个具体扩展名。
std::string first_concrete_ext(std::string_view pattern) {
    size_t pos = 0;
    while (pos <= pattern.size()) {
        size_t semi = pattern.find(';', pos);
        if (semi == std::string_view::npos) semi = pattern.size();
        const std::string tok = trim_ascii(pattern.substr(pos, semi - pos));
        const size_t dot = tok.rfind('.');
        if (dot != std::string::npos && dot + 1 < tok.size()) {
            const std::string ext = tok.substr(dot + 1);
            if (ext.find('*') == std::string::npos && ext.find('?') == std::string::npos) {
                return ext;
            }
        }
        if (semi == pattern.size()) break;
        pos = semi + 1;
    }
    return {};
}

std::string format_size_utf8(uintmax_t bytes) {
    char buf[48];
    if (bytes < 1024u) {
        std::snprintf(buf, sizeof(buf), "%llu B", static_cast<unsigned long long>(bytes));
    } else if (bytes < 1024u * 1024u) {
        std::snprintf(buf, sizeof(buf), "%.1f KB", static_cast<double>(bytes) / 1024.0);
    } else if (bytes < 1024ull * 1024ull * 1024ull) {
        std::snprintf(buf, sizeof(buf), "%.1f MB",
                      static_cast<double>(bytes) / (1024.0 * 1024.0));
    } else {
        std::snprintf(buf, sizeof(buf), "%.2f GB",
                      static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0));
    }
    return std::string(buf);
}

std::string format_mtime_utf8(fs::file_time_type ft) {
    using sys_clock = std::chrono::system_clock;
    const auto sctp = std::chrono::time_point_cast<sys_clock::duration>(
        ft - fs::file_time_type::clock::now() + sys_clock::now());
    const std::time_t tt = sys_clock::to_time_t(sctp);
    std::tm tm_val{};
#ifdef _WIN32
    if (localtime_s(&tm_val, &tt) != 0) return {};
#else
    if (localtime_r(&tt, &tm_val) == nullptr) return {};
#endif
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d",
                  tm_val.tm_year + 1900, tm_val.tm_mon + 1, tm_val.tm_mday,
                  tm_val.tm_hour, tm_val.tm_min);
    return std::string(buf);
}

fs::path home_directory() {
#ifdef _WIN32
    wchar_t* val = nullptr;
    size_t len = 0;
    if (_wdupenv_s(&val, &len, L"USERPROFILE") == 0 && val != nullptr) {
        fs::path p(val);
        std::free(val);
        return p;
    }
    if (val != nullptr) std::free(val);
#else
    if (const char* env = std::getenv("HOME")) {
        if (env[0] != '\0') return path_from_utf8(env);
    }
#endif
    std::error_code ec;
    return fs::current_path(ec);
}

// 颜色小工具

bool color_eq(alg_color a, alg_color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

alg_color color_mix(alg_color a, alg_color b, float t) {
    const float k = std::clamp(t, 0.0f, 1.0f);
    auto ch = [k](uint8_t x, uint8_t y) {
        return static_cast<uint8_t>(static_cast<float>(x) +
                                    (static_cast<float>(y) - static_cast<float>(x)) * k + 0.5f);
    };
    return {ch(a.r, b.r), ch(a.g, b.g), ch(a.b, b.b), ch(a.a, b.a)};
}

// 内置 16×16 透明 RGBA PNG 图标生成器（零外部文件依赖）

struct MiniIconBmp {
    static constexpr int W = 16;
    static constexpr int H = 16;
    unsigned char rgba[W * H * 4]{};

    void px(int x, int y, alg_color c) {
        if (x < 0 || x >= W || y < 0 || y >= H) return;
        const int off = (y * W + x) * 4;
        rgba[off + 0] = c.r;
        rgba[off + 1] = c.g;
        rgba[off + 2] = c.b;
        rgba[off + 3] = c.a;
    }
    void hline(int x0, int x1, int y, alg_color c) {
        for (int x = x0; x <= x1; ++x) px(x, y, c);
    }
    void vline(int x, int y0, int y1, alg_color c) {
        for (int y = y0; y <= y1; ++y) px(x, y, c);
    }
    void rect(int x0, int y0, int x1, int y1, alg_color c) {
        hline(x0, x1, y0, c);
        hline(x0, x1, y1, c);
        vline(x0, y0, y1, c);
        vline(x1, y0, y1, c);
    }
    void fill(int x0, int y0, int x1, int y1, alg_color c) {
        for (int y = y0; y <= y1; ++y) hline(x0, x1, y, c);
    }

    alg_image build(alg_engine engine) const {
        if (engine == 0) return 0;
        auto push_be32 = [](std::vector<unsigned char>& v, uint32_t x) {
            v.push_back(static_cast<unsigned char>((x >> 24) & 0xFFu));
            v.push_back(static_cast<unsigned char>((x >> 16) & 0xFFu));
            v.push_back(static_cast<unsigned char>((x >> 8) & 0xFFu));
            v.push_back(static_cast<unsigned char>(x & 0xFFu));
        };
        auto crc32 = [](const unsigned char* p, size_t n) -> uint32_t {
            uint32_t c = 0xFFFFFFFFu;
            for (size_t i = 0; i < n; ++i) {
                c ^= p[i];
                for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
            }
            return ~c;
        };
        auto chunk = [&](std::vector<unsigned char>& out, const char tag[4],
                         const unsigned char* data, size_t len) {
            push_be32(out, static_cast<uint32_t>(len));
            const size_t start = out.size();
            out.insert(out.end(), tag, tag + 4);
            if (len > 0) out.insert(out.end(), data, data + len);
            push_be32(out, crc32(out.data() + start, 4 + len));
        };

        std::vector<unsigned char> png;
        png.reserve(1200);
        static constexpr unsigned char kSig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
        png.insert(png.end(), kSig, kSig + 8);

        std::vector<unsigned char> ihdr;
        push_be32(ihdr, W);
        push_be32(ihdr, H);
        ihdr.insert(ihdr.end(), {8, 6, 0, 0, 0});
        chunk(png, "IHDR", ihdr.data(), ihdr.size());

        std::vector<unsigned char> raw;
        raw.reserve(static_cast<size_t>(H) * (1u + static_cast<size_t>(W) * 4u));
        for (int y = 0; y < H; ++y) {
            raw.push_back(0);
            raw.insert(raw.end(), rgba + y * W * 4, rgba + (y + 1) * W * 4);
        }
        uint32_t s1 = 1, s2 = 0;
        for (unsigned char b : raw) { s1 = (s1 + b) % 65521u; s2 = (s2 + s1) % 65521u; }
        const uint16_t len = static_cast<uint16_t>(raw.size());
        const uint16_t nlen = static_cast<uint16_t>(~len);
        std::vector<unsigned char> z;
        z.reserve(raw.size() + 11);
        z.insert(z.end(), {0x78, 0x01, 0x01,
                           static_cast<unsigned char>(len & 0xFFu),
                           static_cast<unsigned char>(len >> 8),
                           static_cast<unsigned char>(nlen & 0xFFu),
                           static_cast<unsigned char>(nlen >> 8)});
        z.insert(z.end(), raw.begin(), raw.end());
        push_be32(z, (s2 << 16) | s1);
        chunk(png, "IDAT", z.data(), z.size());
        chunk(png, "IEND", nullptr, 0);
        return alg_image_load_memory(engine, png.data(), png.size());
    }
};

enum class FileIconKind : int32_t {
    Folder = 0,
    Code   = 1,
    Text   = 2,
    Image  = 3,
    File   = 4,
    Count  = 5
};

alg_image make_file_icon(alg_engine engine, FileIconKind kind) {
    MiniIconBmp b;
    switch (kind) {
        case FileIconKind::Folder: {
            constexpr alg_color kTab{222, 168, 56, 255};
            constexpr alg_color kBody{244, 198, 88, 255};
            constexpr alg_color kEdge{194, 140, 38, 255};
            b.fill(1, 3, 6, 4, kTab);
            b.fill(1, 5, 14, 13, kBody);
            b.rect(1, 5, 14, 13, kEdge);
            b.hline(1, 6, 3, kEdge);
            b.vline(1, 3, 5, kEdge);
            b.px(7, 4, kEdge);
            b.hline(2, 13, 6, alg_color{255, 224, 132, 255});
            break;
        }
        case FileIconKind::Code: {
            constexpr alg_color kBg{42, 76, 132, 255};
            constexpr alg_color kBd{112, 178, 252, 255};
            constexpr alg_color kSym{214, 236, 255, 255};
            b.fill(3, 1, 12, 14, kBg);
            b.rect(3, 1, 12, 14, kBd);
            b.px(11, 1, alg_color{0, 0, 0, 0});
            b.px(12, 1, alg_color{0, 0, 0, 0});
            b.px(12, 2, alg_color{0, 0, 0, 0});
            b.px(11, 2, kBd);
            b.px(6, 7, kSym); b.px(5, 8, kSym); b.px(6, 9, kSym);
            b.px(9, 7, kSym); b.px(10, 8, kSym); b.px(9, 9, kSym);
            break;
        }
        case FileIconKind::Text: {
            constexpr alg_color kBg{38, 92, 74, 255};
            constexpr alg_color kBd{94, 204, 162, 255};
            constexpr alg_color kLn{208, 244, 228, 255};
            b.fill(3, 1, 12, 14, kBg);
            b.rect(3, 1, 12, 14, kBd);
            b.hline(5, 10, 5, kLn);
            b.hline(5, 10, 8, kLn);
            b.hline(5, 8, 11, kLn);
            break;
        }
        case FileIconKind::Image: {
            constexpr alg_color kBg{78, 56, 132, 255};
            constexpr alg_color kBd{166, 134, 250, 255};
            constexpr alg_color kHi{232, 218, 255, 255};
            b.fill(2, 2, 13, 13, kBg);
            b.rect(2, 2, 13, 13, kBd);
            b.fill(4, 4, 5, 5, alg_color{250, 218, 112, 255});
            for (int y = 8; y <= 11; ++y) {
                b.hline(4, 4 + (y - 7) * 2, y, kHi);
            }
            break;
        }
        case FileIconKind::File:
        default: {
            constexpr alg_color kBg{82, 88, 104, 255};
            constexpr alg_color kBd{176, 184, 202, 255};
            b.fill(3, 1, 12, 14, kBg);
            b.rect(3, 1, 12, 14, kBd);
            b.hline(5, 9, 6, kBd);
            b.hline(5, 10, 9, kBd);
            break;
        }
    }
    return b.build(engine);
}

FileIconKind classify_file_icon(const std::string& ext_lower, bool is_dir) {
    if (is_dir) return FileIconKind::Folder;
    if (ext_lower == "c" || ext_lower == "cc" || ext_lower == "cpp" || ext_lower == "cxx" ||
        ext_lower == "h" || ext_lower == "hpp" || ext_lower == "py" || ext_lower == "js" ||
        ext_lower == "ts" || ext_lower == "rs" || ext_lower == "go" || ext_lower == "java" ||
        ext_lower == "cs" || ext_lower == "e" || ext_lower == "ec") {
        return FileIconKind::Code;
    }
    if (ext_lower == "txt" || ext_lower == "md" || ext_lower == "json" || ext_lower == "xml" ||
        ext_lower == "yaml" || ext_lower == "yml" || ext_lower == "ini" || ext_lower == "cfg" ||
        ext_lower == "csv" || ext_lower == "log" || ext_lower == "cmake") {
        return FileIconKind::Text;
    }
    if (ext_lower == "png" || ext_lower == "jpg" || ext_lower == "jpeg" || ext_lower == "bmp" ||
        ext_lower == "gif" || ext_lower == "webp" || ext_lower == "ico" || ext_lower == "svg") {
        return FileIconKind::Image;
    }
    return FileIconKind::File;
}

// 1. ALGUI_CLASS_FILE_DIALOG（algui.file_dialog）

struct FilterSpec {
    std::string label;
    std::string pattern;
};

struct PlaceEntry {
    std::string label;
    std::string path_utf8;
};

struct LocationEntry {
    std::string display;
    std::string path_utf8;
};

struct DirItem {
    std::string  name;
    std::string  full_path;
    std::string  mtime_str;
    std::string  type_str;
    std::string  size_str;
    uintmax_t    size_bytes = 0;
    bool         is_dir     = false;
    FileIconKind icon_kind  = FileIconKind::File;
};

enum class ConfirmKind : int32_t {
    None      = 0,
    Overwrite = 1,
    Create    = 2,
    Notice    = 3
};

struct FileDialogState {
    uint32_t magic = kFileDlgMagic;

    int32_t     mode = ALGUI_FILE_DLG_OPEN;
    uint32_t    flags = 0;
    std::string title;
    std::string default_ext;
    std::string current_dir;
    std::string custom_wildcard;
    int32_t     filter_index = 0;
    int32_t     view_mode = ALG_LIST_VIEW_REPORT;
    int32_t     finished = 0;
    int32_t     suppress = 0;

    std::vector<FilterSpec>    filters;
    std::vector<PlaceEntry>    places;
    std::vector<LocationEntry> locations;
    std::vector<DirItem>       entries;
    std::vector<std::string>   nav_history;
    int32_t                    nav_index = -1;

    std::vector<std::string>   selected_paths;
    alg_file_dialog_result     result{};

    algui_file_dialog_done_fn  on_done = nullptr;
    void*                      user = nullptr;

    // 内联非阻塞确认 / 提示条状态（覆盖提示、创建提示、路径/文件不存在提示）
    ConfirmKind                confirm_kind = ConfirmKind::None;
    std::string                confirm_text;
    std::string                pending_path;
    uint32_t                   pending_flags = 0;

    // 控件句柄
    alg_widget lbl_title =  0;
    alg_widget lbl_look_in =  0;
    alg_widget cmb_location =  0;
    alg_widget btn_back =  0;
    alg_widget btn_up =  0;
    alg_widget btn_new_folder =  0;
    alg_widget btn_view_mode =  0;

    std::vector<alg_widget> place_btns;
    alg_widget list_view =  0;

    alg_widget lbl_confirm =  0;
    alg_widget btn_confirm_yes =  0;
    alg_widget btn_confirm_no =  0;

    alg_widget lbl_filename =  0;
    alg_widget edit_filename =  0;
    alg_widget lbl_filter =  0;
    alg_widget cmb_filter =  0;
    alg_widget chk_readonly =  0;
    alg_widget btn_ok =  0;
    alg_widget btn_cancel =  0;

    alg_item_model loc_model{};
    alg_item_model filter_model{};
    alg_item_model list_model{};

    alg_image icons[static_cast<int>(FileIconKind::Count)]{};

    float     laid_x = 0, laid_y = 0, laid_w = 0, laid_h = 0;
    int32_t   themed = 0;
    alg_color th_bg{};
    alg_color th_text{};
    alg_color th_border{};
    alg_color th_accent{};
    alg_color th_surface{};
    alg_color th_btn_bg{};
};

FileDialogState* fd_of(alg_widget w) {
    if (w == 0) return 0;
    auto* s = static_cast<FileDialogState*>(alg_widget_user_data(w));
    return (s != nullptr && s->magic == kFileDlgMagic) ? s : nullptr;
}

// 模型回调（零副本对接 ComboBox / ListView）

int32_t ALG_CALL fd_loc_row_count(void* user) {
    auto* s = static_cast<FileDialogState*>(user);
    return s != nullptr ? static_cast<int32_t>(s->locations.size()) : 0;
}
int32_t ALG_CALL fd_loc_cell_text(void* user, int32_t row, int32_t col, char* buf, int32_t cap) {
    (void)col;
    auto* s = static_cast<FileDialogState*>(user);
    if (s == nullptr || row < 0 || row >= static_cast<int32_t>(s->locations.size())) return 0;
    return copy_str_out(s->locations[static_cast<size_t>(row)].display, buf, cap);
}

int32_t ALG_CALL fd_filter_row_count(void* user) {
    auto* s = static_cast<FileDialogState*>(user);
    return s != nullptr ? static_cast<int32_t>(s->filters.size()) : 0;
}
int32_t ALG_CALL fd_filter_cell_text(void* user, int32_t row, int32_t col, char* buf, int32_t cap) {
    (void)col;
    auto* s = static_cast<FileDialogState*>(user);
    if (s == nullptr || row < 0 || row >= static_cast<int32_t>(s->filters.size())) return 0;
    return copy_str_out(s->filters[static_cast<size_t>(row)].label, buf, cap);
}

int32_t ALG_CALL fd_list_row_count(void* user) {
    auto* s = static_cast<FileDialogState*>(user);
    return s != nullptr ? static_cast<int32_t>(s->entries.size()) : 0;
}
int32_t ALG_CALL fd_list_cell_text(void* user, int32_t row, int32_t col, char* buf, int32_t cap) {
    auto* s = static_cast<FileDialogState*>(user);
    if (s == nullptr || row < 0 || row >= static_cast<int32_t>(s->entries.size())) return 0;
    const DirItem& it = s->entries[static_cast<size_t>(row)];
    switch (col) {
        case 0: return copy_str_out(it.name, buf, cap);
        case 1: return copy_str_out(it.mtime_str, buf, cap);
        case 2: return copy_str_out(it.type_str, buf, cap);
        case 3: return copy_str_out(it.size_str, buf, cap);
        default: return 0;
    }
}
alg_image ALG_CALL fd_list_cell_icon(void* user, int32_t row, int32_t col) {
    auto* s = static_cast<FileDialogState*>(user);
    if (s == nullptr || col != 0 || row < 0 || row >= static_cast<int32_t>(s->entries.size())) {
        return 0;
    }
    const int k = static_cast<int>(s->entries[static_cast<size_t>(row)].icon_kind);
    return (k >= 0 && k < static_cast<int>(FileIconKind::Count)) ? s->icons[k] : 0;
}

// 前向声明
void fd_layout(alg_widget self, FileDialogState& s);
void fd_apply_theme(alg_widget self, FileDialogState& s);
bool fd_navigate(alg_widget self, FileDialogState& s, const std::string& dir_utf8, bool record_history);
void fd_refresh_entries(alg_widget self, FileDialogState& s);
void fd_clear_confirm(alg_widget self, FileDialogState& s);
void fd_accept_impl(alg_widget self, FileDialogState& s);
void fd_cancel_impl(alg_widget self, FileDialogState& s);

void fd_parse_filters(FileDialogState& s, const char* filters_utf8) {
    s.filters.clear();
    if (filters_utf8 != nullptr && filters_utf8[0] != '\0') {
        std::string_view sv(filters_utf8);
        std::vector<std::string> parts;
        size_t pos = 0;
        while (pos <= sv.size()) {
            size_t bar = sv.find('|', pos);
            if (bar == std::string_view::npos) bar = sv.size();
            parts.push_back(std::string(sv.substr(pos, bar - pos)));
            if (bar == sv.size()) break;
            pos = bar + 1;
        }
        for (size_t i = 0; i + 1 < parts.size(); i += 2) {
            if (!parts[i].empty()) {
                s.filters.push_back(FilterSpec{parts[i], parts[i + 1].empty() ? "*.*" : parts[i + 1]});
            }
        }
    }
    if (s.filters.empty()) {
        s.filters.push_back(FilterSpec{"所有文件 (*.*)", "*.*"});
    }
    if (s.filter_index < 0 || s.filter_index >= static_cast<int32_t>(s.filters.size())) {
        s.filter_index = 0;
    }
}

void fd_build_places(FileDialogState& s) {
    s.places.clear();
    const fs::path home = home_directory();
    std::error_code ec;
    auto try_add = [&](const char* label, const fs::path& p) {
        if (s.places.size() >= 5) return;
        if (!p.empty() && fs::is_directory(p, ec)) {
            const std::string norm = normalize_dir_utf8(p);
            for (const auto& ex : s.places) {
                if (paths_equal_norm(ex.path_utf8, norm)) return;
            }
            s.places.push_back(PlaceEntry{label, norm});
        }
    };
    try_add("桌面", home / "Desktop");
    try_add("文档", home / "Documents");
    try_add("下载", home / "Downloads");
    try_add("主目录", home);
    fs::path cwd = fs::current_path(ec);
    try_add("当前目录", cwd);
    if (s.places.size() < 5) {
#ifdef _WIN32
        try_add("系统盘", fs::path("C:\\"));
#else
        try_add("根目录", fs::path("/"));
#endif
    }
}

void fd_rebuild_locations(FileDialogState& s) {
    s.locations.clear();
    fs::path cur = path_from_utf8(s.current_dir);
    std::vector<fs::path> chain;
    for (fs::path p = cur; !p.empty(); ) {
        chain.push_back(p);
        fs::path par = p.parent_path();
        if (par == p) break;
        p = par;
    }
    std::reverse(chain.begin(), chain.end());

    int32_t active_idx = 0;
    for (size_t i = 0; i < chain.size(); ++i) {
        const std::string norm = normalize_dir_utf8(chain[i]);
        s.locations.push_back(LocationEntry{norm, norm});
        if (paths_equal_norm(norm, s.current_dir)) {
            active_idx = static_cast<int32_t>(s.locations.size()) - 1;
        }
    }

    // 附加其它本地根驱动器（跨平台 <filesystem> 探测，零平台头文件）
#ifdef _WIN32
    std::error_code ec;
    for (char d = 'C'; d <= 'Z'; ++d) {
        std::string root_str;
        root_str.push_back(d);
        root_str += ":\\";
        fs::path rp(root_str);
        if (fs::exists(rp, ec) && fs::is_directory(rp, ec)) {
            const std::string norm = normalize_dir_utf8(rp);
            bool dup = false;
            for (const auto& loc : s.locations) {
                if (paths_equal_norm(loc.path_utf8, norm)) { dup = true; break; }
            }
            if (!dup) {
                s.locations.push_back(LocationEntry{"本地磁盘 (" + std::string(1, d) + ":)", norm});
            }
        }
    }
#endif

    if (s.cmb_location != 0) {
        s.suppress = 1;
        algui_combo_box_set_model(s.cmb_location, &s.loc_model);
        algui_combo_box_set_selected(s.cmb_location, active_idx);
        s.suppress = 0;
    }
}

const char* fd_view_label(int32_t mode) {
    switch (mode) {
        case ALG_LIST_VIEW_LIST: return "列表";
        case ALG_LIST_VIEW_ICON: return "图标";
        case ALG_LIST_VIEW_TILE: return "平铺";
        case ALG_LIST_VIEW_REPORT:
        default: return "详细";
    }
}

void fd_sync_ok_label(FileDialogState& s) {
    if (s.btn_ok == 0) return;
    if (s.mode == ALGUI_FILE_DLG_FOLDER) {
        alg_widget_set_text(s.btn_ok, "选择文件夹");
        return;
    }
    // 保存时选中目录，将确认按钮改为“打开”。
    if (s.mode == ALGUI_FILE_DLG_SAVE) {
        bool dir_sel = false;
        if (s.list_view != 0) {
            const int32_t row = algui_list_view_selected(s.list_view);
            if (row >= 0 && row < static_cast<int32_t>(s.entries.size()) &&
                s.entries[static_cast<size_t>(row)].is_dir) {
                dir_sel = true;
            }
        }
        alg_widget_set_text(s.btn_ok, dir_sel ? "打开" : "保存");
        return;
    }
    alg_widget_set_text(s.btn_ok, "打开");
}

void fd_sync_nav_buttons(FileDialogState& s) {
    if (s.btn_back != 0) {
        alg_widget_set_enabled(s.btn_back, s.nav_index > 0 ? 1 : 0);
    }
    if (s.btn_up != 0) {
        const fs::path cur = path_from_utf8(s.current_dir);
        const fs::path par = cur.parent_path();
        const int32_t can_up = (!par.empty() && par != cur) ? 1 : 0;
        alg_widget_set_enabled(s.btn_up, can_up);
    }
}

void fd_sync_places_highlight(alg_widget self, FileDialogState& s) {
    (void)self;
    for (size_t i = 0; i < s.place_btns.size() && i < s.places.size(); ++i) {
        const bool active = paths_equal_norm(s.places[i].path_utf8, s.current_dir);
        alg_button_set_checked(s.place_btns[i], active ? 1 : 0);
    }
}

void fd_apply_view_mode(alg_widget self, FileDialogState& s, int32_t mode) {
    const int32_t m = (mode >= ALG_LIST_VIEW_REPORT && mode <= ALG_LIST_VIEW_TILE)
                          ? mode
                          : ALG_LIST_VIEW_REPORT;
    s.view_mode = m;
    if (s.list_view != 0) {
        algui_list_view_set_view_mode(s.list_view, m);
        switch (m) {
            case ALG_LIST_VIEW_REPORT:
                alg_widget_set_style_number(s.list_view, ALGUI_STYLE_LIST_ROW_HEIGHT, 26.0f, ALG_STYLE_ANY_STATE);
                alg_widget_set_style_number(s.list_view, ALGUI_STYLE_LIST_HEADER_HEIGHT, 28.0f, ALG_STYLE_ANY_STATE);
                alg_widget_set_style_number(s.list_view, ALGUI_STYLE_LIST_CELL_PAD, 8.0f, ALG_STYLE_ANY_STATE);
                break;
            case ALG_LIST_VIEW_LIST:
                alg_widget_set_style_number(s.list_view, ALGUI_STYLE_LIST_ROW_HEIGHT, 24.0f, ALG_STYLE_ANY_STATE);
                alg_widget_set_style_number(s.list_view, ALGUI_STYLE_LIST_ICON_SIZE, 16.0f, ALG_STYLE_ANY_STATE);
                alg_widget_set_style_number(s.list_view, ALGUI_STYLE_LIST_CELL_PAD, 8.0f, ALG_STYLE_ANY_STATE);
                break;
            case ALG_LIST_VIEW_ICON:
                alg_widget_set_style_number(s.list_view, ALGUI_STYLE_LIST_TILE_WIDTH, 88.0f, ALG_STYLE_ANY_STATE);
                alg_widget_set_style_number(s.list_view, ALGUI_STYLE_LIST_TILE_HEIGHT, 66.0f, ALG_STYLE_ANY_STATE);
                alg_widget_set_style_number(s.list_view, ALGUI_STYLE_LIST_ICON_SIZE, 26.0f, ALG_STYLE_ANY_STATE);
                alg_widget_set_style_number(s.list_view, ALGUI_STYLE_LIST_ITEM_GAP, 6.0f, ALG_STYLE_ANY_STATE);
                alg_widget_set_style_number(s.list_view, ALGUI_STYLE_LIST_CELL_PAD, 8.0f, ALG_STYLE_ANY_STATE);
                break;
            case ALG_LIST_VIEW_TILE:
                alg_widget_set_style_number(s.list_view, ALGUI_STYLE_LIST_TILE_WIDTH, 176.0f, ALG_STYLE_ANY_STATE);
                alg_widget_set_style_number(s.list_view, ALGUI_STYLE_LIST_TILE_HEIGHT, 32.0f, ALG_STYLE_ANY_STATE);
                alg_widget_set_style_number(s.list_view, ALGUI_STYLE_LIST_ICON_SIZE, 18.0f, ALG_STYLE_ANY_STATE);
                alg_widget_set_style_number(s.list_view, ALGUI_STYLE_LIST_ITEM_GAP, 4.0f, ALG_STYLE_ANY_STATE);
                alg_widget_set_style_number(s.list_view, ALGUI_STYLE_LIST_CELL_PAD, 6.0f, ALG_STYLE_ANY_STATE);
                break;
        }
        alg_widget_invalidate(s.list_view);
    }
    if (s.btn_view_mode != 0) {
        alg_widget_set_text(s.btn_view_mode, fd_view_label(m));
    }
    alg_widget_invalidate(self);
}

void fd_refresh_entries(alg_widget self, FileDialogState& s) {
    s.entries.clear();
    const fs::path dir_path = path_from_utf8(s.current_dir);
    std::string active_pattern = "*.*";
    if (!s.custom_wildcard.empty()) {
        active_pattern = s.custom_wildcard;
    } else if (s.filter_index >= 0 && s.filter_index < static_cast<int32_t>(s.filters.size())) {
        active_pattern = s.filters[static_cast<size_t>(s.filter_index)].pattern;
    }

    std::error_code ec;
    fs::directory_iterator it(dir_path, fs::directory_options::skip_permission_denied, ec);
    if (!ec) {
        for (const fs::directory_entry& de : it) {
            std::error_code item_ec;
            const bool is_dir = de.is_directory(item_ec);
            if (item_ec) continue;
            if (s.mode == ALGUI_FILE_DLG_FOLDER && !is_dir) continue;

            const std::string name = path_to_utf8(de.path().filename());
            if (name.empty()) continue;

            // 文件夹不受文件名筛选限制。
            if (!is_dir && !pattern_match_multi(name, active_pattern)) continue;

            DirItem item;
            item.name = name;
            item.full_path = normalize_dir_utf8(de.path());
            item.is_dir = is_dir;
            if (is_dir) {
                item.type_str = "文件夹";
                item.size_str = "";
                item.icon_kind = FileIconKind::Folder;
            } else {
                std::string ext = path_to_utf8(de.path().extension());
                if (!ext.empty() && ext[0] == '.') ext.erase(ext.begin());
                const std::string ext_lo = ascii_lower_str(ext);
                item.icon_kind = classify_file_icon(ext_lo, false);
                if (ext.empty()) {
                    item.type_str = "文件";
                } else {
                    std::string upper_ext = ext;
                    for (char& ch : upper_ext) {
                        if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
                    }
                    item.type_str = upper_ext + " 文件";
                }
                const uintmax_t sz = de.file_size(item_ec);
                if (!item_ec) {
                    item.size_bytes = sz;
                    item.size_str = format_size_utf8(sz);
                }
            }
            const auto ft = de.last_write_time(item_ec);
            if (!item_ec) item.mtime_str = format_mtime_utf8(ft);
            s.entries.push_back(std::move(item));
        }
    }

    // 文件夹优先，其余按名称排序，忽略 ASCII 大小写。
    std::sort(s.entries.begin(), s.entries.end(), [](const DirItem& a, const DirItem& b) {
        if (a.is_dir != b.is_dir) return a.is_dir > b.is_dir;
        return ascii_lower_str(a.name) < ascii_lower_str(b.name);
    });

    if (s.list_view != 0) {
        algui_list_view_clear_selection(s.list_view);
        algui_list_view_set_model(s.list_view, &s.list_model);
        algui_list_view_notify(s.list_view, 0, static_cast<int32_t>(s.entries.size()));
    }
    fd_sync_ok_label(s);
    alg_widget_invalidate(self);
}

bool fd_navigate(alg_widget self, FileDialogState& s, const std::string& dir_utf8, bool record_history) {
    if (dir_utf8.empty()) return false;
    std::error_code ec;
    fs::path target = path_from_utf8(dir_utf8);
    if (target.is_relative() && !s.current_dir.empty()) {
        target = path_from_utf8(s.current_dir) / target;
    }
    if (!fs::exists(target, ec) || !fs::is_directory(target, ec)) return false;

    const std::string norm = normalize_dir_utf8(target);
    s.current_dir = norm;

    if (record_history) {
        const bool same_cur = (s.nav_index >= 0 &&
                               s.nav_index < static_cast<int32_t>(s.nav_history.size()) &&
                               paths_equal_norm(s.nav_history[static_cast<size_t>(s.nav_index)], norm));
        if (!same_cur) {
            // 后退后进入新目录时清除前进历史。
            if (s.nav_index + 1 < static_cast<int32_t>(s.nav_history.size())) {
                s.nav_history.resize(static_cast<size_t>(s.nav_index + 1));
            }
            s.nav_history.push_back(norm);
            s.nav_index = static_cast<int32_t>(s.nav_history.size()) - 1;
        }
    }

    fd_clear_confirm(self, s);
    fd_rebuild_locations(s);
    fd_sync_nav_buttons(s);
    fd_sync_places_highlight(self, s);
    fd_refresh_entries(self, s);
    return true;
}

void fd_show_confirm(alg_widget self, FileDialogState& s, ConfirmKind kind,
                     const std::string& msg, const std::string& pending_path, uint32_t pending_flags) {
    s.confirm_kind = kind;
    s.confirm_text = msg;
    s.pending_path = pending_path;
    s.pending_flags = pending_flags;
    if (s.lbl_confirm != 0) {
        alg_widget_set_text(s.lbl_confirm, msg.c_str());
        alg_widget_set_visible(s.lbl_confirm, 1);
    }
    const bool is_ask = (kind == ConfirmKind::Overwrite || kind == ConfirmKind::Create);
    if (s.btn_confirm_yes != 0) {
        alg_widget_set_text(s.btn_confirm_yes, kind == ConfirmKind::Overwrite ? "覆盖" : "创建");
        alg_widget_set_visible(s.btn_confirm_yes, is_ask ? 1 : 0);
    }
    if (s.btn_confirm_no != 0) {
        alg_widget_set_text(s.btn_confirm_no, is_ask ? "否" : "知道了");
        alg_widget_set_visible(s.btn_confirm_no, 1);
        alg_widget_set_focus(s.btn_confirm_no);
    }
    fd_layout(self, s);
    alg_widget_invalidate(self);
}

void fd_clear_confirm(alg_widget self, FileDialogState& s) {
    if (s.confirm_kind == ConfirmKind::None) return;
    s.confirm_kind = ConfirmKind::None;
    s.confirm_text.clear();
    s.pending_path.clear();
    s.pending_flags = 0;
    if (s.lbl_confirm != 0) alg_widget_set_visible(s.lbl_confirm, 0);
    if (s.btn_confirm_yes != 0) alg_widget_set_visible(s.btn_confirm_yes, 0);
    if (s.btn_confirm_no != 0) alg_widget_set_visible(s.btn_confirm_no, 0);
    fd_layout(self, s);
    alg_widget_invalidate(self);
}

uint32_t fd_compute_out_flags(const FileDialogState& s, const std::string& final_path) {
    uint32_t out = s.flags & ~(ALG_OFN_READONLY | ALG_OFN_EXTENSIONDIFFERENT);
    if (s.chk_readonly != 0 && alg_widget_is_visible(s.chk_readonly) != 0 &&
        algui_check_box_is_checked(s.chk_readonly) != 0) {
        out |= ALG_OFN_READONLY;
    }
    if (!s.default_ext.empty() && !final_path.empty()) {
        std::string ext = path_to_utf8(path_from_utf8(final_path).extension());
        if (!ext.empty() && ext[0] == '.') ext.erase(ext.begin());
        std::string def = s.default_ext;
        if (!def.empty() && def[0] == '.') def.erase(def.begin());
        if (ascii_lower_str(ext) != ascii_lower_str(def)) {
            out |= ALG_OFN_EXTENSIONDIFFERENT;
        }
    }
    return out;
}

void fd_commit_accept(alg_widget self, FileDialogState& s,
                      const std::vector<std::string>& paths, uint32_t out_flags) {
    if (s.finished != 0) return;
    s.finished = 1;
    s.selected_paths = paths;

    alg_file_dialog_result res{};
    res.struct_size = sizeof(res);
    res.accepted = 1;
    res.flags = out_flags;
    res.filter_index = s.filter_index;
    res.count = static_cast<int32_t>(paths.size());
    if (!paths.empty()) {
        copy_fixed_buf(res.path_utf8, sizeof(res.path_utf8), paths[0]);
        const fs::path p = path_from_utf8(paths[0]);
        std::error_code ec;
        const fs::path dir = fs::is_directory(p, ec) ? p : p.parent_path();
        copy_fixed_buf(res.directory_utf8, sizeof(res.directory_utf8),
                       dir.empty() ? s.current_dir : normalize_dir_utf8(dir));
    } else {
        copy_fixed_buf(res.directory_utf8, sizeof(res.directory_utf8), s.current_dir);
    }
    s.result = res;

    if (s.on_done != nullptr) s.on_done(self, &res, s.user);
    alg_widget parent = alg_widget_parent(self);
    if (parent != 0 && algui_popup_top() == parent) {
        algui_popup_close(parent);
    }
}

void fd_cancel_impl(alg_widget self, FileDialogState& s) {
    if (s.finished != 0) return;
    s.finished = 1;
    s.selected_paths.clear();

    alg_file_dialog_result res{};
    res.struct_size = sizeof(res);
    res.accepted = 0;
    res.flags = s.flags;
    res.filter_index = s.filter_index;
    res.count = 0;
    copy_fixed_buf(res.directory_utf8, sizeof(res.directory_utf8), s.current_dir);
    s.result = res;

    if (s.on_done != nullptr) s.on_done(self, &res, s.user);
    alg_widget parent = alg_widget_parent(self);
    if (parent != 0 && algui_popup_top() == parent) {
        algui_popup_close(parent);
    }
}

/// 解析多选引号列表："a.txt" "b.txt"
bool fd_parse_multi_quoted(const std::string& raw, std::vector<std::string>& out_names) {
    out_names.clear();
    size_t i = 0;
    while (i < raw.size()) {
        while (i < raw.size() && (raw[i] == ' ' || raw[i] == '\t')) ++i;
        if (i >= raw.size()) break;
        if (raw[i] != '"') return false;
        const size_t close = raw.find('"', i + 1);
        if (close == std::string::npos) return false;
        const std::string tok = raw.substr(i + 1, close - i - 1);
        if (!tok.empty()) out_names.push_back(tok);
        i = close + 1;
    }
    return out_names.size() >= 2;
}

void fd_accept_impl(alg_widget self, FileDialogState& s) {
    if (s.finished != 0) return;
    fd_clear_confirm(self, s);

    const std::string raw_in = trim_ascii(
        s.edit_filename != 0 ? alg_widget_get_text(s.edit_filename) : "");
    std::error_code ec;

    // 选择文件夹模式
    if (s.mode == ALGUI_FILE_DLG_FOLDER) {
        fs::path target = path_from_utf8(s.current_dir);
        if (!raw_in.empty()) {
            if (raw_in == "..") {
                algui_file_dialog_go_up(self);
                if (s.edit_filename != 0) alg_widget_set_text(s.edit_filename, "");
                return;
            }
            fs::path cand = path_from_utf8(raw_in);
            if (cand.is_relative()) cand = target / cand;
            target = cand;
        }
        if ((s.flags & ALG_OFN_NOVALIDATE) == 0 && !fs::is_directory(target, ec)) {
            fd_show_confirm(self, s, ConfirmKind::Notice,
                            "目标文件夹不存在，请选择有效目录。", "", 0);
            return;
        }
        const std::string norm = normalize_dir_utf8(target);
        fd_commit_accept(self, s, {norm}, fd_compute_out_flags(s, norm));
        return;
    }

    // 空文件名只刷新列表。
    if (raw_in.empty()) {
        fd_refresh_entries(self, s);
        return;
    }

    // ② 多选解析（ALG_OFN_ALLOWMULTISELECT 且打开模式）
    if (s.mode == ALGUI_FILE_DLG_OPEN && (s.flags & ALG_OFN_ALLOWMULTISELECT) != 0) {
        std::vector<std::string> multi_names;
        if (fd_parse_multi_quoted(raw_in, multi_names)) {
            std::vector<std::string> full_paths;
            const fs::path base = path_from_utf8(s.current_dir);
            const bool need_exist = (s.flags & ALG_OFN_NOVALIDATE) == 0 &&
                                    ((s.flags & (ALG_OFN_FILEMUSTEXIST | ALG_OFN_CREATEPROMPT)) != 0);
            for (const std::string& nm : multi_names) {
                fs::path p = path_from_utf8(nm);
                if (p.is_relative()) p = base / p;
                if (need_exist && (!fs::exists(p, ec) || fs::is_directory(p, ec))) {
                    fd_show_confirm(self, s, ConfirmKind::Notice,
                                    "找不到文件 \"" + nm + "\"，请检查文件名。", "", 0);
                    return;
                }
                full_paths.push_back(normalize_dir_utf8(p));
            }
            const uint32_t out_flags = fd_compute_out_flags(s, full_paths[0]);
            fd_commit_accept(self, s, full_paths, out_flags);
            return;
        }
    }

    // 去除路径外层的双引号。
    std::string text = raw_in;
    bool quoted = false;
    if (text.size() >= 2 && text.front() == '"' && text.back() == '"') {
        quoted = true;
        text = text.substr(1, text.size() - 2);
    }

    // 处理当前目录和上级目录。
    if (text == ".") {
        if (s.edit_filename != 0) alg_widget_set_text(s.edit_filename, "");
        fd_refresh_entries(self, s);
        return;
    }
    if (text == "..") {
        if (s.edit_filename != 0) alg_widget_set_text(s.edit_filename, "");
        algui_file_dialog_go_up(self);
        return;
    }

    // 将通配符作为文件名筛选条件。
    if (!quoted && (text.find('*') != std::string::npos || text.find('?') != std::string::npos)) {
        s.custom_wildcard = text;
        fd_refresh_entries(self, s);
        return;
    }

    // 目标为现有目录时进入该目录。
    fs::path target = path_from_utf8(text);
    if (target.is_relative()) target = path_from_utf8(s.current_dir) / target;
    target = target.lexically_normal();

    if (fs::exists(target, ec) && fs::is_directory(target, ec)) {
        const std::string dir_str = normalize_dir_utf8(target);
        if (s.edit_filename != 0) alg_widget_set_text(s.edit_filename, "");
        fd_navigate(self, s, dir_str, true);
        return;
    }

    // 根据文件类型补齐默认扩展名。
    if (!quoted && !target.has_extension()) {
        std::string filter_ext;
        if (s.filter_index >= 0 && s.filter_index < static_cast<int32_t>(s.filters.size())) {
            filter_ext = first_concrete_ext(s.filters[static_cast<size_t>(s.filter_index)].pattern);
        }
        std::string append_ext = !filter_ext.empty() ? filter_ext : s.default_ext;
        if (!append_ext.empty() && append_ext[0] == '.') append_ext.erase(append_ext.begin());
        if (!append_ext.empty()) {
            fs::path with_ext = target;
            with_ext += path_from_utf8("." + append_ext);
            if (s.mode == ALGUI_FILE_DLG_SAVE) {
                target = with_ext;
            } else {
                // 打开文件时仅在原路径不存在且候选文件存在时补后缀。
                if (!fs::exists(target, ec) && fs::exists(with_ext, ec)) {
                    target = with_ext;
                }
            }
        }
    }

    const std::string norm_path = normalize_dir_utf8(target);
    const uint32_t out_flags = fd_compute_out_flags(s, norm_path);

    // ⑧ 校验与内联确认条（跳过条件：ALG_OFN_NOVALIDATE）
    if ((s.flags & ALG_OFN_NOVALIDATE) == 0) {
        const bool path_must_exist =
            (s.flags & (ALG_OFN_PATHMUSTEXIST | ALG_OFN_FILEMUSTEXIST | ALG_OFN_CREATEPROMPT)) != 0;
        const bool file_must_exist =
            (s.mode == ALGUI_FILE_DLG_OPEN) &&
            ((s.flags & (ALG_OFN_FILEMUSTEXIST | ALG_OFN_CREATEPROMPT)) != 0);

        const fs::path parent_dir = target.parent_path();
        if (path_must_exist && !parent_dir.empty() && !fs::is_directory(parent_dir, ec)) {
            fd_show_confirm(self, s, ConfirmKind::Notice,
                            "目录不存在，请检查路径后重试。", "", 0);
            return;
        }

        const bool file_exists = fs::exists(target, ec) && !fs::is_directory(target, ec);
        if (s.mode == ALGUI_FILE_DLG_OPEN) {
            if (!file_exists) {
                if ((s.flags & ALG_OFN_CREATEPROMPT) != 0) {
                    const std::string nm = path_to_utf8(target.filename());
                    fd_show_confirm(self, s, ConfirmKind::Create,
                                    "文件 \"" + nm + "\" 不存在，是否创建？",
                                    norm_path, out_flags);
                    return;
                }
                if (file_must_exist) {
                    const std::string nm = path_to_utf8(target.filename());
                    fd_show_confirm(self, s, ConfirmKind::Notice,
                                    "找不到文件 \"" + nm + "\"，请检查文件名。", "", 0);
                    return;
                }
            }
        } else if (s.mode == ALGUI_FILE_DLG_SAVE) {
            if (file_exists && (s.flags & ALG_OFN_OVERWRITEPROMPT) != 0) {
                const std::string nm = path_to_utf8(target.filename());
                fd_show_confirm(self, s, ConfirmKind::Overwrite,
                                "文件 \"" + nm + "\" 已存在，是否替换它？",
                                norm_path, out_flags);
                return;
            }
        }
    }

    fd_commit_accept(self, s, {norm_path}, out_flags);
}

// 控件事件回调

void ALG_CALL fd_on_location_change(alg_widget cmb, int32_t id, void* user) {
    (void)cmb;
    alg_widget self = alg_widget_from_user(user);
    FileDialogState* s = fd_of(self);
    if (s == nullptr || s->suppress != 0) return;
    if (id < 0 || id >= static_cast<int32_t>(s->locations.size())) return;
    fd_navigate(self, *s, s->locations[static_cast<size_t>(id)].path_utf8, true);
}

void ALG_CALL fd_on_back_click(alg_widget btn, void* user) {
    (void)btn;
    algui_file_dialog_go_back(alg_widget_from_user(user));
}

void ALG_CALL fd_on_up_click(alg_widget btn, void* user) {
    (void)btn;
    algui_file_dialog_go_up(alg_widget_from_user(user));
}

void ALG_CALL fd_on_new_folder_click(alg_widget btn, void* user) {
    (void)btn;
    alg_widget self = alg_widget_from_user(user);
    FileDialogState* s = fd_of(self);
    if (s == nullptr || s->current_dir.empty()) return;
    const fs::path base = path_from_utf8(s->current_dir);
    std::error_code ec;
    std::string chosen_name;
    fs::path chosen_path;
    for (int i = 1; i < 1000; ++i) {
        chosen_name = (i == 1) ? "新建文件夹" : ("新建文件夹 (" + std::to_string(i) + ")");
        chosen_path = base / path_from_utf8(chosen_name);
        if (!fs::exists(chosen_path, ec)) break;
    }
    if (fs::create_directory(chosen_path, ec)) {
        fd_refresh_entries(self, *s);
        for (int32_t i = 0; i < static_cast<int32_t>(s->entries.size()); ++i) {
            if (s->entries[static_cast<size_t>(i)].name == chosen_name) {
                algui_list_view_set_selected(s->list_view, i);
                algui_list_view_scroll_to_row(s->list_view, i);
                break;
            }
        }
    }
}

void ALG_CALL fd_on_view_mode_click(alg_widget btn, void* user) {
    (void)btn;
    alg_widget self = alg_widget_from_user(user);
    FileDialogState* s = fd_of(self);
    if (s == nullptr) return;
    const int32_t next = (s->view_mode + 1) % 4;
    fd_apply_view_mode(self, *s, next);
}

void ALG_CALL fd_on_place_click(alg_widget btn, void* user) {
    alg_widget self = alg_widget_from_user(user);
    FileDialogState* s = fd_of(self);
    if (s == nullptr) return;
    for (size_t i = 0; i < s->place_btns.size() && i < s->places.size(); ++i) {
        if (s->place_btns[i] == btn) {
            fd_navigate(self, *s, s->places[i].path_utf8, true);
            break;
        }
    }
}

void ALG_CALL fd_on_list_select(alg_widget lv, int32_t row, void* user) {
    alg_widget self = alg_widget_from_user(user);
    FileDialogState* s = fd_of(self);
    if (s == nullptr || s->suppress != 0) return;
    fd_clear_confirm(self, *s);
    fd_sync_ok_label(*s);

    if (row < 0 || row >= static_cast<int32_t>(s->entries.size())) return;

    if (s->mode == ALGUI_FILE_DLG_FOLDER) {
        const DirItem& it = s->entries[static_cast<size_t>(row)];
        if (it.is_dir && s->edit_filename != 0) {
            alg_widget_set_text(s->edit_filename, it.name.c_str());
        }
        return;
    }

    // 多选时用引号分别包裹各文件名。
    if (s->mode == ALGUI_FILE_DLG_OPEN && (s->flags & ALG_OFN_ALLOWMULTISELECT) != 0) {
        const int32_t sel_n = algui_list_view_selected_count(lv);
        if (sel_n > 1) {
            std::string joined;
            int32_t file_count = 0;
            for (int32_t i = 0; i < static_cast<int32_t>(s->entries.size()); ++i) {
                if (algui_list_view_is_selected(lv, i) != 0 &&
                    !s->entries[static_cast<size_t>(i)].is_dir) {
                    if (!joined.empty()) joined.push_back(' ');
                    joined.push_back('"');
                    joined += s->entries[static_cast<size_t>(i)].name;
                    joined.push_back('"');
                    ++file_count;
                }
            }
            if (file_count > 1 && s->edit_filename != 0) {
                alg_widget_set_text(s->edit_filename, joined.c_str());
                return;
            }
        }
    }

    // 单选文件回填文件名框；选中文件夹时不覆盖已有文件名（保存模式便捷）
    const DirItem& it = s->entries[static_cast<size_t>(row)];
    if (!it.is_dir && s->edit_filename != 0) {
        alg_widget_set_text(s->edit_filename, it.name.c_str());
    }
}

void ALG_CALL fd_on_list_activate(alg_widget lv, int32_t row, void* user) {
    (void)lv;
    alg_widget self = alg_widget_from_user(user);
    FileDialogState* s = fd_of(self);
    if (s == nullptr || row < 0 || row >= static_cast<int32_t>(s->entries.size())) return;
    const DirItem it = s->entries[static_cast<size_t>(row)];
    if (it.is_dir) {
        if (s->mode == ALGUI_FILE_DLG_FOLDER && s->edit_filename != 0) {
            alg_widget_set_text(s->edit_filename, "");
        }
        fd_navigate(self, *s, it.full_path, true);
        return;
    }
    if (s->edit_filename != 0) {
        alg_widget_set_text(s->edit_filename, it.name.c_str());
    }
    fd_accept_impl(self, *s);
}

void ALG_CALL fd_on_filter_change(alg_widget cmb, int32_t id, void* user) {
    (void)cmb;
    alg_widget self = alg_widget_from_user(user);
    FileDialogState* s = fd_of(self);
    if (s == nullptr || s->suppress != 0) return;
    if (id < 0 || id >= static_cast<int32_t>(s->filters.size())) return;
    s->filter_index = id;
    s->custom_wildcard.clear();
    fd_refresh_entries(self, *s);
}

void ALG_CALL fd_on_ok_click(alg_widget btn, void* user) {
    (void)btn;
    alg_widget self = alg_widget_from_user(user);
    FileDialogState* s = fd_of(self);
    if (s == nullptr) return;
    // 在保存模式下也允许直接打开选中的目录。
    if (s->mode == ALGUI_FILE_DLG_SAVE && s->list_view != 0) {
        const int32_t row = algui_list_view_selected(s->list_view);
        if (row >= 0 && row < static_cast<int32_t>(s->entries.size()) &&
            s->entries[static_cast<size_t>(row)].is_dir) {
            const std::string next_dir = s->entries[static_cast<size_t>(row)].full_path;
            fd_navigate(self, *s, next_dir, true);
            return;
        }
    }
    fd_accept_impl(self, *s);
}

void ALG_CALL fd_on_cancel_click(alg_widget btn, void* user) {
    (void)btn;
    alg_widget self = alg_widget_from_user(user);
    FileDialogState* s = fd_of(self);
    if (s != nullptr) fd_cancel_impl(self, *s);
}

void ALG_CALL fd_on_confirm_yes(alg_widget btn, void* user) {
    (void)btn;
    alg_widget self = alg_widget_from_user(user);
    FileDialogState* s = fd_of(self);
    if (s == nullptr) return;
    if (s->confirm_kind == ConfirmKind::Overwrite || s->confirm_kind == ConfirmKind::Create) {
        const std::string p = s->pending_path;
        const uint32_t fl = s->pending_flags;
        fd_clear_confirm(self, *s);
        fd_commit_accept(self, *s, {p}, fl);
    }
}

void ALG_CALL fd_on_confirm_no(alg_widget btn, void* user) {
    (void)btn;
    alg_widget self = alg_widget_from_user(user);
    FileDialogState* s = fd_of(self);
    if (s != nullptr) {
        fd_clear_confirm(self, *s);
        if (s->edit_filename != 0) alg_widget_set_focus(s->edit_filename);
    }
}

int32_t ALG_CALL fd_on_child_key(alg_widget w, int32_t key, int32_t shift,
                                 int32_t ctrl, int32_t alt, void* user) {
    (void)shift; (void)alt;
    alg_widget self = alg_widget_from_user(user);
    FileDialogState* s = fd_of(self);
    if (s == nullptr) return 0;
    if (key == ALG_KEY_ESCAPE) {
        if (s->confirm_kind != ConfirmKind::None) {
            fd_clear_confirm(self, *s);
        } else {
            fd_cancel_impl(self, *s);
        }
        return 1;
    }
    if (w == s->edit_filename && key == ALG_KEY_ENTER) {
        fd_accept_impl(self, *s);
        return 1;
    }
    // 列表获得焦点时按退格键返回上级目录。
    if (w == s->list_view && key == ALG_KEY_BACKSPACE) {
        if (ctrl != 0) algui_file_dialog_go_back(self);
        else algui_file_dialog_go_up(self);
        return 1;
    }
    return 0;
}

// 布局与主题

void fd_layout(alg_widget self, FileDialogState& s) {
    const alg_rect b = alg_widget_get_bounds(self);
    s.laid_x = b.x; s.laid_y = b.y; s.laid_w = b.w; s.laid_h = b.h;
    if (b.w <= 1.0f || b.h <= 1.0f) return;

    auto place = [](alg_widget w, float x, float y, float ww, float hh) {
        if (w == 0) return;
        const alg_rect r{std::floor(x), std::floor(y), std::max(0.0f, std::floor(ww)),
                         std::max(0.0f, std::floor(hh))};
        alg_widget_set_bounds(w, &r);
    };

    const float pad = 12.0f;
    const float gap = 6.0f;
    float y = b.y + 10.0f;

    // 标题行
    place(s.lbl_title, b.x + pad, y, b.w - pad * 2.0f, 20.0f);
    y += 24.0f;

    // 顶栏：位置标签 + 路径下拉 + 4 工具按钮
    const float top_h = 26.0f;
    const float lbl_loc_w = 52.0f;
    const float btn_sq = 28.0f;
    const float btn_view_w = 48.0f;
    const float tools_w = btn_sq * 3.0f + btn_view_w + gap * 3.0f;
    const float cmb_x = b.x + pad + lbl_loc_w + 4.0f;
    const float cmb_w = std::max(80.0f, b.w - pad * 2.0f - lbl_loc_w - 4.0f - tools_w - 8.0f);

    place(s.lbl_look_in, b.x + pad, y, lbl_loc_w, top_h);
    place(s.cmb_location, cmb_x, y, cmb_w, top_h);
    float tx = cmb_x + cmb_w + 8.0f;
    place(s.btn_back, tx, y, btn_sq, top_h); tx += btn_sq + gap;
    place(s.btn_up, tx, y, btn_sq, top_h); tx += btn_sq + gap;
    place(s.btn_new_folder, tx, y, btn_sq, top_h); tx += btn_sq + gap;
    place(s.btn_view_mode, tx, y, btn_view_w, top_h);
    y += top_h + 10.0f;

    // 底栏高度估算
    const bool show_filter = (s.mode != ALGUI_FILE_DLG_FOLDER);
    const bool show_ro = (s.mode == ALGUI_FILE_DLG_OPEN && (s.flags & ALG_OFN_HIDEREADONLY) == 0);
    const bool has_confirm = (s.confirm_kind != ConfirmKind::None);

    const float row_h = 26.0f;
    const float bottom_rows_h = show_filter ? (row_h * 2.0f + 8.0f) : row_h;
    const float ro_extra_h = show_ro ? 24.0f : 0.0f;
    const float confirm_h = has_confirm ? 36.0f : 0.0f;
    const float bottom_total_h = bottom_rows_h + ro_extra_h + confirm_h + 10.0f + pad;
    const float mid_h = std::max(80.0f, (b.y + b.h) - y - bottom_total_h);

    // 左侧 Places 栏（ALG_OFN_NOPLACESBAR 时隐藏并把宽度还给列表）
    const bool show_places = ((s.flags & ALG_OFN_NOPLACESBAR) == 0) && !s.place_btns.empty();
    const float places_w = show_places ? 98.0f : 0.0f;
    float py = y + 4.0f;
    for (size_t i = 0; i < s.place_btns.size(); ++i) {
        alg_widget_set_visible(s.place_btns[i], show_places ? 1 : 0);
        if (show_places) {
            place(s.place_btns[i], b.x + pad + 4.0f, py, places_w - 8.0f, 30.0f);
            py += 34.0f;
        }
    }

    // 中央 ListView
    const float list_x = b.x + pad + (show_places ? (places_w + 8.0f) : 0.0f);
    const float list_w = std::max(120.0f, b.x + b.w - pad - list_x);
    place(s.list_view, list_x, y, list_w, mid_h);

    float by = y + mid_h + 10.0f;

    // 可选内联非阻塞确认条
    if (has_confirm) {
        const bool is_ask = (s.confirm_kind == ConfirmKind::Overwrite ||
                             s.confirm_kind == ConfirmKind::Create);
        const float no_w = 64.0f;
        const float yes_w = is_ask ? 64.0f : 0.0f;
        const float btns_w = no_w + (is_ask ? (yes_w + 6.0f) : 0.0f);
        place(s.lbl_confirm, b.x + pad + 10.0f, by + 4.0f,
              std::max(60.0f, b.w - pad * 2.0f - btns_w - 24.0f), 24.0f);
        float cbx = b.x + b.w - pad - 8.0f - no_w;
        place(s.btn_confirm_no, cbx, by + 4.0f, no_w, 24.0f);
        if (is_ask) {
            place(s.btn_confirm_yes, cbx - 6.0f - yes_w, by + 4.0f, yes_w, 24.0f);
        }
        by += confirm_h;
    }

    // 底栏：文件名 + 文件类型 + 确定/取消 + 只读复选框
    const float bot_lbl_w = 64.0f;
    const float action_w = 92.0f;
    const float edit_x = b.x + pad + bot_lbl_w + 4.0f;
    const float action_x = b.x + b.w - pad - action_w;
    const float edit_w = std::max(80.0f, action_x - 10.0f - edit_x);

    place(s.lbl_filename, b.x + pad, by, bot_lbl_w, row_h);
    place(s.edit_filename, edit_x, by, edit_w, row_h);
    place(s.btn_ok, action_x, by, action_w, row_h);

    if (show_filter) {
        const float row2_y = by + row_h + 8.0f;
        alg_widget_set_visible(s.lbl_filter, 1);
        alg_widget_set_visible(s.cmb_filter, 1);
        place(s.lbl_filter, b.x + pad, row2_y, bot_lbl_w, row_h);
        place(s.cmb_filter, edit_x, row2_y, edit_w, row_h);
        place(s.btn_cancel, action_x, row2_y, action_w, row_h);
        by = row2_y + row_h + 4.0f;
    } else {
        alg_widget_set_visible(s.lbl_filter, 0);
        alg_widget_set_visible(s.cmb_filter, 0);
        // 文件夹模式：取消按钮紧靠确定按钮左侧，单行整齐
        place(s.btn_cancel, action_x - 8.0f - action_w, by, action_w, row_h);
        place(s.edit_filename, edit_x, by, std::max(80.0f, action_x - 8.0f - action_w - 10.0f - edit_x), row_h);
        by += row_h + 4.0f;
    }

    if (s.chk_readonly != 0) {
        alg_widget_set_visible(s.chk_readonly, show_ro ? 1 : 0);
        if (show_ro) {
            place(s.chk_readonly, edit_x, by, 180.0f, 22.0f);
        }
    }
}

void fd_apply_theme(alg_widget self, FileDialogState& s) {
    const alg_color bg = alg_widget_style_color(self, ALG_STYLE_BACKGROUND, kClassicFace, ALG_STATE_NORMAL);
    const alg_color text = alg_widget_style_color(self, ALG_STYLE_TEXT_COLOR, kClassicText, ALG_STATE_NORMAL);
    const alg_color border = alg_widget_style_color(self, ALG_STYLE_BORDER_COLOR, kClassicBorder, ALG_STATE_NORMAL);
    const bool dark = algui::extras::is_dark_surface(bg);

    const alg_color def_surface = dark ? color_mix(bg, alg_color{0, 0, 0, 255}, 0.24f)
                                       : alg_color{255, 255, 255, 255};
    const alg_color def_btn_bg  = dark ? color_mix(bg, alg_color{255, 255, 255, 255}, 0.08f)
                                       : alg_color{244, 245, 248, 255};
    const alg_color def_accent  = dark ? alg_color{122, 102, 232, 255}
                                       : alg_color{58, 123, 213, 255};

    const alg_color surface = alg_widget_style_color(self, ALGUI_STYLE_FILD_SURFACE, def_surface, ALG_STATE_NORMAL);
    const alg_color btn_bg  = alg_widget_style_color(self, ALGUI_STYLE_FILD_BUTTON_BG, def_btn_bg, ALG_STATE_NORMAL);
    const alg_color accent  = alg_widget_style_color(self, ALGUI_STYLE_FILD_ACCENT, def_accent, ALG_STATE_NORMAL);

    if (s.themed != 0 && color_eq(bg, s.th_bg) && color_eq(text, s.th_text) &&
        color_eq(border, s.th_border) && color_eq(accent, s.th_accent) &&
        color_eq(surface, s.th_surface) && color_eq(btn_bg, s.th_btn_bg)) {
        return;
    }
    s.themed = 1;
    s.th_bg = bg; s.th_text = text; s.th_border = border;
    s.th_accent = accent; s.th_surface = surface; s.th_btn_bg = btn_bg;

    const alg_color muted = color_mix(text, bg, 0.35f);
    const alg_color hover_bg = dark ? color_mix(btn_bg, alg_color{255, 255, 255, 255}, 0.12f)
                                    : color_mix(btn_bg, alg_color{0, 0, 0, 255}, 0.06f);
    const alg_color sel_bg = dark ? color_mix(accent, surface, 0.55f)
                                  : color_mix(accent, alg_color{255, 255, 255, 255}, 0.78f);

    auto dress_lbl = [&](alg_widget w, bool bold_title = false) {
        if (w == 0) return;
        alg_widget_set_style_color_all(w, ALG_STYLE_TEXT_COLOR, text);
        alg_widget_set_font_size(w, bold_title ? 13.0f : kDlgFontSize);
    };
    dress_lbl(s.lbl_title, true);
    dress_lbl(s.lbl_look_in);
    dress_lbl(s.lbl_filename);
    dress_lbl(s.lbl_filter);
    if (s.lbl_confirm != 0) {
        alg_widget_set_style_color_all(s.lbl_confirm, ALG_STYLE_TEXT_COLOR,
                                       dark ? alg_color{252, 224, 152, 255} : alg_color{128, 66, 12, 255});
        alg_widget_set_font_size(s.lbl_confirm, kDlgFontSize);
    }

    auto dress_btn = [&](alg_widget w, bool primary) {
        if (w == 0) return;
        alg_button_theme bt{};
        alg_button_get_default_theme(&bt);
        bt.radius = 5.0f;
        bt.border_width = 1.0f;
        const alg_color base = primary ? accent : btn_bg;
        const alg_color fg = primary ? alg_color{255, 255, 255, 255} : text;
        const alg_color hov = primary ? color_mix(accent, alg_color{255, 255, 255, 255}, 0.14f) : hover_bg;
        const alg_color prs = primary ? color_mix(accent, alg_color{0, 0, 0, 255}, 0.14f)
                                      : color_mix(btn_bg, alg_color{0, 0, 0, 255}, 0.08f);
        const alg_color dis = color_mix(base, bg, 0.55f);
        const alg_color dis_fg = color_mix(fg, bg, 0.55f);
        const alg_color bd = primary ? accent : border;
        bt.bg[ALG_STATE_NORMAL] = base;
        bt.bg[ALG_STATE_HOVER] = hov;
        bt.bg[ALG_STATE_PRESSED] = prs;
        bt.bg[ALG_STATE_FOCUSED] = base;
        bt.bg[ALG_STATE_CHECKED] = color_mix(accent, surface, dark ? 0.52f : 0.72f);
        bt.bg[ALG_STATE_DISABLED] = dis;
        bt.border[ALG_STATE_NORMAL] = bd;
        bt.border[ALG_STATE_HOVER] = primary ? hov : accent;
        bt.border[ALG_STATE_PRESSED] = accent;
        bt.border[ALG_STATE_FOCUSED] = accent;
        bt.border[ALG_STATE_CHECKED] = accent;
        bt.border[ALG_STATE_DISABLED] = color_mix(bd, bg, 0.50f);
        bt.text[ALG_STATE_NORMAL] = fg;
        bt.text[ALG_STATE_HOVER] = fg;
        bt.text[ALG_STATE_PRESSED] = fg;
        bt.text[ALG_STATE_FOCUSED] = fg;
        bt.text[ALG_STATE_CHECKED] = dark ? alg_color{248, 246, 255, 255} : alg_color{24, 48, 108, 255};
        bt.text[ALG_STATE_DISABLED] = dis_fg;
        alg_button_set_theme(w, &bt);
        alg_widget_set_font_size(w, kDlgFontSize);
    };
    dress_btn(s.btn_back, false);
    dress_btn(s.btn_up, false);
    dress_btn(s.btn_new_folder, false);
    dress_btn(s.btn_view_mode, false);
    dress_btn(s.btn_ok, true);
    dress_btn(s.btn_cancel, false);
    dress_btn(s.btn_confirm_yes, true);
    dress_btn(s.btn_confirm_no, false);
    for (alg_widget pb : s.place_btns) dress_btn(pb, false);

    auto dress_combo = [&](alg_widget w) {
        if (w == 0) return;
        alg_widget_set_style_color_all(w, ALG_STYLE_BACKGROUND, surface);
        alg_widget_set_style_color_all(w, ALG_STYLE_TEXT_COLOR, text);
        alg_widget_set_style_color_all(w, ALG_STYLE_BORDER_COLOR, border);
        alg_widget_set_style_color_all(w, ALGUI_STYLE_COMBO_TEXT, text);
        alg_widget_set_style_color_all(w, ALGUI_STYLE_COMBO_POPUP_BG, surface);
        alg_widget_set_style_color_all(w, ALGUI_STYLE_COMBO_POPUP_BORDER, border);
        alg_widget_set_style_color_all(w, ALGUI_STYLE_COMBO_HOVER_BG, hover_bg);
        alg_widget_set_style_color_all(w, ALGUI_STYLE_COMBO_SELECT_BG, sel_bg);
        alg_widget_set_style_number(w, ALG_STYLE_BORDER_RADIUS, 4.0f, ALG_STYLE_ANY_STATE);
        alg_widget_set_font_size(w, kDlgFontSize);
    };
    dress_combo(s.cmb_location);
    dress_combo(s.cmb_filter);

    if (s.edit_filename != 0) {
        alg_widget_set_style_color_all(s.edit_filename, ALG_STYLE_BACKGROUND, surface);
        alg_widget_set_style_color_all(s.edit_filename, ALG_STYLE_TEXT_COLOR, text);
        alg_widget_set_style_color_all(s.edit_filename, ALG_STYLE_BORDER_COLOR, border);
        alg_widget_set_style_color(s.edit_filename, ALG_STYLE_BORDER_COLOR, accent, ALG_STATE_FOCUSED);
        alg_widget_set_style_number(s.edit_filename, ALG_STYLE_BORDER_RADIUS, 4.0f, ALG_STYLE_ANY_STATE);
        alg_widget_set_font_size(s.edit_filename, kDlgFontSize);
    }

    if (s.chk_readonly != 0) {
        alg_widget_set_style_color_all(s.chk_readonly, ALG_STYLE_TEXT_COLOR, text);
        alg_widget_set_style_color(s.chk_readonly, ALG_STYLE_TEXT_COLOR, muted, ALG_STATE_DISABLED);
        alg_widget_set_style_color_all(s.chk_readonly, ALG_STYLE_BACKGROUND, surface);
        alg_widget_set_style_color(s.chk_readonly, ALG_STYLE_BACKGROUND, hover_bg, ALG_STATE_HOVER);
        alg_widget_set_style_color(s.chk_readonly, ALG_STYLE_BACKGROUND, accent, ALG_STATE_CHECKED);
        alg_widget_set_style_color_all(s.chk_readonly, ALG_STYLE_BORDER_COLOR, border);
        alg_widget_set_style_color(s.chk_readonly, ALG_STYLE_BORDER_COLOR, accent, ALG_STATE_HOVER);
        alg_widget_set_style_color(s.chk_readonly, ALG_STYLE_BORDER_COLOR, accent, ALG_STATE_FOCUSED);
        alg_widget_set_style_color(s.chk_readonly, ALG_STYLE_BORDER_COLOR, accent, ALG_STATE_PRESSED);
        alg_widget_set_style_color(s.chk_readonly, ALG_STYLE_BORDER_COLOR, accent, ALG_STATE_CHECKED);
        alg_widget_set_style_color_all(s.chk_readonly, ALGUI_STYLE_CHECK_COLOR, {255, 255, 255, 255});
        alg_widget_set_font_size(s.chk_readonly, kDlgFontSize);
    }

    if (s.list_view != 0) {
        const alg_color hdr_bg = dark ? color_mix(surface, alg_color{255, 255, 255, 255}, 0.05f)
                                      : alg_color{244, 246, 250, 255};
        const alg_color stripe = dark ? color_mix(surface, alg_color{255, 255, 255, 255}, 0.025f)
                                      : alg_color{249, 250, 253, 255};
        const alg_color grid_ln = color_mix(border, surface, 0.55f);
        alg_widget_set_style_color_all(s.list_view, ALG_STYLE_BACKGROUND, surface);
        alg_widget_set_style_color_all(s.list_view, ALG_STYLE_BORDER_COLOR, border);
        alg_widget_set_style_color_all(s.list_view, ALGUI_STYLE_LIST_TEXT_COLOR, text);
        alg_widget_set_style_color_all(s.list_view, ALGUI_STYLE_LIST_HEADER_COLOR, hdr_bg);
        alg_widget_set_style_color_all(s.list_view, ALGUI_STYLE_LIST_HEADER_TEXT_COLOR, muted);
        alg_widget_set_style_color_all(s.list_view, ALGUI_STYLE_LIST_STRIPE, stripe);
        alg_widget_set_style_color_all(s.list_view, ALGUI_STYLE_LIST_HOVER_COLOR, hover_bg);
        alg_widget_set_style_color_all(s.list_view, ALGUI_STYLE_LIST_SELECT_COLOR, sel_bg);
        alg_widget_set_style_color_all(s.list_view, ALGUI_STYLE_LIST_LINE_COLOR, grid_ln);
        alg_widget_set_style_number(s.list_view, ALG_STYLE_BORDER_WIDTH, 1.0f, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(s.list_view, ALG_STYLE_BORDER_RADIUS, 4.0f, ALG_STYLE_ANY_STATE);
        alg_widget_set_font_size(s.list_view, kDlgFontSize);
    }
}

void fd_init_children(alg_widget self, FileDialogState& s) {
    const alg_rect z{0, 0, 10, 10};
    alg_engine engine = alg_widget_engine(self);
    for (int i = 0; i < static_cast<int>(FileIconKind::Count); ++i) {
        s.icons[i] = make_file_icon(engine, static_cast<FileIconKind>(i));
    }

    s.loc_model.struct_size = sizeof(alg_item_model);
    s.loc_model.user = &s;
    s.loc_model.row_count = &fd_loc_row_count;
    s.loc_model.cell_text = &fd_loc_cell_text;

    s.filter_model.struct_size = sizeof(alg_item_model);
    s.filter_model.user = &s;
    s.filter_model.row_count = &fd_filter_row_count;
    s.filter_model.cell_text = &fd_filter_cell_text;

    s.list_model.struct_size = sizeof(alg_item_model);
    s.list_model.user = &s;
    s.list_model.row_count = &fd_list_row_count;
    s.list_model.cell_text = &fd_list_cell_text;
    s.list_model.cell_icon = &fd_list_cell_icon;

    s.lbl_title = alg_label_create(self, &z, "");
    s.lbl_look_in = alg_label_create(self, &z, s.mode == ALGUI_FILE_DLG_SAVE ? "保存至:" : "位置:");

    s.cmb_location = alg_widget_create_ex(self, ALGUI_CLASS_COMBO_BOX, &z);
    algui_combo_box_on_change(s.cmb_location, &fd_on_location_change, alg_widget_to_user(self));

    s.btn_back = alg_button_create(self, &z, "←");
    alg_widget_on_click(s.btn_back, &fd_on_back_click, alg_widget_to_user(self));

    s.btn_up = alg_button_create(self, &z, "↑");
    alg_widget_on_click(s.btn_up, &fd_on_up_click, alg_widget_to_user(self));

    s.btn_new_folder = alg_button_create(self, &z, "+");
    alg_widget_on_click(s.btn_new_folder, &fd_on_new_folder_click, alg_widget_to_user(self));

    s.btn_view_mode = alg_button_create(self, &z, fd_view_label(s.view_mode));
    alg_widget_on_click(s.btn_view_mode, &fd_on_view_mode_click, alg_widget_to_user(self));

    fd_build_places(s);
    for (const PlaceEntry& pe : s.places) {
        alg_widget pb = alg_button_create(self, &z, pe.label.c_str());
        alg_button_set_checkable(pb, 1);
        alg_widget_on_click(pb, &fd_on_place_click, alg_widget_to_user(self));
        s.place_btns.push_back(pb);
    }

    s.list_view = alg_widget_create_ex(self, ALGUI_CLASS_LIST_VIEW, &z);
    alg_list_column cols[4]{};
    cols[0].title_utf8 = "名称";
    cols[0].width = 0.0f; // 弹性列吃掉剩余宽度
    cols[0].min_width = 140.0f;
    cols[0].align = ALG_ALIGN_LEFT;
    cols[0].flags = ALG_LIST_COL_SORTABLE | ALG_LIST_COL_RESIZABLE;
    cols[0].kind = ALG_LIST_CELL_ICON;

    cols[1].title_utf8 = "修改日期";
    cols[1].width = 126.0f;
    cols[1].min_width = 90.0f;
    cols[1].align = ALG_ALIGN_LEFT;
    cols[1].flags = ALG_LIST_COL_SORTABLE | ALG_LIST_COL_RESIZABLE;
    cols[1].kind = ALG_LIST_CELL_TEXT;

    cols[2].title_utf8 = "类型";
    cols[2].width = 82.0f;
    cols[2].min_width = 60.0f;
    cols[2].align = ALG_ALIGN_LEFT;
    cols[2].flags = ALG_LIST_COL_SORTABLE | ALG_LIST_COL_RESIZABLE;
    cols[2].kind = ALG_LIST_CELL_TEXT;

    cols[3].title_utf8 = "大小";
    cols[3].width = 76.0f;
    cols[3].min_width = 56.0f;
    cols[3].align = ALG_ALIGN_RIGHT;
    cols[3].flags = ALG_LIST_COL_SORTABLE | ALG_LIST_COL_RESIZABLE;
    cols[3].kind = ALG_LIST_CELL_TEXT;

    algui_list_view_set_column_defs(s.list_view, cols, 4);
    if (s.mode == ALGUI_FILE_DLG_OPEN && (s.flags & ALG_OFN_ALLOWMULTISELECT) != 0) {
        algui_list_view_set_selection_mode(s.list_view, ALG_LIST_SEL_EXTENDED);
    }
    algui_list_view_on_select(s.list_view, &fd_on_list_select, alg_widget_to_user(self));
    algui_list_view_on_activate(s.list_view, &fd_on_list_activate, alg_widget_to_user(self));
    alg_widget_on_key(s.list_view, &fd_on_child_key, alg_widget_to_user(self));

    // 内联非阻塞确认条（默认隐藏）
    s.lbl_confirm = alg_label_create(self, &z, "");
    s.btn_confirm_yes = alg_button_create(self, &z, "确定");
    s.btn_confirm_no = alg_button_create(self, &z, "否");
    alg_widget_on_click(s.btn_confirm_yes, &fd_on_confirm_yes, alg_widget_to_user(self));
    alg_widget_on_click(s.btn_confirm_no, &fd_on_confirm_no, alg_widget_to_user(self));
    alg_widget_on_key(s.btn_confirm_yes, &fd_on_child_key, alg_widget_to_user(self));
    alg_widget_on_key(s.btn_confirm_no, &fd_on_child_key, alg_widget_to_user(self));
    alg_widget_set_visible(s.lbl_confirm, 0);
    alg_widget_set_visible(s.btn_confirm_yes, 0);
    alg_widget_set_visible(s.btn_confirm_no, 0);

    s.lbl_filename = alg_label_create(self, &z, s.mode == ALGUI_FILE_DLG_FOLDER ? "文件夹:" : "文件名:");

    s.edit_filename = alg_widget_create_ex(self, ALGUI_CLASS_EDIT_BOX, &z);
    alg_widget_on_key(s.edit_filename, &fd_on_child_key, alg_widget_to_user(self));

    s.lbl_filter = alg_label_create(self, &z, s.mode == ALGUI_FILE_DLG_SAVE ? "保存类型:" : "文件类型:");

    s.cmb_filter = alg_widget_create_ex(self, ALGUI_CLASS_COMBO_BOX, &z);
    algui_combo_box_on_change(s.cmb_filter, &fd_on_filter_change, alg_widget_to_user(self));

    s.chk_readonly = alg_widget_create_ex(self, ALGUI_CLASS_CHECK_BOX, &z);
    alg_widget_set_text(s.chk_readonly, "以只读方式打开");
    algui_check_box_set_checked(s.chk_readonly, (s.flags & ALG_OFN_READONLY) != 0 ? 1 : 0);

    s.btn_ok = alg_button_create(self, &z, "打开");
    alg_widget_on_click(s.btn_ok, &fd_on_ok_click, alg_widget_to_user(self));
    alg_widget_on_key(s.btn_ok, &fd_on_child_key, alg_widget_to_user(self));

    s.btn_cancel = alg_button_create(self, &z, "取消");
    alg_widget_on_click(s.btn_cancel, &fd_on_cancel_click, alg_widget_to_user(self));
    alg_widget_on_key(s.btn_cancel, &fd_on_child_key, alg_widget_to_user(self));
}

int32_t ALG_CALL file_dialog_proc(alg_widget self, int32_t event,
                                  const alg_widget_event_info* info, void* user) {
    (void)user;
    void* raw = alg_widget_user_data(self);
    if (event == ALG_WE_INIT) {
        if (raw == nullptr) return 0;
        new (raw) FileDialogState();
        return 1;
    }
    auto* s = static_cast<FileDialogState*>(raw);
    if (event == ALG_WE_DESTROY) {
        if (s != nullptr && s->magic == kFileDlgMagic) {
            for (int i = 0; i < static_cast<int>(FileIconKind::Count); ++i) {
                if (s->icons[i] != 0) {
                    alg_image_destroy(s->icons[i]);
                    s->icons[i] = 0;
                }
            }
            s->magic = 0;
            s->~FileDialogState();
        }
        return 0;
    }
    if (s == nullptr || s->magic != kFileDlgMagic) return 0;

    switch (event) {
        case ALG_WE_PAINT: {
            alg_canvas* canvas = info != nullptr ? info->canvas : nullptr;
            if (canvas == nullptr) return 0;
            const alg_rect b = alg_widget_get_bounds(self);
            if (b.x != s->laid_x || b.y != s->laid_y || b.w != s->laid_w || b.h != s->laid_h) {
                fd_layout(self, *s);
            }
            fd_apply_theme(self, *s);

            const float radius = alg_widget_style_number(self, ALG_STYLE_BORDER_RADIUS, 8.0f, ALG_STATE_NORMAL);
            alg_canvas_fill_round_rect(canvas, &b, radius, s->th_bg);
            if (s->th_border.a > 0) {
                alg_canvas_stroke_round_rect(canvas, &b, radius, s->th_border, 1.0f);
            }

            // Places 栏容器背景卡
            const bool show_places = ((s->flags & ALG_OFN_NOPLACESBAR) == 0) && !s->place_btns.empty();
            if (show_places && s->list_view != 0) {
                const alg_rect lr = alg_widget_get_bounds(s->list_view);
                const alg_rect pr{b.x + 12.0f, lr.y, 98.0f, lr.h};
                const alg_color pbg = algui::extras::is_dark_surface(s->th_bg)
                                          ? color_mix(s->th_bg, s->th_surface, 0.55f)
                                          : color_mix(s->th_bg, s->th_surface, 0.50f);
                alg_canvas_fill_round_rect(canvas, &pr, 5.0f, pbg);
                alg_canvas_stroke_round_rect(canvas, &pr, 5.0f, s->th_border, 1.0f);
            }

            // 内联确认 / 提示条背景卡
            if (s->confirm_kind != ConfirmKind::None && s->lbl_confirm != 0) {
                const alg_rect cr = alg_widget_get_bounds(s->lbl_confirm);
                const alg_rect strip{b.x + 12.0f, cr.y - 4.0f, b.w - 24.0f, 32.0f};
                const bool dark = algui::extras::is_dark_surface(s->th_bg);
                const alg_color cbg = (s->confirm_kind == ConfirmKind::Notice)
                                          ? (dark ? alg_color{74, 34, 38, 255} : alg_color{254, 236, 236, 255})
                                          : (dark ? alg_color{68, 52, 26, 255} : alg_color{255, 246, 224, 255});
                const alg_color cbd = (s->confirm_kind == ConfirmKind::Notice)
                                          ? alg_color{218, 92, 96, 255}
                                          : alg_color{224, 162, 56, 255};
                alg_canvas_fill_round_rect(canvas, &strip, 5.0f, cbg);
                alg_canvas_stroke_round_rect(canvas, &strip, 5.0f, cbd, 1.0f);
            }
            return 1;
        }
        case ALG_WE_KEY_DOWN: {
            if (info != nullptr && info->key == ALG_KEY_ESCAPE) {
                if (s->confirm_kind != ConfirmKind::None) fd_clear_confirm(self, *s);
                else fd_cancel_impl(self, *s);
                return 1;
            }
            return 0;
        }
        default:
            return 0;
    }
}

struct EditFileState {
    uint32_t magic = kEditFileMagic;

    int32_t     mode = ALGUI_FILE_DLG_OPEN;
    int32_t     editable = 1;
    int32_t     filter_index = 0;
    int32_t     btn_hover = 0;
    int32_t     btn_pressed = 0;
    std::string filters;
    std::string default_dir;
    std::string relative_dir;
    std::string path_value;

    alg_widget edit =  0;
    algui_edit_file_change_fn on_change = nullptr;
    void*       change_user = nullptr;

    float laid_x = 0, laid_y = 0, laid_w = 0, laid_h = 0;
};

EditFileState* ef_of(alg_widget w) {
    if (w == 0) return 0;
    auto* s = static_cast<EditFileState*>(alg_widget_user_data(w));
    return (s != nullptr && s->magic == kEditFileMagic) ? s : nullptr;
}

alg_rect ef_btn_rect(const alg_rect& b) {
    const float bw = std::min(kEditFileBtnW, std::max(16.0f, b.w * 0.35f));
    return alg_rect{b.x + b.w - bw - 1.0f, b.y + 1.0f, bw, std::max(0.0f, b.h - 2.0f)};
}

void ef_layout(alg_widget self, EditFileState& s) {
    const alg_rect b = alg_widget_get_bounds(self);
    s.laid_x = b.x; s.laid_y = b.y; s.laid_w = b.w; s.laid_h = b.h;
    if (s.edit == 0 || b.w <= 2.0f || b.h <= 2.0f) return;
    const alg_rect br = ef_btn_rect(b);
    const alg_rect er{b.x + 1.0f, b.y + 1.0f, std::max(4.0f, br.x - (b.x + 1.0f)),
                      std::max(4.0f, b.h - 2.0f)};
    alg_widget_set_bounds(s.edit, &er);
    alg_widget_set_visible(s.edit, s.editable != 0 ? 1 : 0);
}

void ef_sync_edit_theme(alg_widget self, EditFileState& s) {
    if (s.edit == 0) return;
    const alg_color bg = alg_widget_style_color(self, ALG_STYLE_BACKGROUND,
                                                alg_color{255, 255, 255, 255}, ALG_STATE_NORMAL);
    const alg_color fg = alg_widget_style_color(self, ALG_STYLE_TEXT_COLOR,
                                                alg_color{24, 28, 36, 255}, ALG_STATE_NORMAL);
    alg_widget_set_style_color_all(s.edit, ALG_STYLE_BACKGROUND, bg);
    alg_widget_set_style_color_all(s.edit, ALG_STYLE_TEXT_COLOR, fg);
    alg_widget_set_style_number(s.edit, ALG_STYLE_BORDER_WIDTH, 0.0f, ALG_STYLE_ANY_STATE);
    alg_widget_set_style_number(s.edit, ALG_STYLE_BORDER_RADIUS, 0.0f, ALG_STYLE_ANY_STATE);
    alg_widget_set_font_size(s.edit, kDlgFontSize);
}

void ef_apply_chosen_path(alg_widget self, EditFileState& s, const std::string& chosen) {
    std::string final_str = chosen;
    if (!s.relative_dir.empty() && !chosen.empty()) {
        const fs::path base = path_from_utf8(s.relative_dir).lexically_normal();
        const fs::path target = path_from_utf8(chosen).lexically_normal();
        const fs::path rel = target.lexically_relative(base);
        if (!rel.empty()) {
            final_str = path_to_utf8(rel);
        }
    }
    s.path_value = final_str;
    if (s.edit != 0) alg_widget_set_text(s.edit, final_str.c_str());
    alg_widget_invalidate(self);
    if (s.on_change != nullptr) s.on_change(self, final_str.c_str(), s.change_user);
}

void ALG_CALL ef_on_dialog_done(alg_widget dlg, const alg_file_dialog_result* res, void* user) {
    (void)dlg;
    alg_widget self = alg_widget_from_user(user);
    EditFileState* s = ef_of(self);
    if (s == nullptr || res == nullptr || res->accepted == 0) return;
    ef_apply_chosen_path(self, *s, res->path_utf8);
}

int32_t ALG_CALL ef_on_edit_key(alg_widget w, int32_t key, int32_t shift,
                                int32_t ctrl, int32_t alt, void* user) {
    (void)shift; (void)ctrl; (void)alt;
    alg_widget self = alg_widget_from_user(user);
    EditFileState* s = ef_of(self);
    if (s == nullptr) return 0;
    if (key == ALG_KEY_ENTER) {
        const char* txt = alg_widget_get_text(w);
        s->path_value = txt != nullptr ? txt : "";
        if (s->on_change != nullptr) s->on_change(self, s->path_value.c_str(), s->change_user);
        return 1;
    }
    return 0;
}

void ef_open_browse(alg_widget self, EditFileState& s) {
    alg_widget root = self;
    while (alg_widget p = alg_widget_parent(root)) root = p;
    const alg_rect rb = alg_widget_get_bounds(root);

    int32_t dw = kFileDlgDefW;
    int32_t dh = kFileDlgDefH;
    uint32_t flags = (s.mode == ALGUI_FILE_DLG_OPEN) ? ALG_OFN_FILEMUSTEXIST
                   : (s.mode == ALGUI_FILE_DLG_SAVE) ? ALG_OFN_OVERWRITEPROMPT
                                                     : ALG_OFN_PATHMUSTEXIST;
    algui_file_dialog_measure(flags, &dw, &dh);
    const float w = std::min(static_cast<float>(dw), std::max(360.0f, rb.w - 32.0f));
    const float h = std::min(static_cast<float>(dh), std::max(260.0f, rb.h - 32.0f));

    alg_popup_desc pd{};
    pd.struct_size = sizeof(pd);
    pd.owner = self;
    pd.x = rb.x + std::max(8.0f, (rb.w - w) * 0.5f);
    pd.y = rb.y + std::max(8.0f, (rb.h - h) * 0.5f);
    pd.w = w;
    pd.h = h;
    pd.close_on_outside = 0; // 模拟模态
    alg_widget panel = algui_popup_open(&pd);
    if (panel == 0) return;
    alg_widget_set_style_color_all(panel, ALGUI_STYLE_POPUP_BG, alg_color{0, 0, 0, 0});
    alg_widget_set_style_color_all(panel, ALGUI_STYLE_POPUP_BORDER, alg_color{0, 0, 0, 0});

    alg_file_dialog_desc fdd{};
    fdd.struct_size = sizeof(fdd);
    fdd.mode = s.mode;
    fdd.flags = flags;
    fdd.filters_utf8 = s.filters.empty() ? nullptr : s.filters.c_str();
    fdd.filter_index = s.filter_index;

    std::string init_dir = s.default_dir;
    std::string cur_txt = (s.edit != 0 && s.editable != 0)
                              ? std::string(alg_widget_get_text(s.edit))
                              : s.path_value;
    std::error_code ec;
    if (init_dir.empty() && !cur_txt.empty()) {
        fs::path cp = path_from_utf8(cur_txt);
        if (cp.is_relative() && !s.relative_dir.empty()) {
            cp = path_from_utf8(s.relative_dir) / cp;
        }
        if (fs::is_directory(cp, ec)) init_dir = normalize_dir_utf8(cp);
        else if (fs::is_directory(cp.parent_path(), ec)) init_dir = normalize_dir_utf8(cp.parent_path());
    }
    if (init_dir.empty() && !s.relative_dir.empty()) init_dir = s.relative_dir;
    if (!init_dir.empty()) fdd.initial_dir_utf8 = init_dir.c_str();

    alg_widget dlg = algui_file_dialog_create(panel, &fdd, &ef_on_dialog_done, alg_widget_to_user(self));
    if (dlg == 0) {
        algui_popup_close(panel);
        return;
    }
    const alg_rect pb = alg_widget_get_bounds(panel);
    alg_widget_set_bounds(dlg, &pb);

    // 自动继承深/浅色主题
    const alg_color ef_bg = alg_widget_style_color(self, ALG_STYLE_BACKGROUND,
                                                   alg_color{255, 255, 255, 255}, ALG_STATE_NORMAL);
    if (algui::extras::is_dark_surface(ef_bg)) {
        alg_widget_set_style_color_all(dlg, ALG_STYLE_BACKGROUND, alg_color{34, 34, 42, 255});
        alg_widget_set_style_color_all(dlg, ALG_STYLE_TEXT_COLOR, alg_color{236, 238, 246, 255});
        alg_widget_set_style_color_all(dlg, ALG_STYLE_BORDER_COLOR, alg_color{68, 70, 86, 255});
        alg_widget_set_style_color_all(dlg, ALGUI_STYLE_FILD_SURFACE, alg_color{24, 24, 30, 255});
        alg_widget_set_style_color_all(dlg, ALGUI_STYLE_FILD_BUTTON_BG, alg_color{48, 48, 60, 255});
        alg_widget_set_style_color_all(dlg, ALGUI_STYLE_FILD_ACCENT, alg_color{124, 104, 236, 255});
    } else {
        alg_widget_set_style_color_all(dlg, ALG_STYLE_BACKGROUND, alg_color{245, 246, 249, 255});
        alg_widget_set_style_color_all(dlg, ALG_STYLE_TEXT_COLOR, alg_color{26, 30, 38, 255});
        alg_widget_set_style_color_all(dlg, ALG_STYLE_BORDER_COLOR, alg_color{198, 204, 216, 255});
    }
}

int32_t ALG_CALL edit_file_proc(alg_widget self, int32_t event,
                                const alg_widget_event_info* info, void* user) {
    (void)user;
    void* raw = alg_widget_user_data(self);
    if (event == ALG_WE_INIT) {
        if (raw == nullptr) return 0;
        auto* s = new (raw) EditFileState();
        const alg_rect z{0, 0, 10, 10};
        s->edit = alg_widget_create_ex(self, ALGUI_CLASS_EDIT_BOX, &z);
        alg_widget_on_key(s->edit, &ef_on_edit_key, alg_widget_to_user(self));
        return 1;
    }
    auto* s = static_cast<EditFileState*>(raw);
    if (event == ALG_WE_DESTROY) {
        if (s != nullptr && s->magic == kEditFileMagic) {
            s->magic = 0;
            s->~EditFileState();
        }
        return 0;
    }
    if (s == nullptr || s->magic != kEditFileMagic) return 0;

    const alg_rect b = alg_widget_get_bounds(self);
    const alg_rect br = ef_btn_rect(b);

    switch (event) {
        case ALG_WE_PAINT: {
            alg_canvas* canvas = info != nullptr ? info->canvas : nullptr;
            if (canvas == nullptr) return 0;
            if (b.x != s->laid_x || b.y != s->laid_y || b.w != s->laid_w || b.h != s->laid_h) {
                ef_layout(self, *s);
            }
            ef_sync_edit_theme(self, *s);

            const alg_color bg = alg_widget_style_color(self, ALG_STYLE_BACKGROUND,
                                                        alg_color{255, 255, 255, 255}, ALG_STATE_NORMAL);
            const alg_color fg = alg_widget_style_color(self, ALG_STYLE_TEXT_COLOR,
                                                        alg_color{24, 28, 36, 255}, ALG_STATE_NORMAL);
            const bool dark = algui::extras::is_dark_surface(bg);
            const alg_color def_bd = dark ? alg_color{72, 74, 92, 255} : alg_color{188, 194, 206, 255};
            const alg_color bd = alg_widget_style_color(self, ALGUI_STYLE_EDIT_FILE_BORDER,
                                                        alg_widget_style_color(self, ALG_STYLE_BORDER_COLOR,
                                                                               def_bd, ALG_STATE_NORMAL),
                                                        ALG_STATE_NORMAL);
            const alg_color def_btn = dark ? alg_color{50, 52, 66, 255} : alg_color{236, 239, 245, 255};
            alg_color btn_c = alg_widget_style_color(self, ALGUI_STYLE_EDIT_FILE_BTN_BG, def_btn, ALG_STATE_NORMAL);
            if (s->btn_pressed != 0) btn_c = color_mix(btn_c, alg_color{0, 0, 0, 255}, 0.14f);
            else if (s->btn_hover != 0) btn_c = color_mix(btn_c, dark ? alg_color{255, 255, 255, 255} : alg_color{0, 0, 0, 255}, 0.10f);

            const float radius = alg_widget_style_number(self, ALG_STYLE_BORDER_RADIUS, 4.0f, ALG_STATE_NORMAL);
            alg_canvas_fill_round_rect(canvas, &b, radius, bg);
            alg_canvas_fill_round_rect(canvas, &br, std::max(0.0f, radius - 1.0f), btn_c);

            // 分隔线
            const alg_rect sep{br.x, b.y + 2.0f, 1.0f, std::max(0.0f, b.h - 4.0f)};
            alg_canvas_fill_rect(canvas, &sep, bd);

            // 只读模式直接绘制路径。
            if (s->editable == 0 && !s->path_value.empty()) {
                const alg_rect tr{b.x + 8.0f, b.y, std::max(0.0f, br.x - (b.x + 12.0f)), b.h};
                alg_canvas_push_clip_rect(canvas, &tr);
                alg_canvas_draw_text(canvas, self, s->path_value.c_str(), &tr, fg,
                                     ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE);
                alg_canvas_pop_clip(canvas);
            }

            // 右侧 "..." 文字
            alg_canvas_draw_text(canvas, self, "...", &br, fg, ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE);
            alg_canvas_stroke_round_rect(canvas, &b, radius, bd, 1.0f);
            return 1;
        }
        case ALG_WE_POINTER_MOVE: {
            const float wx = b.x + info->x;
            const int32_t on_btn = (s->editable == 0 || wx >= br.x) ? 1 : 0;
            if (on_btn != s->btn_hover) {
                s->btn_hover = on_btn;
                alg_widget_invalidate(self);
            }
            return 1;
        }
        case ALG_WE_POINTER_LEAVE: {
            if (s->btn_hover != 0 || s->btn_pressed != 0) {
                s->btn_hover = 0;
                s->btn_pressed = 0;
                alg_widget_invalidate(self);
            }
            return 0;
        }
        case ALG_WE_POINTER_DOWN: {
            const float wx = b.x + info->x;
            if (s->editable == 0 || wx >= br.x) {
                s->btn_pressed = 1;
                alg_widget_invalidate(self);
                ef_open_browse(self, *s);
                s->btn_pressed = 0;
                return 1;
            }
            return 0;
        }
        case ALG_WE_POINTER_UP: {
            if (s->btn_pressed != 0) {
                s->btn_pressed = 0;
                alg_widget_invalidate(self);
            }
            return 0;
        }
        case ALG_WE_CURSOR_QUERY: {
            const float wx = b.x + info->x;
            return (s->editable == 0 || wx >= br.x) ? ALG_CURSOR_HAND : ALG_CURSOR_TEXT;
        }
        default:
            return 0;
    }
}

} // namespace

// 公共 C ABI 导出（写在匿名 namespace 之外，保证外部链接）

int32_t algui_file_dialog_ctl_register_self(alg_engine engine) {
    int32_t count = 0;
    {
        alg_widget_class cls{};
        cls.struct_size = sizeof(cls);
        cls.class_name_utf8 = ALGUI_CLASS_FILE_DIALOG;
        cls.user_data_size = static_cast<uint32_t>(sizeof(FileDialogState));
        cls.flags = ALG_WCF_INTERACTIVE;
        cls.cursor = ALG_CURSOR_ARROW;
        cls.proc = &file_dialog_proc;
        if (alg_widget_class_register(engine, &cls) != 0) ++count;
    }
    {
        alg_widget_class cls{};
        cls.struct_size = sizeof(cls);
        cls.class_name_utf8 = ALGUI_CLASS_EDIT_FILE;
        cls.user_data_size = static_cast<uint32_t>(sizeof(EditFileState));
        cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE;
        cls.cursor = ALG_CURSOR_ARROW;
        cls.proc = &edit_file_proc;
        if (alg_widget_class_register(engine, &cls) != 0) ++count;
    }
    return count;
}

extern "C" {

int32_t ALG_CALL algui_file_pattern_match(const char* filename_utf8, const char* pattern_utf8) {
    if (filename_utf8 == nullptr) return 0;
    if (pattern_utf8 == nullptr || pattern_utf8[0] == '\0') return 1;
    return pattern_match_multi(filename_utf8, pattern_utf8) ? 1 : 0;
}

void ALG_CALL algui_file_dialog_measure(uint32_t flags, int32_t* out_w, int32_t* out_h) {
    const int32_t w = (flags & ALG_OFN_NOPLACESBAR) != 0 ? kFileDlgNoPlacesW : kFileDlgDefW;
    if (out_w != nullptr) *out_w = w;
    if (out_h != nullptr) *out_h = kFileDlgDefH;
}

alg_widget ALG_CALL algui_file_dialog_create(alg_widget parent,
                                              const alg_file_dialog_desc* desc,
                                              algui_file_dialog_done_fn on_done,
                                              void* user) {
    if (!parent || (desc && algui::abi::declared_size(desc) < sizeof(*desc))) return 0;
    const uint32_t flags = desc != nullptr ? desc->flags : 0u;
    int32_t def_w = kFileDlgDefW;
    int32_t def_h = kFileDlgDefH;
    algui_file_dialog_measure(flags, &def_w, &def_h);
    const alg_rect r{0.0f, 0.0f, static_cast<float>(def_w), static_cast<float>(def_h)};

    alg_widget w = alg_widget_create_ex(parent, ALGUI_CLASS_FILE_DIALOG, &r);
    if (w == 0) return 0;
    FileDialogState* s = fd_of(w);
    if (s == 0) return 0;

    s->on_done = on_done;
    s->user = user;
    if (desc != nullptr) {
        s->mode = (desc->mode >= ALGUI_FILE_DLG_OPEN && desc->mode <= ALGUI_FILE_DLG_FOLDER)
                      ? desc->mode
                      : ALGUI_FILE_DLG_OPEN;
        s->flags = desc->flags;
        if (desc->title_utf8 != nullptr && desc->title_utf8[0] != '\0') {
            s->title = desc->title_utf8;
        }
        if (desc->default_ext_utf8 != nullptr) {
            s->default_ext = desc->default_ext_utf8;
            if (!s->default_ext.empty() && s->default_ext[0] == '.') s->default_ext.erase(0, 1);
        }
        s->filter_index = desc->filter_index;
        s->view_mode = (desc->view_mode >= ALG_LIST_VIEW_REPORT && desc->view_mode <= ALG_LIST_VIEW_TILE)
                           ? desc->view_mode
                           : ALG_LIST_VIEW_REPORT;
    }
    if (s->title.empty()) {
        s->title = (s->mode == ALGUI_FILE_DLG_SAVE)   ? "另存为"
                 : (s->mode == ALGUI_FILE_DLG_FOLDER) ? "选择文件夹"
                                                      : "打开";
    }

    fd_parse_filters(*s, desc != nullptr ? desc->filters_utf8 : nullptr);
    fd_init_children(w, *s);

    alg_widget_set_text(s->lbl_title, s->title.c_str());
    if (s->cmb_filter != 0) {
        s->suppress = 1;
        algui_combo_box_set_model(s->cmb_filter, &s->filter_model);
        algui_combo_box_set_selected(s->cmb_filter, s->filter_index);
        s->suppress = 0;
    }
    if (desc != 0 && desc->initial_file_utf8 != 0 && s->edit_filename != 0) {
        alg_widget_set_text(s->edit_filename, desc->initial_file_utf8);
    }

    fd_apply_view_mode(w, *s, s->view_mode);

    std::error_code ec;
    std::string start_dir;
    if (desc != nullptr && desc->initial_dir_utf8 != nullptr && desc->initial_dir_utf8[0] != '\0') {
        const fs::path cand = path_from_utf8(desc->initial_dir_utf8);
        if (fs::is_directory(cand, ec)) start_dir = normalize_dir_utf8(cand);
    }
    if (start_dir.empty()) {
        start_dir = normalize_dir_utf8(fs::current_path(ec));
    }
    fd_navigate(w, *s, start_dir, true);
    fd_layout(w, *s);
    fd_apply_theme(w, *s);
    return w;
}

int32_t ALG_CALL algui_file_dialog_navigate(alg_widget dialog, const char* dir_utf8) {
    FileDialogState* s = fd_of(dialog);
    if (s == nullptr || dir_utf8 == nullptr || dir_utf8[0] == '\0') return 0;
    return fd_navigate(dialog, *s, dir_utf8, true) ? 1 : 0;
}

int32_t ALG_CALL algui_file_dialog_directory(alg_widget dialog, char* buf, int32_t cap) {
    const FileDialogState* s = fd_of(dialog);
    if (s == nullptr) return 0;
    return copy_str_out(s->current_dir, buf, cap);
}

int32_t ALG_CALL algui_file_dialog_go_back(alg_widget dialog) {
    FileDialogState* s = fd_of(dialog);
    if (s == nullptr || s->nav_index <= 0) return 0;
    --s->nav_index;
    const std::string target = s->nav_history[static_cast<size_t>(s->nav_index)];
    return fd_navigate(dialog, *s, target, /*record_history=*/false) ? 1 : 0;
}

int32_t ALG_CALL algui_file_dialog_go_up(alg_widget dialog) {
    FileDialogState* s = fd_of(dialog);
    if (s == nullptr || s->current_dir.empty()) return 0;
    const fs::path cur = path_from_utf8(s->current_dir);
    const fs::path par = cur.parent_path();
    if (par.empty() || par == cur) return 0;
    return fd_navigate(dialog, *s, normalize_dir_utf8(par), /*record_history=*/true) ? 1 : 0;
}

void ALG_CALL algui_file_dialog_set_view_mode(alg_widget dialog, int32_t view_mode) {
    FileDialogState* s = fd_of(dialog);
    if (s != nullptr) fd_apply_view_mode(dialog, *s, view_mode);
}

int32_t ALG_CALL algui_file_dialog_view_mode(alg_widget dialog) {
    const FileDialogState* s = fd_of(dialog);
    return s != nullptr ? s->view_mode : ALG_LIST_VIEW_REPORT;
}

int32_t ALG_CALL algui_file_dialog_set_filter_index(alg_widget dialog, int32_t index) {
    FileDialogState* s = fd_of(dialog);
    if (s == nullptr || index < 0 || index >= static_cast<int32_t>(s->filters.size())) return 0;
    s->filter_index = index;
    s->custom_wildcard.clear();
    if (s->cmb_filter != 0) {
        s->suppress = 1;
        algui_combo_box_set_selected(s->cmb_filter, index);
        s->suppress = 0;
    }
    fd_refresh_entries(dialog, *s);
    return 1;
}

int32_t ALG_CALL algui_file_dialog_selected_count(alg_widget dialog) {
    const FileDialogState* s = fd_of(dialog);
    return s != nullptr ? static_cast<int32_t>(s->selected_paths.size()) : 0;
}

int32_t ALG_CALL algui_file_dialog_selected_path(alg_widget dialog, int32_t index,
                                                 char* buf, int32_t cap) {
    const FileDialogState* s = fd_of(dialog);
    if (s == nullptr || index < 0 || index >= static_cast<int32_t>(s->selected_paths.size())) {
        return 0;
    }
    return copy_str_out(s->selected_paths[static_cast<size_t>(index)], buf, cap);
}

int32_t ALG_CALL algui_file_dialog_result(alg_widget dialog,
                                          alg_file_dialog_result* out_result) {
    const FileDialogState* s = fd_of(dialog);
    if (s == nullptr || !algui::abi::output_fits(out_result)) return 0;
    *out_result = s->result;
    return s->finished != 0 ? 1 : 0;
}

void ALG_CALL algui_file_dialog_accept(alg_widget dialog) {
    FileDialogState* s = fd_of(dialog);
    if (s != nullptr) fd_accept_impl(dialog, *s);
}

void ALG_CALL algui_file_dialog_cancel(alg_widget dialog) {
    FileDialogState* s = fd_of(dialog);
    if (s != nullptr) fd_cancel_impl(dialog, *s);
}

alg_widget ALG_CALL algui_file_dialog_part(alg_widget dialog, int32_t part) {
    FileDialogState* s = fd_of(dialog);
    if (s == 0) return 0;
    switch (part) {
        case ALGUI_FILE_DLG_PART_LOCATION:    return s->cmb_location;
        case ALGUI_FILE_DLG_PART_BACK:        return s->btn_back;
        case ALGUI_FILE_DLG_PART_UP:          return s->btn_up;
        case ALGUI_FILE_DLG_PART_NEW_FOLDER:  return s->btn_new_folder;
        case ALGUI_FILE_DLG_PART_VIEW_MODE:   return s->btn_view_mode;
        case ALGUI_FILE_DLG_PART_LIST:        return s->list_view;
        case ALGUI_FILE_DLG_PART_FILENAME:    return s->edit_filename;
        case ALGUI_FILE_DLG_PART_FILTER:      return s->cmb_filter;
        case ALGUI_FILE_DLG_PART_READONLY:    return s->chk_readonly;
        case ALGUI_FILE_DLG_PART_OK:          return s->btn_ok;
        case ALGUI_FILE_DLG_PART_CANCEL:      return s->btn_cancel;
        case ALGUI_FILE_DLG_PART_CONFIRM_YES: return s->btn_confirm_yes;
        case ALGUI_FILE_DLG_PART_CONFIRM_NO:  return s->btn_confirm_no;
        default: return 0;
    }
}

int32_t ALG_CALL algui_file_dialog_has_confirm(alg_widget dialog) {
    const FileDialogState* s = fd_of(dialog);
    return (s != nullptr && s->confirm_kind != ConfirmKind::None) ? 1 : 0;
}

// ALGUI_CLASS_EDIT_FILE 公开 API

alg_widget ALG_CALL algui_edit_file_create(alg_widget parent, const alg_rect* bounds) {
    if (parent == 0) return 0;
    const alg_rect def{0.0f, 0.0f, 260.0f, 28.0f};
    alg_widget w = alg_widget_create_ex(parent, ALGUI_CLASS_EDIT_FILE,
                                         bounds != nullptr ? bounds : &def);
    if (EditFileState* s = ef_of(w)) {
        ef_layout(w, *s);
        ef_sync_edit_theme(w, *s);
    }
    return w;
}

void ALG_CALL algui_edit_file_set_mode(alg_widget widget, int32_t mode) {
    if (EditFileState* s = ef_of(widget)) {
        s->mode = (mode >= ALGUI_FILE_DLG_OPEN && mode <= ALGUI_FILE_DLG_FOLDER)
                      ? mode
                      : ALGUI_FILE_DLG_OPEN;
    }
}

void ALG_CALL algui_edit_file_set_filters(alg_widget widget, const char* filters_utf8,
                                          int32_t filter_index) {
    if (EditFileState* s = ef_of(widget)) {
        s->filters = filters_utf8 != nullptr ? filters_utf8 : "";
        s->filter_index = filter_index >= 0 ? filter_index : 0;
    }
}

void ALG_CALL algui_edit_file_set_default_dir(alg_widget widget, const char* dir_utf8) {
    if (EditFileState* s = ef_of(widget)) {
        s->default_dir = dir_utf8 != nullptr ? dir_utf8 : "";
    }
}

void ALG_CALL algui_edit_file_set_relative_dir(alg_widget widget, const char* base_dir_utf8) {
    if (EditFileState* s = ef_of(widget)) {
        s->relative_dir = base_dir_utf8 != nullptr ? base_dir_utf8 : "";
    }
}

void ALG_CALL algui_edit_file_set_editable(alg_widget widget, int32_t editable) {
    if (EditFileState* s = ef_of(widget)) {
        s->editable = editable != 0 ? 1 : 0;
        if (s->edit != 0) {
            if (s->editable == 0) {
                const char* cur = alg_widget_get_text(s->edit);
                if (cur != nullptr && cur[0] != '\0') s->path_value = cur;
            } else {
                alg_widget_set_text(s->edit, s->path_value.c_str());
            }
        }
        ef_layout(widget, *s);
        alg_widget_invalidate(widget);
    }
}

int32_t ALG_CALL algui_edit_file_editable(alg_widget widget) {
    const EditFileState* s = ef_of(widget);
    return s != nullptr ? s->editable : 0;
}

void ALG_CALL algui_edit_file_set_path(alg_widget widget, const char* path_utf8) {
    if (EditFileState* s = ef_of(widget)) {
        s->path_value = path_utf8 != nullptr ? path_utf8 : "";
        if (s->edit != 0) alg_widget_set_text(s->edit, s->path_value.c_str());
        alg_widget_invalidate(widget);
    }
}

int32_t ALG_CALL algui_edit_file_path(alg_widget widget, char* buf, int32_t cap) {
    const EditFileState* s = ef_of(widget);
    if (s == nullptr) return 0;
    std::string cur = s->path_value;
    if (s->editable != 0 && s->edit != 0) {
        const char* t = alg_widget_get_text(s->edit);
        if (t != nullptr) cur = t;
    }
    return copy_str_out(cur, buf, cap);
}

void ALG_CALL algui_edit_file_browse(alg_widget widget) {
    if (EditFileState* s = ef_of(widget)) ef_open_browse(widget, *s);
}

void ALG_CALL algui_edit_file_on_change(alg_widget widget, algui_edit_file_change_fn fn,
                                        void* user) {
    if (EditFileState* s = ef_of(widget)) {
        s->on_change = fn;
        s->change_user = user;
    }
}

alg_widget ALG_CALL algui_edit_file_edit_part(alg_widget widget) {
    EditFileState* s = ef_of(widget);
    return s != 0 ? s->edit : 0;
}

} // extern "C"
