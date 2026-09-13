#include "decl/stylesheet.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <tuple>

namespace alg::decl {

namespace {

bool is_ident_start(char c) {
    return std::isalpha(static_cast<unsigned char>(c)) != 0 || c == '_' || c == '-';
}
/// 名字字符**不含 '.' / '#' / ':'** —— 它们是选择器原子的分隔符。
/// 一开始把它们也算作名字字符，结果 `button.primary` 被整个读成类型名 "button.primary"，
/// 类选择器永远不命中（自检当场抓到）。名字与分隔符必须分开判定。
bool is_name_char(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_' || c == '-';
}
bool is_space(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

/// 值里出现 ':' 通常意味着**上一条声明漏了 ';'**（值把下一条的 "属性名:" 一起吞了）。
/// 直接报"颜色里有非法字符"会让人往颜色上找原因 —— 报错要指向真正的原因。
std::string missing_semicolon_hint(std::string_view value_text) {
    return value_text.find(':') == std::string_view::npos
               ? std::string{}
               : std::string("（看起来是上一条声明漏了 ';'：值里混进了下一个 ':'）");
}

std::string trimmed(std::string_view text) {
    size_t begin = 0;
    size_t end = text.size();
    while (begin < end && is_space(text[begin])) ++begin;
    while (end > begin && is_space(text[end - 1])) --end;
    return std::string(text.substr(begin, end - begin));
}

/// 十六进制颜色解析。长度不合法**必须报错**（XCGUI 那里 strlen!=7 就静默忽略，
/// 于是"颜色为什么没生效"根本查不出来）
bool parse_hex_color(std::string_view text, Color& out, std::string& error) {
    const std::string_view digits = text.substr(1);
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
        out = Color{static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b),
                    static_cast<uint8_t>(a)};
        return true;
    }
    error = "#颜色支持 #RGB / #RRGGBB / #RRGGBBAA，长度不合法";
    return false;
}

/// 数字：可带单位 px / ms / s（s 换算成 ms）。返回是否解析成功
bool parse_number(std::string_view text, float& out) {
    const std::string copy(text);
    char* end = nullptr;
    const double value = std::strtod(copy.c_str(), &end);
    if (end == copy.c_str()) return false;
    std::string unit = trimmed(std::string_view(end, copy.size() - static_cast<size_t>(end - copy.c_str())));
    double scale = 1.0;
    if (unit == "s") {
        scale = 1000.0;         // 秒 → 毫秒（动画时长用得上）
    } else if (!unit.empty() && unit != "px" && unit != "ms" && unit != "%") {
        return false;
    }
    out = static_cast<float>(value * scale);
    return true;
}

// ---------------------------------------------------------------------------
//  解析器
// ---------------------------------------------------------------------------
class Parser {
public:
    Parser(std::string_view src, std::vector<Diagnostic>& diags)
        : src_(src), diags_(diags) {}

    void parse() {
        skip_blank();
        while (!eof()) {
            if (peek() == '@') {                       // @media 之类：明确报"不支持"
                const int line = line_;
                std::string word = read_while([](char c) { return is_name_char(c); });
                diags_.push_back({Diagnostic::Level::Error, line, col_,
                                  "不支持 @" + word + "（本实现只有选择器与声明，没有媒体查询/import）"});
                skip_to_matching_brace_or_semicolon();
                skip_blank();
                continue;
            }
            Rule rule;
            rule.order = next_rule_order_++;
            if (!parse_selector_list(rule)) break;
            skip_blank();
            if (eof() || peek() != '{') {
                diags_.push_back({Diagnostic::Level::Error, line_, col_,
                                  "选择器后面缺少 '{'"});
                skip_to_next_rule();
                continue;
            }
            ++pos_; ++col_;                            // '{'
            parse_declarations(rule);
            if (!eof() && peek() == '}') { ++pos_; ++col_; }
            else diags_.push_back({Diagnostic::Level::Error, line_, col_, "规则缺少收尾的 '}'"});

            if (rule.declarations.empty() && rule.selectors.size() > 0) {
                diags_.push_back({Diagnostic::Level::Warning, line_, col_,
                                  "这条规则没有任何声明（空规则）"});
            }
            if (!rule.selectors.empty()) rules.push_back(std::move(rule));
            skip_blank();
        }
    }

