
//  CSS 样式表：基于 vendored Lexbor v3.0.1 (W3C CSS Syntax Level 3) 的词法与解析适配层
//
//  职责边界（与 src/decl/json_value.cpp 封装 yyjson 完全对称）：
//    * 词法切分（注释、转义、字符串、数字/维度/百分比、函数、括号、#色值、@规则）：
//      全部交由 third_party/lexbor（lxb_css_syntax_tokenizer_t）按 W3C CSS3 标准完成；
//    * 本文件只做 AlGUI 语义适配：状态槽伪类映射、特异性计算、var() 递归展开、
//      布局/边框简写展开、中文行号诊断与层叠求值。

#include "decl/stylesheet.h"

#include <lexbor/css/syntax/tokenizer.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <tuple>

namespace alg::decl {

namespace {

std::string to_lower_ascii(std::string_view s) {
    std::string out(s);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

std::string trimmed(std::string_view text) {
    size_t b = 0;
    size_t e = text.size();
    while (b < e && (text[b] == ' ' || text[b] == '\t' || text[b] == '\r' || text[b] == '\n')) ++b;
    while (e > b && (text[e - 1] == ' ' || text[e - 1] == '\t' || text[e - 1] == '\r' || text[e - 1] == '\n')) --e;
    return std::string(text.substr(b, e - b));
}

struct LineMap {
    std::vector<size_t> starts;
    const char* base = nullptr;
    size_t len = 0;

    explicit LineMap(std::string_view src) : base(src.data()), len(src.size()) {
        starts.push_back(0);
        for (size_t i = 0; i < src.size(); ++i) {
            if (src[i] == '\n') starts.push_back(i + 1);
        }
    }

    void locate(const lxb_char_t* ptr, int& line, int& col) const {
        if (ptr == nullptr || base == nullptr) {
            line = 1;
            col = 1;
            return;
        }
        const ptrdiff_t diff = reinterpret_cast<const char*>(ptr) - base;
        const size_t off = diff < 0 ? 0 : std::min(static_cast<size_t>(diff), len);
        auto it = std::upper_bound(starts.begin(), starts.end(), off);
        const size_t idx = (it == starts.begin()) ? 0 : static_cast<size_t>((it - starts.begin()) - 1);
        line = static_cast<int>(idx) + 1;
        col = static_cast<int>(off - starts[idx]) + 1;
    }
};

struct CssTok {
    lxb_css_syntax_token_type_t type = LXB_CSS_SYNTAX_TOKEN_UNDEF;
    std::string text;      ///< 解码后的语义文本（IDENT/FUNCTION/AT_KEYWORD/HASH/STRING/URL/DIMENSION单位）
    std::string raw;       ///< 原始源码片段
    double      number = 0.0;
    uint32_t    delim = 0;
    int         line = 1;
    int         col = 1;
};

/// 调用 Lexbor W3C CSS Syntax Level 3 分词器，将输入 CSS 一次切分为值语义 token 列表。
bool tokenize_css(std::string_view css, std::vector<CssTok>& out) {
    out.clear();
    lxb_css_syntax_tokenizer_t* tkz = lxb_css_syntax_tokenizer_create();
    if (tkz == nullptr) return false;
    if (lxb_css_syntax_tokenizer_init(tkz) != LXB_STATUS_OK) {
        lxb_css_syntax_tokenizer_destroy(tkz);
        return false;
    }
    tkz->with_comment = false; // 自动剥离标准 /* ... */ 注释
    lxb_css_syntax_tokenizer_buffer_set(
        tkz, reinterpret_cast<const lxb_char_t*>(css.data()), css.size());

    const LineMap lmap(css);
    for (;;) {
        lxb_css_syntax_token_t* tok = lxb_css_syntax_token(tkz);
        if (tok == nullptr) {
            lxb_css_syntax_tokenizer_destroy(tkz);
            return false;
        }
        const lxb_css_syntax_token_type_t t = lxb_css_syntax_token_type(tok);
        if (t == LXB_CSS_SYNTAX_TOKEN__EOF || t == LXB_CSS_SYNTAX_TOKEN__END) {
            lxb_css_syntax_token_consume(tkz);
            break;
        }

        CssTok item;
        item.type = t;
        const lxb_css_syntax_token_base_t* base = lxb_css_syntax_token_base(tok);
        lmap.locate(base->begin, item.line, item.col);
        if (base->begin != nullptr && base->length > 0) {
            item.raw.assign(reinterpret_cast<const char*>(base->begin), base->length);
        }

        switch (t) {
            case LXB_CSS_SYNTAX_TOKEN_IDENT:
            case LXB_CSS_SYNTAX_TOKEN_FUNCTION:
            case LXB_CSS_SYNTAX_TOKEN_AT_KEYWORD:
            case LXB_CSS_SYNTAX_TOKEN_HASH:
            case LXB_CSS_SYNTAX_TOKEN_STRING:
            case LXB_CSS_SYNTAX_TOKEN_BAD_STRING:
            case LXB_CSS_SYNTAX_TOKEN_URL:
            case LXB_CSS_SYNTAX_TOKEN_BAD_URL:
            case LXB_CSS_SYNTAX_TOKEN_WHITESPACE: {
                const lxb_css_syntax_token_string_t* s = lxb_css_syntax_token_string(tok);
                if (s->data != nullptr && s->length > 0) {
                    item.text.assign(reinterpret_cast<const char*>(s->data), s->length);
                }
                break;
            }
            case LXB_CSS_SYNTAX_TOKEN_DIMENSION: {
                const lxb_css_syntax_token_dimension_t* dim = lxb_css_syntax_token_dimension(tok);
                item.number = dim->num.num;
                if (dim->str.data != nullptr && dim->str.length > 0) {
                    item.text.assign(reinterpret_cast<const char*>(dim->str.data), dim->str.length);
                }
                // 注意：Lexbor 的 base->length 对 DIMENSION 只覆盖数字还是整段因版本而异；
                // 用数字段 + 单位段精确拼接，避免出现 "10" 缺单位或 "10pxpx" 重复单位。
                if (dim->num.base.begin != nullptr && dim->str.base.begin != nullptr) {
                    const lxb_char_t* p_end = dim->str.base.begin + dim->str.base.length;
                    if (p_end >= dim->num.base.begin) {
                        item.raw.assign(reinterpret_cast<const char*>(dim->num.base.begin),
                                        static_cast<size_t>(p_end - dim->num.base.begin));
                    }
                }
                break;
            }
            case LXB_CSS_SYNTAX_TOKEN_NUMBER:
                item.number = lxb_css_syntax_token_number(tok)->num;
                break;
            case LXB_CSS_SYNTAX_TOKEN_PERCENTAGE:
                item.number = lxb_css_syntax_token_percentage(tok)->num;
                break;
            case LXB_CSS_SYNTAX_TOKEN_DELIM:
                item.delim = lxb_css_syntax_token_delim(tok)->character;
                break;
            default:
                break;
        }
        out.push_back(std::move(item));
        lxb_css_syntax_token_consume(tkz);
    }

    lxb_css_syntax_tokenizer_destroy(tkz);
    return true;
}

/// 十六进制颜色解析（Lexbor HASH token 的 text 不含 '#'）。
bool parse_hex_digits(std::string_view digits, Color& out, std::string& error) {
    auto hex = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    for (char c : digits) {
        if (hex(c) < 0) {
            error = "颜色里出现非法十六进制字符";
            return false;
        }
    }
    if (digits.size() == 3) {
        const int r = hex(digits[0]);
        const int g = hex(digits[1]);
        const int b = hex(digits[2]);
        out = Color{static_cast<uint8_t>(r * 17), static_cast<uint8_t>(g * 17),
                    static_cast<uint8_t>(b * 17), 255};
        return true;
    }
    if (digits.size() == 6 || digits.size() == 8) {
        const int r = hex(digits[0]) * 16 + hex(digits[1]);
        const int g = hex(digits[2]) * 16 + hex(digits[3]);
        const int b = hex(digits[4]) * 16 + hex(digits[5]);
        const int a = digits.size() == 8 ? hex(digits[6]) * 16 + hex(digits[7]) : 255;
        out = Color{static_cast<uint8_t>(r), static_cast<uint8_t>(g),
                    static_cast<uint8_t>(b), static_cast<uint8_t>(a)};
        return true;
    }
    error = "#颜色支持 #RGB / #RRGGBB / #RRGGBBAA，长度不合法";
    return false;
}

/// 从 Lexbor token 列表重建规范字符串（保留括号、逗号与单空格）。
std::string join_tokens_raw(const std::vector<CssTok>& toks, size_t begin, size_t end) {
    std::string out;
    for (size_t i = begin; i < end; ++i) {
        const CssTok& tk = toks[i];
        if (tk.type == LXB_CSS_SYNTAX_TOKEN_WHITESPACE) {
            if (!out.empty() && out.back() != ' ') out.push_back(' ');
        } else {
            out += tk.raw;
        }
    }
    return trimmed(out);
}

/// 用 Lexbor token 按空白拆出顶层多值项（括号内如 rgba(1,2,3,0.5) / sweep(...) 保持整体不拆分）。
std::vector<std::string> split_top_level_items(std::string_view text) {
    std::vector<CssTok> toks;
    std::vector<std::string> items;
    if (!tokenize_css(text, toks)) return items;

    size_t i = 0;
    while (i < toks.size()) {
        while (i < toks.size() && toks[i].type == LXB_CSS_SYNTAX_TOKEN_WHITESPACE) ++i;
        if (i >= toks.size()) break;
        const size_t start = i;
        int depth = 0;
        while (i < toks.size()) {
            const auto t = toks[i].type;
            if (t == LXB_CSS_SYNTAX_TOKEN_FUNCTION ||
                t == LXB_CSS_SYNTAX_TOKEN_L_PARENTHESIS ||
                t == LXB_CSS_SYNTAX_TOKEN_LS_BRACKET ||
                t == LXB_CSS_SYNTAX_TOKEN_LC_BRACKET) {
                ++depth;
            } else if (t == LXB_CSS_SYNTAX_TOKEN_R_PARENTHESIS ||
                       t == LXB_CSS_SYNTAX_TOKEN_RS_BRACKET ||
                       t == LXB_CSS_SYNTAX_TOKEN_RC_BRACKET) {
                if (depth > 0) --depth;
            } else if (depth == 0 && t == LXB_CSS_SYNTAX_TOKEN_WHITESPACE) {
                break;
            }
            ++i;
        }
        std::string piece = join_tokens_raw(toks, start, i);
        if (!piece.empty()) items.push_back(std::move(piece));
    }
    return items;
}

bool is_unitless_number_token(std::string_view text) {
    std::vector<CssTok> toks;
    if (!tokenize_css(text, toks)) return false;
    size_t n_meaningful = 0;
    bool is_num = false;
    for (const CssTok& tk : toks) {
        if (tk.type == LXB_CSS_SYNTAX_TOKEN_WHITESPACE) continue;
        ++n_meaningful;
        is_num = (tk.type == LXB_CSS_SYNTAX_TOKEN_NUMBER);
    }
    return n_meaningful == 1 && is_num;
}

bool is_numeric_or_length_token(std::string_view text) {
    std::vector<CssTok> toks;
    if (!tokenize_css(text, toks)) return false;
    size_t n_meaningful = 0;
    bool ok = false;
    for (const CssTok& tk : toks) {
        if (tk.type == LXB_CSS_SYNTAX_TOKEN_WHITESPACE) continue;
        ++n_meaningful;
        if (tk.type == LXB_CSS_SYNTAX_TOKEN_NUMBER) {
            ok = true;
        } else if (tk.type == LXB_CSS_SYNTAX_TOKEN_DIMENSION) {
            const std::string u = to_lower_ascii(tk.text);
            ok = (u == "px" || u == "ms" || u == "s" || u == "deg");
        }
    }
    return n_meaningful == 1 && ok;
}


//  Lexbor 驱动的样式表解析器

class Parser {
public:
    Parser(std::string_view src, Diagnostics& diags)
        : diags_(diags) {
        if (!tokenize_css(src, toks_)) {
            diags_.push_back({Diagnostic::Level::Error, 1, 1, "Lexbor CSS 分词器初始化或分词失败"});
        }
    }

    void parse() {
        skip_ws();
        while (!eof()) {
            if (cur().type == LXB_CSS_SYNTAX_TOKEN_AT_KEYWORD) {
                const CssTok& at = cur();
                diags_.push_back({Diagnostic::Level::Error, at.line, at.col,
                                  "不支持 @" + at.text + "（本实现只有选择器与声明，没有媒体查询/import）"});
                ++pos_;
                skip_at_rule_body();
                skip_ws();
                continue;
            }
            Rule rule;
            rule.order = next_rule_order_++;
            const bool sel_ok = parse_selector_list(rule);
            skip_ws();
            if (!sel_ok) {
                skip_to_after_block();
                skip_ws();
                continue;
            }
            if (eof() || cur().type != LXB_CSS_SYNTAX_TOKEN_LC_BRACKET) {
                const int ln = eof() ? last_line() : cur().line;
                const int cl = eof() ? last_col() : cur().col;
                diags_.push_back({Diagnostic::Level::Error, ln, cl, "选择器后面缺少 '{'"});
                skip_to_after_block();
                skip_ws();
                continue;
            }
            ++pos_; // '{'
            parse_declarations(rule);
            if (!eof() && cur().type == LXB_CSS_SYNTAX_TOKEN_RC_BRACKET) {
                ++pos_;
            } else {
                diags_.push_back({Diagnostic::Level::Error, last_line(), last_col(),
                                  "规则缺少收尾的 '}'"});
            }
            if (rule.declarations.empty() && !rule.selectors.empty()) {
                diags_.push_back({Diagnostic::Level::Warning, last_line(), last_col(),
                                  "这条规则没有任何声明（空规则）"});
            }
            if (!rule.selectors.empty()) rules.push_back(std::move(rule));
            skip_ws();
        }
    }

    std::vector<Rule> rules;
    std::vector<Declaration> variables;

private:
    bool eof() const { return pos_ >= toks_.size(); }
    const CssTok& cur() const { return toks_[pos_]; }
    int last_line() const { return toks_.empty() ? 1 : toks_.back().line; }
    int last_col() const { return toks_.empty() ? 1 : toks_.back().col; }

    void skip_ws() {
        while (!eof() && cur().type == LXB_CSS_SYNTAX_TOKEN_WHITESPACE) ++pos_;
    }

    void skip_at_rule_body() {
        int depth = 0;
        while (!eof()) {
            const auto t = cur().type;
            if (t == LXB_CSS_SYNTAX_TOKEN_LC_BRACKET) {
                ++depth;
                ++pos_;
            } else if (t == LXB_CSS_SYNTAX_TOKEN_RC_BRACKET) {
                ++pos_;
                if (--depth <= 0) return;
            } else if (t == LXB_CSS_SYNTAX_TOKEN_SEMICOLON && depth == 0) {
                ++pos_;
                return;
            } else {
                ++pos_;
            }
        }
    }

    void skip_to_after_block() {
        int depth = 0;
        while (!eof()) {
            const auto t = cur().type;
            if (t == LXB_CSS_SYNTAX_TOKEN_LC_BRACKET) {
                ++depth;
                ++pos_;
            } else if (t == LXB_CSS_SYNTAX_TOKEN_RC_BRACKET) {
                ++pos_;
                if (depth <= 1) return;
                --depth;
            } else {
                ++pos_;
            }
        }
    }

    void skip_to_decl_end() {
        int depth = 0;
        while (!eof()) {
            const auto t = cur().type;
            if (t == LXB_CSS_SYNTAX_TOKEN_FUNCTION ||
                t == LXB_CSS_SYNTAX_TOKEN_L_PARENTHESIS ||
                t == LXB_CSS_SYNTAX_TOKEN_LS_BRACKET ||
                t == LXB_CSS_SYNTAX_TOKEN_LC_BRACKET) {
                ++depth;
                ++pos_;
            } else if (t == LXB_CSS_SYNTAX_TOKEN_R_PARENTHESIS ||
                       t == LXB_CSS_SYNTAX_TOKEN_RS_BRACKET) {
                if (depth > 0) --depth;
                ++pos_;
            } else if (t == LXB_CSS_SYNTAX_TOKEN_RC_BRACKET) {
                if (depth == 0) return;
                --depth;
                ++pos_;
            } else if (t == LXB_CSS_SYNTAX_TOKEN_SEMICOLON && depth == 0) {
                ++pos_;
                return;
            } else {
                ++pos_;
            }
        }
    }

    // 选择器列表（由 Lexbor token 驱动，完整支持 W3C 转义与组合器检测）
    bool parse_selector_list(Rule& rule) {
        for (;;) {
            skip_ws();
            Selector selector;
            if (!parse_selector(selector)) return false;
            rule.selectors.push_back(std::move(selector));
            skip_ws();
            if (!eof() && cur().type == LXB_CSS_SYNTAX_TOKEN_COMMA) {
                ++pos_;
                continue;
            }
            return true;
        }
    }

    static bool is_selector_atom_start(const CssTok& tk) {
        if (tk.type == LXB_CSS_SYNTAX_TOKEN_IDENT ||
            tk.type == LXB_CSS_SYNTAX_TOKEN_HASH ||
            tk.type == LXB_CSS_SYNTAX_TOKEN_COLON) {
            return true;
        }
        return tk.type == LXB_CSS_SYNTAX_TOKEN_DELIM &&
               (tk.delim == '.' || tk.delim == '*');
    }

    bool parse_selector(Selector& selector) {
        if (eof()) return false;
        const int line = cur().line;
        const int column = cur().col;
        bool got_any = false;

        while (!eof()) {
            const auto t = cur().type;
            if (t == LXB_CSS_SYNTAX_TOKEN_LC_BRACKET ||
                t == LXB_CSS_SYNTAX_TOKEN_COMMA ||
                t == LXB_CSS_SYNTAX_TOKEN_RC_BRACKET) {
                break;
            }
            if (t == LXB_CSS_SYNTAX_TOKEN_WHITESPACE) {
                const int ws_line = cur().line;
                const int ws_col = cur().col;
                skip_ws();
                if (eof() || cur().type == LXB_CSS_SYNTAX_TOKEN_LC_BRACKET ||
                    cur().type == LXB_CSS_SYNTAX_TOKEN_COMMA ||
                    cur().type == LXB_CSS_SYNTAX_TOKEN_RC_BRACKET) {
                    break;
                }
                if (got_any && is_selector_atom_start(cur())) {
                    diags_.push_back({Diagnostic::Level::Error, ws_line, ws_col,
                                      "不支持后代/组合选择器（'A B'、'A > B' 这类）"});
                    return false;
                }
                continue;
            }

            if (t == LXB_CSS_SYNTAX_TOKEN_HASH) {
                if (cur().text.empty()) {
                    diags_.push_back({Diagnostic::Level::Error, line, column, "'#' 后面缺少 id"});
                    return false;
                }
                selector.id = cur().text;
                selector.specificity += 100;
                ++pos_;
                got_any = true;
            } else if (t == LXB_CSS_SYNTAX_TOKEN_DELIM && cur().delim == '.') {
                ++pos_;
                if (eof() || cur().type != LXB_CSS_SYNTAX_TOKEN_IDENT || cur().text.empty()) {
                    diags_.push_back({Diagnostic::Level::Error, line, column, "'.' 后面缺少类名"});
                    return false;
                }
                selector.classes.push_back(cur().text);
                selector.specificity += 10;
                ++pos_;
                got_any = true;
            } else if (t == LXB_CSS_SYNTAX_TOKEN_COLON) {
                ++pos_;
                if (eof() || cur().type != LXB_CSS_SYNTAX_TOKEN_IDENT || cur().text.empty()) {
                    diags_.push_back({Diagnostic::Level::Error, line, column, "':' 后面缺少伪类名"});
                    return false;
                }
                const std::string pseudo = cur().text;
                ++pos_;
                if (pseudo == "root") {
                    selector.pseudo = pseudo;
                    selector.variables_only = true;
                    selector.specificity += 10;
                } else {
                    const int32_t state = pseudo_state(pseudo);
                    if (state < 0) {
                        diags_.push_back({Diagnostic::Level::Error, line, column,
                                          "不认识的伪类 ':" + pseudo +
                                              "'（支持 :root :normal :hover :pressed/:active "
                                              ":checked :disabled :focus）"});
                        return false;
                    }
                    if (!selector.pseudo.empty()) {
                        diags_.push_back({Diagnostic::Level::Warning, line, column,
                                          "暂不支持多伪类组合，只取第一个 ':" + selector.pseudo + "'"});
                    } else {
                        selector.pseudo = pseudo;
                        selector.state = state;
                        selector.specificity += 10;
                    }
                }
                got_any = true;
            } else if (t == LXB_CSS_SYNTAX_TOKEN_DELIM && cur().delim == '*') {
                ++pos_;
                got_any = true;
            } else if (t == LXB_CSS_SYNTAX_TOKEN_IDENT) {
                if (!selector.type.empty()) {
                    diags_.push_back({Diagnostic::Level::Error, line, column,
                                      "选择器里出现了两个类型名（本实现不支持后代/子代组合器）"});
                    return false;
                }
                // Lexbor 已按 W3C CSS3 自动反转义 algui\.edit_box → "algui.edit_box"
                selector.type = cur().text;
                selector.specificity += 1;
                ++pos_;
                got_any = true;
            } else {
                const std::string bad = cur().raw.empty() ? "?" : cur().raw;
                diags_.push_back({Diagnostic::Level::Error, cur().line, cur().col,
                                  "选择器里出现不支持的符号 '" + bad +
                                      "'（不支持后代/子代/相邻组合器）"});
                return false;
            }
        }
        return got_any;
    }

    // 声明块（Lexbor token 驱动，完整支持嵌套函数、!important 与漏分号诊断）
    void parse_declarations(Rule& rule) {
        for (;;) {
            skip_ws();
            if (eof() || cur().type == LXB_CSS_SYNTAX_TOKEN_RC_BRACKET) return;
            if (cur().type == LXB_CSS_SYNTAX_TOKEN_SEMICOLON) {
                ++pos_;
                continue;
            }

            const int line = cur().line;
            const int column = cur().col;
            if (cur().type != LXB_CSS_SYNTAX_TOKEN_IDENT) {
                diags_.push_back({Diagnostic::Level::Error, line, column, "声明缺少属性名"});
                skip_to_decl_end();
                continue;
            }
            const std::string name = cur().text;
            ++pos_;

            skip_ws();
            if (eof() || cur().type != LXB_CSS_SYNTAX_TOKEN_COLON) {
                diags_.push_back({Diagnostic::Level::Error, line, column,
                                  "属性 '" + name + "' 后面缺少 ':'"});
                skip_to_decl_end();
                continue;
            }
            ++pos_; // ':'

            // 收集声明值 token 直至顶层 ';' 或 '}'
            const size_t val_begin = pos_;
            int depth = 0;
            bool saw_extra_colon = false;
            int colon_line = line;
            int colon_col = column;
            while (!eof()) {
                const auto t = cur().type;
                if (t == LXB_CSS_SYNTAX_TOKEN_FUNCTION ||
                    t == LXB_CSS_SYNTAX_TOKEN_L_PARENTHESIS ||
                    t == LXB_CSS_SYNTAX_TOKEN_LS_BRACKET ||
                    t == LXB_CSS_SYNTAX_TOKEN_LC_BRACKET) {
                    ++depth;
                    ++pos_;
                } else if (t == LXB_CSS_SYNTAX_TOKEN_R_PARENTHESIS ||
                           t == LXB_CSS_SYNTAX_TOKEN_RS_BRACKET) {
                    if (depth > 0) --depth;
                    ++pos_;
                } else if (t == LXB_CSS_SYNTAX_TOKEN_RC_BRACKET) {
                    if (depth == 0) break;
                    --depth;
                    ++pos_;
                } else if (t == LXB_CSS_SYNTAX_TOKEN_SEMICOLON && depth == 0) {
                    break;
                } else {
                    if (depth == 0 && t == LXB_CSS_SYNTAX_TOKEN_COLON && !saw_extra_colon) {
                        saw_extra_colon = true;
                        colon_line = cur().line;
                        colon_col = cur().col;
                    }
                    ++pos_;
                }
            }
            size_t val_end = pos_;
            if (!eof() && cur().type == LXB_CSS_SYNTAX_TOKEN_SEMICOLON) ++pos_;

            // 尾部 `!important` 剥离并报警告（标准 CSS 语义）
            size_t trim_end = val_end;
            while (trim_end > val_begin && toks_[trim_end - 1].type == LXB_CSS_SYNTAX_TOKEN_WHITESPACE) {
                --trim_end;
            }
            if (trim_end >= val_begin + 2 &&
                toks_[trim_end - 1].type == LXB_CSS_SYNTAX_TOKEN_IDENT &&
                to_lower_ascii(toks_[trim_end - 1].text) == "important") {
                size_t bang = trim_end - 1;
                while (bang > val_begin && toks_[bang - 1].type == LXB_CSS_SYNTAX_TOKEN_WHITESPACE) {
                    --bang;
                }
                if (bang > val_begin &&
                    toks_[bang - 1].type == LXB_CSS_SYNTAX_TOKEN_DELIM &&
                    toks_[bang - 1].delim == '!') {
                    const int bline = toks_[bang - 1].line;
                    const int bcol = toks_[bang - 1].col;
                    val_end = bang - 1;
                    diags_.push_back({Diagnostic::Level::Warning, bline, bcol,
                                      "暂不支持 !important（特异性 + 出现顺序才是本实现的层叠规则）"});
                }
            }

            if (saw_extra_colon) {
                diags_.push_back({Diagnostic::Level::Error, colon_line, colon_col,
                                  "属性 '" + name + "' 的值里出现多余的 ':'（看起来是上一条声明漏了 ';'：值里混进了下一个 ':'）"});
                continue;
            }

            const std::string raw = join_tokens_raw(toks_, val_begin, val_end);
            if (raw.empty()) {
                diags_.push_back({Diagnostic::Level::Error, line, column,
                                  "属性 '" + name + "' 没有值"});
            } else {
                Declaration decl;
                decl.name = name;
                decl.value.text = raw;
                decl.order = rule.declarations.size();
                rule.declarations.push_back(std::move(decl));
            }
        }
    }

public:
    /// 用 Lexbor token 递归展开文本中所有 var(--name[, fallback])（支持嵌套函数内引用）。
    bool expand_vars_text(const std::string& raw, std::string& out, int depth) {
        if (depth > 8) {
            diags_.push_back({Diagnostic::Level::Error, 1, 1, "var() 嵌套过深（可能有循环引用）"});
            return false;
        }
        std::vector<CssTok> vtoks;
        if (!tokenize_css(raw, vtoks)) {
            out = trimmed(raw);
            return true;
        }
        std::string result;
        for (size_t i = 0; i < vtoks.size(); ) {
            if (vtoks[i].type == LXB_CSS_SYNTAX_TOKEN_FUNCTION &&
                to_lower_ascii(vtoks[i].text) == "var") {
                // 查找匹配的 ')'
                const size_t body_start = i + 1;
                size_t scan = body_start;
                int paren = 1;
                while (scan < vtoks.size() && paren > 0) {
                    const auto t = vtoks[scan].type;
                    if (t == LXB_CSS_SYNTAX_TOKEN_FUNCTION ||
                        t == LXB_CSS_SYNTAX_TOKEN_L_PARENTHESIS) {
                        ++paren;
                    } else if (t == LXB_CSS_SYNTAX_TOKEN_R_PARENTHESIS) {
                        --paren;
                    }
                    ++scan;
                }
                if (paren != 0) {
                    result += join_tokens_raw(vtoks, i, vtoks.size());
                    break;
                }
                const size_t body_end = scan - 1;
                // 找顶层第一个逗号
                size_t comma = body_end;
                int inner_p = 0;
                for (size_t k = body_start; k < body_end; ++k) {
                    const auto t = vtoks[k].type;
                    if (t == LXB_CSS_SYNTAX_TOKEN_FUNCTION ||
                        t == LXB_CSS_SYNTAX_TOKEN_L_PARENTHESIS) ++inner_p;
                    else if (t == LXB_CSS_SYNTAX_TOKEN_R_PARENTHESIS && inner_p > 0) --inner_p;
                    else if (t == LXB_CSS_SYNTAX_TOKEN_COMMA && inner_p == 0) { comma = k; break; }
                }
                const std::string name = join_tokens_raw(vtoks, body_start, comma);
                const std::string fallback = (comma < body_end)
                                                 ? join_tokens_raw(vtoks, comma + 1, body_end)
                                                 : std::string{};
                std::string expanded;
                if (const Declaration* var = find_variable(name)) {
                    if (!expand_vars_text(var->value.text, expanded, depth + 1)) return false;
                } else if (!fallback.empty()) {
                    if (!expand_vars_text(fallback, expanded, depth + 1)) return false;
                } else {
                    diags_.push_back({Diagnostic::Level::Error, vtoks[i].line, vtoks[i].col,
                                      "变量 '" + name + "' 没有定义，也没有给 var() 的缺省值"});
                    return false;
                }
                result += expanded;
                i = scan;
            } else if (vtoks[i].type == LXB_CSS_SYNTAX_TOKEN_WHITESPACE) {
                if (!result.empty() && result.back() != ' ') result.push_back(' ');
                ++i;
            } else {
                result += vtoks[i].raw;
                ++i;
            }
        }
        out = trimmed(result);
        return true;
    }

    bool parse_value_into(Declaration& decl, const std::string& raw, bool is_variable) {
        std::string expanded;
        if (!expand_vars_text(raw, expanded, 0)) {
            decl.value = Value{};
            return false;
        }
        return parse_value_literal(decl, expanded, is_variable);
    }

    /// 展开标准 CSS 布局/边框简写属性（padding / margin / inset / flex / 2值 gap / border）。
    bool expand_shorthand(const Declaration& decl, const std::string& expanded_raw,
                          std::vector<Declaration>& out) {
        auto emit = [&](const char* prop_name, const std::string& tok) {
            Declaration d;
            d.name = prop_name;
            d.value.text = tok;
            parse_value_literal(d, tok, false);
            out.push_back(std::move(d));
        };
        auto emit_trbl = [&](const char* t, const char* r, const char* b, const char* l,
                             const std::vector<std::string>& toks) -> bool {
            if (toks.empty() || toks.size() > 4) return false;
            const std::string& vt = toks[0];
            const std::string& vr = toks.size() >= 2 ? toks[1] : toks[0];
            const std::string& vb = toks.size() >= 3 ? toks[2] : toks[0];
            const std::string& vl = toks.size() == 4 ? toks[3] : vr;
            emit(t, vt);
            emit(r, vr);
            emit(b, vb);
            emit(l, vl);
            return true;
        };

        const std::vector<std::string> toks = split_top_level_items(expanded_raw);
        if (decl.name == "padding") {
            return emit_trbl("padding-top", "padding-right", "padding-bottom", "padding-left", toks);
        }
        if (decl.name == "margin") {
            return emit_trbl("margin-top", "margin-right", "margin-bottom", "margin-left", toks);
        }
        if (decl.name == "inset") {
            return emit_trbl("top", "right", "bottom", "left", toks);
        }
        if (decl.name == "gap" && toks.size() == 2) {
            emit("row-gap", toks[0]);
            emit("column-gap", toks[1]);
            return true;
        }
        if (decl.name == "flex" && !toks.empty() && toks.size() <= 3) {
            if (toks.size() == 1) {
                if (toks[0] == "none") {
                    emit("flex-grow", "0");
                    emit("flex-shrink", "0");
                    emit("flex-basis", "auto");
                    return true;
                }
                if (toks[0] == "auto") {
                    emit("flex-grow", "1");
                    emit("flex-shrink", "1");
                    emit("flex-basis", "auto");
                    return true;
                }
                if (is_unitless_number_token(toks[0])) {
                    emit("flex-grow", toks[0]);
                    emit("flex-shrink", "1");
                    emit("flex-basis", "0");
                    return true;
                }
                emit("flex-grow", "1");
                emit("flex-shrink", "1");
                emit("flex-basis", toks[0]);
                return true;
            }
            if (toks.size() == 2) {
                emit("flex-grow", toks[0]);
                if (is_unitless_number_token(toks[1])) {
                    emit("flex-shrink", toks[1]);
                    emit("flex-basis", "0");
                } else {
                    emit("flex-shrink", "1");
                    emit("flex-basis", toks[1]);
                }
                return true;
            }
            emit("flex-grow", toks[0]);
            emit("flex-shrink", toks[1]);
            emit("flex-basis", toks[2]);
            return true;
        }
        if (decl.name == "border" && !toks.empty() && toks.size() <= 3) {
            if (toks.size() == 1 && (toks[0] == "none" || toks[0] == "0" || toks[0] == "0px")) {
                emit("border-width", "0");
                return true;
            }
            std::string width_tok;
            std::string color_tok;
            for (const std::string& tk : toks) {
                if (tk == "solid" || tk == "dashed" || tk == "dotted" || tk == "none") continue;
                if (width_tok.empty() && is_numeric_or_length_token(tk)) {
                    width_tok = tk;
                } else if (color_tok.empty() &&
                           (!tk.empty() && (tk[0] == '#' || tk.rfind("rgb(", 0) == 0 || tk.rfind("rgba(", 0) == 0))) {
                    color_tok = tk;
                }
            }
            if (!width_tok.empty() || !color_tok.empty()) {
                if (!width_tok.empty()) emit("border-width", width_tok);
                if (!color_tok.empty()) emit("border-color", color_tok);
                return true;
            }
        }
        return false;
    }

    const Declaration* find_variable(std::string_view name) const {
        for (auto it = variables.rbegin(); it != variables.rend(); ++it) {
            if (it->name == name) return &*it;
        }
        return nullptr;
    }

private:
    /// 通过 Lexbor token 解析字面量值（#色 / rgb/rgba / 字符串 / 数字+单位 / 百分比 / 复杂表达式串）。
    bool parse_value_literal(Declaration& decl, const std::string& raw, bool is_variable) {
        (void)is_variable;
        const std::string text = trimmed(raw);
        if (text.empty()) return false;

        std::vector<CssTok> vtoks;
        if (!tokenize_css(text, vtoks)) return false;

        std::vector<const CssTok*> sig;
        sig.reserve(vtoks.size());
        for (const CssTok& tk : vtoks) {
            if (tk.type != LXB_CSS_SYNTAX_TOKEN_WHITESPACE) sig.push_back(&tk);
        }
        if (sig.empty()) return false;

        // 1) 单 token 精确类型
        if (sig.size() == 1) {
            const CssTok& tk = *sig[0];
            if (tk.type == LXB_CSS_SYNTAX_TOKEN_HASH) {
                Color color{};
                std::string error;
                if (parse_hex_digits(tk.text, color, error)) {
                    decl.value.kind = Value::Kind::Color;
                    decl.value.color = color;
                    decl.value.text = text;
                    return true;
                }
                diags_.push_back({Diagnostic::Level::Error, tk.line, tk.col, error + "：" + text});
                return false;
            }
            if (tk.type == LXB_CSS_SYNTAX_TOKEN_STRING) {
                decl.value.kind = Value::Kind::String;
                decl.value.text = tk.text; // Lexbor 已完成去引号和反转义
                return true;
            }
            if (tk.type == LXB_CSS_SYNTAX_TOKEN_NUMBER) {
                decl.value.kind = Value::Kind::Number;
                decl.value.number = static_cast<float>(tk.number);
                decl.value.text = text;
                return true;
            }
            if (tk.type == LXB_CSS_SYNTAX_TOKEN_DIMENSION) {
                const std::string u = to_lower_ascii(tk.text);
                if (u == "px" || u == "ms" || u == "deg") {
                    decl.value.kind = Value::Kind::Number;
                    decl.value.number = static_cast<float>(tk.number);
                    decl.value.text = text;
                    return true;
                }
                if (u == "s") {
                    decl.value.kind = Value::Kind::Number;
                    decl.value.number = static_cast<float>(tk.number * 1000.0);
                    decl.value.text = text;
                    return true;
                }
            }
            if (tk.type == LXB_CSS_SYNTAX_TOKEN_PERCENTAGE) {
                decl.value.kind = Value::Kind::String;
                decl.value.text = text; // 保留 % 供布局层按父尺寸求值
                return true;
            }
        }

        // 2) rgb(...) / rgba(...) 颜色函数（严格校验尾部不得有多余 token）
        if (sig[0]->type == LXB_CSS_SYNTAX_TOKEN_FUNCTION) {
            const std::string fn = to_lower_ascii(sig[0]->text);
            if (fn == "rgb" || fn == "rgba") {
                if (sig.back()->type != LXB_CSS_SYNTAX_TOKEN_R_PARENTHESIS) {
                    diags_.push_back({Diagnostic::Level::Error, sig[0]->line, sig[0]->col,
                                      "rgb()/rgba() 参数或尾部不合法：" + text});
                    return false;
                }
                std::vector<double> parts;
                bool ok = true;
                for (size_t i = 1; i + 1 < sig.size(); ++i) {
                    const auto t = sig[i]->type;
                    if (t == LXB_CSS_SYNTAX_TOKEN_COMMA ||
                        (t == LXB_CSS_SYNTAX_TOKEN_DELIM && sig[i]->delim == '/')) {
                        continue;
                    }
                    if (t == LXB_CSS_SYNTAX_TOKEN_NUMBER) {
                        parts.push_back(sig[i]->number);
                    } else if (t == LXB_CSS_SYNTAX_TOKEN_PERCENTAGE) {
                        // CSS4 rgb()/rgba() 百分比通道支持
                        parts.push_back(parts.size() < 3 ? sig[i]->number * 2.55
                                                         : sig[i]->number * 0.01);
                    } else {
                        ok = false;
                        break;
                    }
                }
                if (!ok || (parts.size() != 3 && parts.size() != 4)) {
                    diags_.push_back({Diagnostic::Level::Error, sig[0]->line, sig[0]->col,
                                      "rgb()/rgba() 参数不合法：" + text});
                    return false;
                }
                auto clamp8 = [](double v) -> uint8_t {
                    if (v <= 0.0) return 0;
                    if (v >= 255.0) return 255;
                    return static_cast<uint8_t>(v + 0.5);
                };
                uint8_t alpha = 255;
                if (parts.size() == 4) {
                    if (parts[3] <= 0.0) alpha = 0;
                    else if (parts[3] <= 1.0) alpha = static_cast<uint8_t>(parts[3] * 255.0 + 0.5);
                    else alpha = clamp8(parts[3]);
                }
                decl.value.kind = Value::Kind::Color;
                decl.value.color = Color{clamp8(parts[0]), clamp8(parts[1]), clamp8(parts[2]), alpha};
                decl.value.text = text;
                return true;
            }
        }

        // 3) 若首 token 是非法长度的 #颜色但带额外尾缀也报清楚
        if (sig[0]->type == LXB_CSS_SYNTAX_TOKEN_HASH) {
            Color dummy{};
            std::string error;
            if (!parse_hex_digits(sig[0]->text, dummy, error)) {
                diags_.push_back({Diagnostic::Level::Error, sig[0]->line, sig[0]->col,
                                  error + "：" + text});
                return false;
            }
        }

        // 4) 其它：关键字 / 复合函数表达式（如 linear(...) / sweep(...) / url(...) / @asset）
        decl.value.kind = Value::Kind::String;
        decl.value.text = text;
        return true;
    }

    std::vector<CssTok> toks_;
    Diagnostics& diags_;
    size_t pos_ = 0;
    size_t next_rule_order_ = 0;
};

} // namespace


//  伪类

int32_t pseudo_state(std::string_view pseudo) {
    if (pseudo == "normal") return 0;
    if (pseudo == "hover") return 1;
    if (pseudo == "pressed" || pseudo == "active") return 2;
    if (pseudo == "checked") return 3;
    if (pseudo == "disabled") return 4;
    if (pseudo == "focus") return 5;
    return -1;
}

const char* pseudo_name(int32_t state) {
    switch (state) {
        case 0: return "normal";
        case 1: return "hover";
        case 2: return "pressed";
        case 3: return "checked";
        case 4: return "disabled";
        case 5: return "focus";
        default: return "(基态)";
    }
}


//  选择器匹配

bool Selector::matches(std::string_view node_type, std::string_view node_id,
                       const std::vector<std::string>& node_classes) const {
    if (variables_only) return false;      // `:root` 只是变量袋，不匹配控件
    if (!type.empty() && type != node_type) {
        // 允许短名匹配 algui.* 扩展控件（如 edit_box 匹配 algui.edit_box），
        // 同时支持 algui\.edit_box 精确转义写法；不与内置 button/label/container/window 冲突。
        constexpr std::string_view kPrefix = "algui.";
        const bool short_match = type.find('.') == std::string::npos &&
                                 node_type.size() > kPrefix.size() &&
                                 node_type.substr(0, kPrefix.size()) == kPrefix &&
                                 node_type.substr(kPrefix.size()) == type;
        if (!short_match) return false;
    }
    if (!id.empty() && id != node_id) return false;
    for (const std::string& want : classes) {
        if (std::find(node_classes.begin(), node_classes.end(), want) == node_classes.end()) {
            return false;
        }
    }
    return true;
}

std::string Selector::to_string() const {
    std::string out = type.empty() ? "*" : type;
    if (!id.empty()) out += "#" + id;
    for (const std::string& c : classes) out += "." + c;
    if (!pseudo.empty()) out += ":" + pseudo;
    return out;
}


//  样式表

StyleSheet StyleSheet::parse(std::string_view css,
                             const std::vector<Declaration>* external_vars) {
    StyleSheet sheet;
    Parser parser(css, sheet.diagnostics_);
    parser.parse();
    sheet.rules_ = std::move(parser.rules);
    sheet.variables_ = std::move(parser.variables);

    // 变量：任意位置出现的 `--name:` 都算（:root 只是习惯写法，不特殊对待）
    for (Rule& rule : sheet.rules_) {
        std::vector<Declaration> kept;
        for (Declaration& decl : rule.declarations) {
            if (decl.name.rfind("--", 0) == 0) {
                sheet.variables_.push_back(decl);
            } else {
                kept.push_back(std::move(decl));
            }
        }
        rule.declarations = std::move(kept);
    }

    // 外部基础变量表（如文档 :root 变量）排在前，本表变量排在后（后者覆盖前者）。
    parser.variables.clear();
    if (external_vars != nullptr) {
        parser.variables.insert(parser.variables.end(), external_vars->begin(), external_vars->end());
    }
    parser.variables.insert(parser.variables.end(), sheet.variables_.begin(), sheet.variables_.end());

    for (Declaration& var : sheet.variables_) {
        std::string expanded;
        if (parser.expand_vars_text(var.value.text, expanded, 0)) {
            Declaration parsed = var;
            parsed.value.text = expanded;
            if (parser.parse_value_into(parsed, expanded, true)) {
                var.value = parsed.value;
                var.value.text = expanded;
            } else {
                var.value = Value{};
            }
        } else {
            var.value = Value{};
        }
    }
    // 把展开后的变量值同步回 parser.variables，便于嵌套变量求值
    parser.variables.clear();
    if (external_vars != nullptr) {
        parser.variables.insert(parser.variables.end(), external_vars->begin(), external_vars->end());
    }
    parser.variables.insert(parser.variables.end(), sheet.variables_.begin(), sheet.variables_.end());

    for (Rule& rule : sheet.rules_) {
        std::vector<Declaration> resolved;
        resolved.reserve(rule.declarations.size());
        for (Declaration& decl : rule.declarations) {
            const std::string raw = decl.value.text;
            std::string expanded;
            if (!parser.expand_vars_text(raw, expanded, 0)) {
                decl.value = Value{};
                decl.order = resolved.size();
                resolved.push_back(std::move(decl));
                continue;
            }
            std::vector<Declaration> expanded_decls;
            if (parser.expand_shorthand(decl, expanded, expanded_decls)) {
                for (Declaration& sub : expanded_decls) {
                    sub.order = resolved.size();
                    resolved.push_back(std::move(sub));
                }
            } else {
                decl.value = Value{};
                parser.parse_value_into(decl, expanded, false);
                decl.order = resolved.size();
                resolved.push_back(std::move(decl));
            }
        }
        rule.declarations = std::move(resolved);
    }
    return sheet;
}

size_t StyleSheet::error_count() const noexcept { return diagnostics_.error_count(); }

std::string StyleSheet::report() const { return diagnostics_.report(); }

std::vector<const Declaration*> StyleSheet::resolve(const Match& element, int32_t state) const {
    struct Hit {
        uint32_t specificity;
        size_t   rule_order;
        size_t   decl_order;
        const Declaration* decl;
    };
    std::vector<Hit> hits;
    for (const Rule& rule : rules_) {
        for (const Selector& selector : rule.selectors) {
            if (selector.state != state) continue;
            if (!selector.matches(element.type, element.id, element.classes)) continue;
            for (const Declaration& decl : rule.declarations) {
                hits.push_back({selector.specificity, rule.order, decl.order, &decl});
            }
        }
    }
    std::stable_sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) {
        return std::tie(a.specificity, a.rule_order, a.decl_order) <
               std::tie(b.specificity, b.rule_order, b.decl_order);
    });
    std::vector<const Declaration*> out;
    out.reserve(hits.size());
    for (const Hit& hit : hits) out.push_back(hit.decl);
    return out;
}

std::vector<int32_t> StyleSheet::matched_states(const Match& element) const {
    std::vector<int32_t> states;
    for (const Rule& rule : rules_) {
        for (const Selector& selector : rule.selectors) {
            if (!selector.matches(element.type, element.id, element.classes)) continue;
            if (std::find(states.begin(), states.end(), selector.state) == states.end()) {
                states.push_back(selector.state);
            }
        }
    }
    return states;
}

} // namespace alg::decl