    std::vector<Rule> rules;
    std::vector<Declaration> variables;

private:
    // ---- 基础扫描 ----
    bool eof() const { return pos_ >= src_.size(); }
    char peek() const { return src_[pos_]; }
    void advance() {
        if (src_[pos_] == '\n') { ++line_; col_ = 1; } else { ++col_; }
        ++pos_;
    }
    void skip_blank() {
        for (;;) {
            while (!eof() && is_space(peek())) advance();
            if (pos_ + 1 < src_.size() && src_[pos_] == '/' && src_[pos_ + 1] == '*') {
                advance(); advance();
                while (!eof() && !(peek() == '*' && pos_ + 1 < src_.size() && src_[pos_ + 1] == '/')) {
                    advance();
                }
                if (!eof()) { advance(); advance(); }
                continue;
            }
            break;
        }
    }
    template <typename Pred>
    std::string read_while(Pred pred) {
        const size_t begin = pos_;
        while (!eof() && pred(peek())) advance();
        return std::string(src_.substr(begin, pos_ - begin));
    }
    void skip_to_matching_brace_or_semicolon() {
        int depth = 0;
        while (!eof()) {
            const char c = peek();
            if (c == '{') ++depth;
            if (c == '}') {
                --depth;
                advance();
                if (depth <= 0) return;
                continue;
            }
            if (c == ';' && depth == 0) { advance(); return; }
            advance();
        }
    }
    void skip_to_next_rule() {
        while (!eof() && peek() != '}' && peek() != '{') advance();
        if (!eof() && peek() == '}') advance();
    }

    // ---- 选择器 ----
    bool parse_selector_list(Rule& rule) {
        for (;;) {
            Selector selector;
            if (!parse_selector(selector)) return false;
            rule.selectors.push_back(std::move(selector));
            skip_blank();
            if (!eof() && peek() == ',') { ++pos_; ++col_; skip_blank(); continue; }
            return true;
        }
    }

    bool parse_selector(Selector& selector) {
        const int line = line_;
        const int column = col_;
        bool got_any = false;

        while (!eof() && peek() != '{' && peek() != ',' && peek() != '}') {
            skip_blank_between_atoms();
            if (eof() || peek() == '{' || peek() == ',' || peek() == '}') break;

            const char c = peek();
            if (c == '#') {
                advance();
                selector.id = read_while(is_name_char);
                if (selector.id.empty()) {
                    diags_.push_back({Diagnostic::Level::Error, line, column, "'#' 后面缺少 id"});
                    return false;
                }
                selector.specificity += 100;
            } else if (c == '.') {
                advance();
                std::string name = read_while(is_name_char);
                if (name.empty()) {
                    diags_.push_back({Diagnostic::Level::Error, line, column, "'.' 后面缺少类名"});
                    return false;
                }
                selector.classes.push_back(std::move(name));
                selector.specificity += 10;
            } else if (c == ':') {
                advance();
                const std::string pseudo = read_while(is_name_char);
                if (pseudo.empty()) {
                    diags_.push_back({Diagnostic::Level::Error, line, column, "':' 后面缺少伪类名"});
                    return false;
                }
                if (pseudo == "root") {
                    // `:root` 当变量袋用：变量在收尾时统一收集，这条规则不往控件上写值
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
            } else if (c == '*' ) {
                advance();                                  // 通配：不加特异性
                got_any = true;
            } else if (is_ident_start(c) || std::isalpha(static_cast<unsigned char>(c))) {
                std::string name = read_while(is_name_char);
                if (!selector.type.empty()) {
                    diags_.push_back({Diagnostic::Level::Error, line, column,
                                      "选择器里出现了两个类型名（本实现不支持后代/子代组合器）"});
                    return false;
                }
                selector.type = std::move(name);
                selector.specificity += 1;
                got_any = true;
            } else {
                diags_.push_back({Diagnostic::Level::Error, line, column,
                                  std::string("选择器里出现不支持的字符 '") + c +
                                      "'（不支持后代/子代/相邻组合器）"});
                return false;
            }
            got_any = true;
        }
        return got_any;
    }

    /// 选择器原子之间的空白：允许（`button .x` 这种后代组合器要报错，其余当分隔）
    void skip_blank_between_atoms() {
        if (eof() || !is_space(peek())) return;
        const size_t save_pos = pos_;
        const int save_line = line_;
        const int save_col = col_;
        skip_blank();
        if (eof()) return;
        const char c = peek();
        // 空白后面还是选择器原子 → 这就是后代组合器，明确报错而不是"看起来没生效"
        if (c == '.' || c == '#' || c == ':' || c == '*' ||
            std::isalpha(static_cast<unsigned char>(c)) != 0) {
            diags_.push_back({Diagnostic::Level::Error, save_line, save_col,
                              "不支持后代/组合选择器（'A B'、'A > B' 这类）"});
            pos_ = save_pos;
            line_ = save_line;
            col_ = save_col;
        }
    }

    // ---- 声明 ----
    void parse_declarations(Rule& rule) {
        for (;;) {
            skip_blank();
            if (eof()) return;
            if (peek() == '}') return;

            const int line = line_;
            const int column = col_;
            bool is_variable = false;
            if (peek() == '-' && pos_ + 1 < src_.size() && src_[pos_ + 1] == '-') {
                is_variable = true;
                advance(); advance();
            }
            std::string name = read_while(is_name_char);
            if (name.empty()) {
                diags_.push_back({Diagnostic::Level::Error, line, column, "声明缺少属性名"});
                skip_to_matching_brace_or_semicolon();
                continue;
            }
            if (is_variable) name = "--" + name;

            skip_blank();
            if (eof() || peek() != ':') {
                diags_.push_back({Diagnostic::Level::Error, line, column,
                                  "属性 '" + name + "' 后面缺少 ':'"});
                skip_to_matching_brace_or_semicolon();
                continue;
            }
            ++pos_; ++col_;                                // ':'

            const std::string raw = read_value_text();
            if (raw.empty()) {
                diags_.push_back({Diagnostic::Level::Error, line, column,
                                  "属性 '" + name + "' 没有值"});
            } else {
                Declaration decl;
                decl.name = name;
                decl.value.text = raw;                     // 先存原文，值在 parse() 收尾时统一解析
                decl.order = rule.declarations.size();
                rule.declarations.push_back(std::move(decl));
            }

            skip_blank();
            if (!eof() && peek() == '!') {
                const int bang_line = line_;
                skip_important();
                diags_.push_back({Diagnostic::Level::Warning, bang_line, column,
                                  "暂不支持 !important（特异性 + 出现顺序才是本实现的层叠规则）"});
            }
            skip_blank();
            if (!eof() && peek() == ';') { ++pos_; ++col_; continue; }
            if (eof() || peek() == '}') return;             // 最后一条可以不带分号
            diags_.push_back({Diagnostic::Level::Warning, line_, col_,
                              "声明之间缺少 ';'（已按容错继续）"});
            skip_to_matching_brace_or_semicolon();
        }
    }

    void skip_important() {
        while (!eof() && !is_space(peek()) && peek() != ';' && peek() != '}') advance();
    }

    /// 取值原文：到 ';' 或 '}'（括号/引号内不算）
    std::string read_value_text() {
        const size_t begin = pos_;
        int paren = 0;
        char quote = '\0';
        while (!eof()) {
            const char c = peek();
            if (quote != '\0') {
                if (c == '\\' && pos_ + 1 < src_.size()) { advance(); advance(); continue; }
                if (c == quote) quote = '\0';
                advance();
                continue;
            }
            if (c == '"' || c == '\'') { quote = c; advance(); continue; }
            if (c == '(') ++paren;
            if (c == ')') { if (paren > 0) --paren; }
            if (paren == 0 && (c == ';' || c == '}')) break;
            advance();
        }
        return trimmed(std::string_view(src_.data() + begin, pos_ - begin));
    }

public:
    /// 把原文解析成类型化值；var(--x[, fallback]) 在这里替换
    bool parse_value_into(Declaration& decl, const std::string& raw, bool is_variable) {
        return parse_value(decl, raw, is_variable, 0);
    }

private:
    bool parse_value(Declaration& decl, const std::string& raw, bool is_variable, int depth) {
        if (depth > 8) {
            diags_.push_back({Diagnostic::Level::Error, line_, col_, "var() 嵌套过深（可能有循环引用）"});
            return false;
        }
        std::string text = trimmed(raw);
        if (text.empty()) return false;

        // var(--name[, fallback])
        if (text.rfind("var(", 0) == 0 && text.back() == ')') {
            const std::string inner = trimmed(std::string_view(text).substr(4, text.size() - 5));
            size_t comma = std::string::npos;
            int paren = 0;
            for (size_t i = 0; i < inner.size(); ++i) {
                if (inner[i] == '(') ++paren;
                else if (inner[i] == ')') --paren;
                else if (inner[i] == ',' && paren == 0) { comma = i; break; }
            }
            const std::string name = trimmed(std::string_view(inner).substr(0, comma));
            const std::string fallback = comma == std::string::npos ? std::string{}
                                                                    : trimmed(std::string_view(inner).substr(comma + 1));
            if (const Declaration* var = find_variable(name)) {
                Declaration substituted;
                substituted.name = decl.name;
                if (parse_value(substituted, var->value.text, is_variable, depth + 1)) {
                    decl.value = substituted.value;
                    return true;
                }
                return false;
            }
            if (!fallback.empty()) {
                Declaration substituted;
                substituted.name = decl.name;
                if (parse_value(substituted, fallback, is_variable, depth + 1)) {
                    decl.value = substituted.value;
                    return true;
                }
                return false;
            }
            diags_.push_back({Diagnostic::Level::Error, line_, col_,
                              "变量 '" + name + "' 没有定义，也没有给 var() 的缺省值"});
            decl.value = Value{};
            return false;
        }

        // 颜色
        if (!text.empty() && text[0] == '#') {
            Color color{};
            std::string error;
            if (parse_hex_color(text, color, error)) {
                decl.value.kind = Value::Kind::Color;
                decl.value.color = color;
                return true;
            }
            diags_.push_back({Diagnostic::Level::Error, line_, col_,
                              error + "：" + text + missing_semicolon_hint(text)});
            return false;
        }
        if (text.rfind("rgb(", 0) == 0 || text.rfind("rgba(", 0) == 0) {
            Color color{};
            if (parse_rgb_function(text, color)) {
                decl.value.kind = Value::Kind::Color;
                decl.value.color = color;
                return true;
            }
            diags_.push_back({Diagnostic::Level::Error, line_, col_, "rgb()/rgba() 参数不合法：" + text});
            return false;
        }

        // 字符串
        if (text.size() >= 2 && (text.front() == '"' || text.front() == '\'') &&
            text.back() == text.front()) {
            decl.value.kind = Value::Kind::String;
            decl.value.text = text.substr(1, text.size() - 2);
            return true;
        }

        // 数字
        float number = 0.0f;
        if (parse_number(text, number)) {
            decl.value.kind = Value::Kind::Number;
            decl.value.number = number;
            return true;
        }

        // 其它：当关键字字符串（center / none / url(...) 等）
        decl.value.kind = Value::Kind::String;
        decl.value.text = text;
        (void)is_variable;
        return true;
    }

    bool parse_rgb_function(std::string_view text, Color& out) {
        const size_t open = text.find('(');
        const size_t close = text.rfind(')');
        if (open == std::string_view::npos || close == std::string_view::npos || close < open) {
            return false;
        }
        std::vector<float> parts;
        std::string_view body = text.substr(open + 1, close - open - 1);
        while (!body.empty()) {
            const size_t comma = body.find(',');
            const std::string_view piece = trimmed(comma == std::string_view::npos ? body
                                                                                  : body.substr(0, comma));
            if (!piece.empty()) {
                float value = 0.0f;
                if (!parse_number(piece, value)) return false;
                parts.push_back(value);
            }
            if (comma == std::string_view::npos) break;
            body = body.substr(comma + 1);
        }
        if (parts.size() != 3 && parts.size() != 4) return false;
        auto clamp8 = [](float v) -> uint8_t {
            if (v < 0.0f) v = 0.0f;
            if (v > 255.0f) v = 255.0f;
            return static_cast<uint8_t>(v);
        };
        uint8_t alpha = 255;
        if (parts.size() == 4) {
            alpha = parts[3] <= 1.0f ? static_cast<uint8_t>(parts[3] * 255.0f) : clamp8(parts[3]);
        }
        out = Color{clamp8(parts[0]), clamp8(parts[1]), clamp8(parts[2]), alpha};
        return true;
    }

public:
    const Declaration* find_variable(std::string_view name) const {
        // 后定义的覆盖先定义的
        for (auto it = variables.rbegin(); it != variables.rend(); ++it) {
            if (it->name == name) return &*it;
        }
        return nullptr;
    }

private:
    std::string_view src_;
    std::vector<Diagnostic>& diags_;
    size_t pos_ = 0;
    int    line_ = 1;
    int    col_ = 1;
    size_t next_rule_order_ = 0;
};

} // namespace

// ---------------------------------------------------------------------------
//  伪类
// ---------------------------------------------------------------------------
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

// ---------------------------------------------------------------------------
//  选择器匹配
// ---------------------------------------------------------------------------
bool Selector::matches(std::string_view node_type, std::string_view node_id,
                       const std::vector<std::string>& node_classes) const {
    if (variables_only) return false;      // `:root` 只是变量袋，不匹配控件
    if (!type.empty() && type != node_type) return false;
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

// ---------------------------------------------------------------------------
//  样式表
// ---------------------------------------------------------------------------
StyleSheet StyleSheet::parse(std::string_view css) {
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

    // 变量齐了，这时才解析值（支持"变量先用在定义之前"）。
    // 注意：替换 var() 走的是 Parser::find_variable，所以必须把收集到的变量塞回 parser，
    // 否则 var(--x) 一律被判成"没有定义"（自检当场抓到这个 bug）。
    parser.variables = sheet.variables_;
    for (Declaration& var : sheet.variables_) {
        Declaration parsed = var;
        if (!parser.parse_value_into(parsed, var.value.text, true)) {
            var.value = Value{};
        } else {
            var.value = parsed.value;
        }
    }
    for (Rule& rule : sheet.rules_) {
        for (Declaration& decl : rule.declarations) {
            const std::string raw = decl.value.text;
            decl.value = Value{};
            parser.parse_value_into(decl, raw, false);
        }
    }
    return sheet;
}

size_t StyleSheet::error_count() const noexcept {
    size_t count = 0;
    for (const Diagnostic& d : diagnostics_) {
        if (d.level == Diagnostic::Level::Error) ++count;
    }
    return count;
}

std::string StyleSheet::report() const {
    std::string out;
    for (const Diagnostic& d : diagnostics_) {
        char head[64];
        std::snprintf(head, sizeof(head), "%s %d:%d ",
                      d.level == Diagnostic::Level::Error ? "[错误]" : "[警告]",
                      d.line, d.column);
        out += head;
        out += d.message;
        out += "\n";
    }
    return out;
}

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
