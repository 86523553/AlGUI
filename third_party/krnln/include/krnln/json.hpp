// json.hpp
#ifndef KRLN_JSON_HPP
#define KRLN_JSON_HPP

#include <iostream>
#include <variant>
#include <vector>
#include <memory>
#include <string>
#include <string_view>
#include <stdexcept>
#include <sstream>
#include <cctype>
#include <initializer_list>
#include <cmath>
#include <limits>
#include <iomanip>
#include <charconv>   
#include <cstdio>
#include <locale>
#include "krnln/unlnum.hpp"

namespace krnln {

    // ===================== AlGUI vendor 补丁（见 third_party/krnln/README.md）==========
    // 原因：libstdc++ 9（Ubuntu 20.04 自带）**只有整数版** std::to_chars / std::from_chars，
    // 浮点重载要到 GCC 11 才有（libstdc++ 日期宏 20210427）。原来在 Serializer 与
    // as_double() 里直接用浮点重载，导致整个 json.hpp 在 GCC 9 上编不过。
    // 这里只包一层薄封装：能用的平台照旧走 std::to_chars/from_chars，
    // 否则退回等价的 snprintf / locale 无关的 istringstream。
    // 行为约束：文本必须能往返（%.17g 即 max_digits10），解析必须与 locale 无关。
#if defined(_MSC_VER) || (defined(__GLIBCXX__) && __GLIBCXX__ >= 20210427) || \
    (defined(_LIBCPP_VERSION) && _LIBCPP_VERSION >= 14000)
#  define KRLN_HAS_FLOAT_CHARS 1
#else
#  define KRLN_HAS_FLOAT_CHARS 0
#endif

    namespace detail {
        /// 浮点 → 文本（往返精度）。返回写入长度，0 表示失败
        inline size_t float_to_chars(char* buf, size_t size, double value) {
#if KRLN_HAS_FLOAT_CHARS
            auto [ptr, ec] = std::to_chars(buf, buf + size, value);
            return ec == std::errc() ? static_cast<size_t>(ptr - buf) : 0;
#else
            const int written = std::snprintf(buf, size, "%.17g", value);
            return written > 0 ? static_cast<size_t>(written) : 0;
#endif
        }

        /// 文本 → 浮点（与 locale 无关，必须整段用尽）。失败返回 false
        inline bool chars_to_float(const char* first, const char* last, double& out) {
#if KRLN_HAS_FLOAT_CHARS
            auto [ptr, ec] = std::from_chars(first, last, out);
            return ec == std::errc() && ptr == last;
#else
            std::istringstream stream(std::string(first, last));
            stream.imbue(std::locale::classic());
            stream >> out;
            return !stream.fail() && stream.eof();
#endif
        }
    } // namespace detail
    // ===================== AlGUI vendor 补丁结束 =====================================

    /// JSON 异常类
    class json_exception : public std::runtime_error {
    public:
        explicit json_exception(const std::string& msg) : std::runtime_error(msg) {}
    };

    // 代表 JSON 中不存在的值（保留未使用，但保持兼容）
    struct json_nullopt_t {
        struct _Tag {};
        constexpr explicit json_nullopt_t(_Tag) {}
    };
    inline constexpr json_nullopt_t json_does_not_exist{ json_nullopt_t::_Tag{} };
    /// 主 JSON 类
    class json;

    /// JSON 对象（键 → 值）。
    ///
    /// 为什么**不**用 std::unordered_map<std::string, json>（跨平台修复，AlGUI vendor 时改的）：
    ///   libstdc++ 会急切实例化 std::pair<const std::string, json>，而 json 在自己的类定义里
    ///   还是不完整类型 —— GCC 直接报 "'std::pair<...>::second' has incomplete type"
    ///   （MSVC 的 STL 对 unordered_map 的节点恰好是惰性的，所以只在 MSVC 下能过）。
    /// 换成 vector<pair<string, json>> 后 MSVC 又反过来要求 pair 的元素完整，
    /// 所以最终把容器**放在指针后面**：unique_ptr<container> 允许不完整类型，
    /// 方法体一律放到 json 定义之后（那时 json 才完整）。这样两个编译器都能过。
    ///
    /// 顺带的好处：dump 的键序 = 插入序（原来 unordered_map 会让 pretty 输出的键序看着随机）。
    /// 语义上仍是**值语义**：拷贝构造做深拷贝，不是共享（见下面的拷贝构造）。
    /// 代价：每个非空对象多一次堆分配 —— 换来的是可移植，值得。
    struct object {
        using value_type = std::pair<std::string, json>;
        using container = std::vector<value_type>;
        using iterator = container::iterator;
        using const_iterator = container::const_iterator;

        object();
        object(std::initializer_list<value_type> init);
        object(const object& other);              ///< 深拷贝（不是共享存储）
        object(object&& other) noexcept;
        object& operator=(const object& other);
        object& operator=(object&& other) noexcept;
        ~object();

        iterator begin() noexcept;
        iterator end() noexcept;
        const_iterator begin() const noexcept;
        const_iterator end() const noexcept;
        size_t size() const noexcept;
        bool empty() const noexcept;

        /// 查找；找不到返回 end()。键是大小写敏感、逐字节比较（与原来 unordered_map 一致）
        iterator find(std::string_view key) noexcept;
        const_iterator find(std::string_view key) const noexcept;
        bool contains(std::string_view key) const noexcept;

        /// 取值；缺键时插入 null（与 std::unordered_map::operator[] 行为一致）
        json& operator[](const std::string& key);
        /// 取值；缺键抛 json_exception
        const json& at(std::string_view key) const;

        /// 插入（缺键才插；已存在则保持原值 —— 与 std::unordered_map::emplace 一致）
        void emplace(std::string key, json value);

        size_t erase(std::string_view key);
        void clear() noexcept;

    private:
        /// 惰性分配：默认构造的对象不带容器（JSON 里的 {} 不花一次堆分配）
        void ensure();
        const container& storage() const noexcept;

        std::unique_ptr<container> items_;
    };

    /// 值的类型标签
    enum class type {
        String,
        Null,
        Number,
        Boolean,
        Array,
        Object
    };

    class json {
    public:
        using null = std::monostate;
        using array = std::vector<json>;
        using object = krnln::object;

        // 原始数字，保留字符串形式，并标记是整数还是小数
        using variant_t = std::variant<null, bool, int64_t, uint64_t, double, krnln::unlnum, std::string, array, object>;

    private:
        variant_t value_;

        // ---------- 词法分析器 ----------
        enum class TokenType { LBrace, RBrace, LBracket, RBracket, Colon, Comma, String, Number, True, False, Null, End };
        struct Token { TokenType type; std::string text; };

        class Lexer {
            std::string_view src_;
            size_t idx_ = 0;
            static constexpr size_t MAX_NUMBER_LENGTH = 10000; // 提高上限以支持超长整数/小数

        public:
            explicit Lexer(std::string_view s) : src_(s) {}

            std::vector<Token> tokenize() {
                std::vector<Token> tokens;
                while (true) {
                    skipWS();
                    if (idx_ >= src_.size()) { tokens.push_back({ TokenType::End, {} }); break; }
                    char c = src_[idx_++];
                    switch (c) {
                    case '{': tokens.push_back({ TokenType::LBrace, {} }); break;
                    case '}': tokens.push_back({ TokenType::RBrace, {} }); break;
                    case '[': tokens.push_back({ TokenType::LBracket, {} }); break;
                    case ']': tokens.push_back({ TokenType::RBracket, {} }); break;
                    case ':': tokens.push_back({ TokenType::Colon, {} }); break;
                    case ',': tokens.push_back({ TokenType::Comma, {} }); break;
                    case '"': tokens.push_back({ TokenType::String, parseString() }); break;
                    default:
                        if (std::isdigit(static_cast<unsigned char>(c)) || c == '-')
                            tokens.push_back({ TokenType::Number, parseNumber(c) });
                        else if (std::isalpha(static_cast<unsigned char>(c)))
                            tokens.push_back(parseLiteral(c));
                        else
                            throw json_exception("Invalid character in JSON");
                    }
                }
                return tokens;
            }

        private:
            void encode_utf8(std::string& out, uint32_t cp) {
                if (cp > 0x10FFFF) throw json_exception("Invalid Unicode code point");
                if (cp <= 0x7F) out.push_back(static_cast<char>(cp));
                else if (cp <= 0x7FF) {
                    out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
                    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
                }
                else if (cp <= 0xFFFF) {
                    out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
                    out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
                    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
                }
                else {
                    out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
                    out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
                    out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
                    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
                }
            }

            uint32_t parseHex4() {
                uint32_t val = 0;
                for (int i = 0; i < 4; ++i) {
                    if (idx_ >= src_.size()) throw json_exception("Truncated unicode escape");
                    char c = src_[idx_++];
                    val <<= 4;
                    if (c >= '0' && c <= '9') val += (c - '0');
                    else if (c >= 'a' && c <= 'f') val += (c - 'a' + 10);
                    else if (c >= 'A' && c <= 'F') val += (c - 'A' + 10);
                    else throw json_exception("Invalid hex digit");
                }
                return val;
            }

            void skipWS() {
                while (idx_ < src_.size()) {
                    char c = src_[idx_];
                    if (c == ' ' || c == '\t' || c == '\n' || c == '\r')
                        ++idx_;
                    else
                        break;
                }
            }

            std::string parseString() {
                std::string out;
                out.reserve(32);
                while (idx_ < src_.size()) {
                    char c = src_[idx_++];
                    if (c == '"') return out;
                    if (c == '\\') {
                        if (idx_ >= src_.size()) throw json_exception("Unterminated string escape");
                        char e = src_[idx_++];
                        switch (e) {
                        case '"': out.push_back('"'); break;
                        case '\\': out.push_back('\\'); break;
                        case '/': out.push_back('/'); break;
                        case 'b': out.push_back('\b'); break;
                        case 'f': out.push_back('\f'); break;
                        case 'n': out.push_back('\n'); break;
                        case 'r': out.push_back('\r'); break;
                        case 't': out.push_back('\t'); break;
                        case 'u': {
                            uint32_t cp = parseHex4();
                            // 处理代理对
                            if (cp >= 0xD800 && cp <= 0xDBFF) { // high surrogate
                                if (idx_ + 2 > src_.size() || src_[idx_] != '\\' || src_[idx_ + 1] != 'u')
                                    throw json_exception("Expected low surrogate after high surrogate");
                                idx_ += 2;
                                uint32_t low = parseHex4();
                                if (low < 0xDC00 || low > 0xDFFF)
                                    throw json_exception("Invalid low surrogate");
                                cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                            }
                            else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                                // 孤立低代理，非法
                                throw json_exception("Isolated low surrogate in string");
                            }
                            // 其他情况直接编码
                            encode_utf8(out, cp);
                            break;
                        }
                        default:
                            throw json_exception("Invalid escape sequence: \\" + std::string(1, e));
                        }
                    }
                    else {
                        // JSON 要求控制字符必须转义
                        if (static_cast<unsigned char>(c) < 0x20) {
                            throw json_exception("Unescaped control character in string");
                        }
                        out.push_back(c);
                    }
                }
                throw json_exception("Unterminated string");
            }

            static bool isDigit(char c) { return (c >= '0' && c <= '9'); }

            void validateNumber(const std::string& s) {
                // 长度已在 parseNumber 中检查，此处只验证格式
                size_t i = 0;
                // 可选负号
                if (s[i] == '-') {
                    ++i;
                    if (i >= s.size()) throw json_exception("Invalid number: expected digits after '-'");
                }
                // 整数部分
                if (s[i] == '0') {
                    ++i;
                    // 如果后面还有数字（且不是小数点或指数），则非法前导零
                    if (i < s.size() && isDigit(s[i]) && s[i] != '.' && s[i] != 'e' && s[i] != 'E')
                        throw json_exception("Invalid number: leading zeros not allowed");
                }
                else if (s[i] >= '1' && s[i] <= '9') {
                    ++i;
                    while (i < s.size() && isDigit(s[i])) ++i;
                }
                else {
                    throw json_exception("Invalid number: expected digit");
                }

                // 小数部分
                if (i < s.size() && s[i] == '.') {
                    ++i;

                    if (i >= s.size() || !isDigit(s[i]))
                        throw json_exception("Invalid number: expected digits after decimal point");

                    while (i < s.size() && isDigit(s[i])) ++i;
                }

                // 指数部分
                if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
                    ++i;
                    if (i < s.size() && (s[i] == '+' || s[i] == '-')) ++i;
                    if (i >= s.size() || !isDigit(s[i]))
                        throw json_exception("Invalid number: expected exponent digits");
                    while (i < s.size() && isDigit(s[i])) ++i;
                }

                // 必须消耗完所有字符
                if (i != s.size())
                    throw json_exception("Invalid number: unexpected characters");
            }

            std::string parseNumber(char first) {
                size_t start = idx_ - 1;
                while (idx_ < src_.size()) {
                    char c = src_[idx_];
                    // 遇到分隔符停止
                    if (std::isspace(static_cast<unsigned char>(c)) ||
                        c == ',' || c == ']' || c == '}' || c == ':') break;

                    // 核心优化：只允许有效的数字字符出现
                    if (!std::isdigit(static_cast<unsigned char>(c)) &&
                        c != '.' && c != 'e' && c != 'E' && c != '+' && c != '-') {
                        throw json_exception("Invalid character in number sequence");
                    }

                    // 长度硬上限（防止拒绝服务）
                    if (idx_ - start > MAX_NUMBER_LENGTH) {
                        throw json_exception("Number literal too long");
                    }
                    idx_++;
                }
                std::string numStr = std::string(src_.substr(start, idx_ - start));
                validateNumber(numStr);
                return numStr;
            }

            Token parseLiteral(char first) {
                size_t start = idx_ - 1;
                while (idx_ < src_.size() && std::isalpha(static_cast<unsigned char>(src_[idx_]))) ++idx_;
                std::string lit = std::string(src_.substr(start, idx_ - start));
                if (lit == "true") return { TokenType::True, {} };
                if (lit == "false") return { TokenType::False, {} };
                if (lit == "null") return { TokenType::Null, {} };
                throw json_exception("Unknown literal: " + lit);
            }
        };

        // ---------- 语法分析器 ----------
        class Parser {
            const std::vector<Token>& tks_;
            size_t pos_ = 0;
            size_t depth_ = 0;                 // 当前递归深度
            static constexpr size_t MAX_DEPTH = 256; // 最大允许深度

            const Token& peek() {
                if (pos_ >= tks_.size()) throw json_exception("Unexpected end of tokens");
                return tks_[pos_];
            }
            void consume() { ++pos_; }
            void checkDepth() {
                if (++depth_ > MAX_DEPTH) throw json_exception("JSON too deeply nested");
            }
            void popDepth() { --depth_; }

        public:
            explicit Parser(const std::vector<Token>& toks) : tks_(toks) {}

            json parseValue() {
                checkDepth();
                const auto& tk = peek();
                json result;
                switch (tk.type) {
                case TokenType::LBrace: result = parseObject(); break;
                case TokenType::LBracket: result = parseArray(); break;
                case TokenType::String: {
                    std::string s = tk.text; consume();
                    result = json(std::move(s));
                    break;
                }
                case TokenType::Number: {
                    std::string txt = tk.text; consume();
                    const char* first = txt.data();
                    const char* last = txt.data() + txt.size();

                    // 如果数字包含小数点或指数符号，视为 decimal 原始数字
                    if (txt.find_first_of(".eE") != std::string::npos) {
                        result = json(krnln::unlnum(txt));
                    }
                    else {
                        // 整数：先尝试转换为 int64/uint64，失败则保存为 integer 原始数字
                        bool negative = (txt[0] == '-');
                        if (negative) {
                            int64_t val;
                            auto [ptr, ec] = std::from_chars(first, last, val);
                            if (ec == std::errc()) {
                                result = json(val);
                            }
                            else {
                                result = json(krnln::unlnum(txt));
                            }
                        }
                        else {
                            uint64_t val;
                            auto [ptr, ec] = std::from_chars(first, last, val);
                            if (ec == std::errc()) {
                                result = json(val);
                            }
                            else {
                                result = json(krnln::unlnum(txt));
                            }
                        }
                    }
                    break;
                }
                case TokenType::True: consume(); result = json(true); break;
                case TokenType::False: consume(); result = json(false); break;
                case TokenType::Null: consume(); result = json(nullptr); break;
                default: throw json_exception("Unexpected token: " + tk.text);
                }
                popDepth();
                return result;
            }

        private:
            json parseObject() {
                consume(); // '{'
                object obj;

                // 处理空对象
                if (peek().type == TokenType::RBrace) {
                    consume();
                    return json(std::move(obj));
                }

                while (true) {
                    // 必须为字符串键
                    if (peek().type != TokenType::String)
                        throw json_exception("Expected string key");
                    std::string key = peek().text;
                    consume();

                    if (peek().type != TokenType::Colon)
                        throw json_exception("Expected ':'");
                    consume();

                    // 解析值
                    obj.emplace(std::move(key), parseValue());

                    // 检查后续符号
                    TokenType next = peek().type;
                    if (next == TokenType::RBrace) {
                        consume();
                        break;
                    }
                    else if (next == TokenType::Comma) {
                        consume();
                        // 禁止尾部逗号和连续逗号
                        if (peek().type == TokenType::RBrace)
                            throw json_exception("Trailing comma is not allowed in object");
                        if (peek().type == TokenType::Comma)
                            throw json_exception("Empty member is not allowed in object");
                        // 继续循环解析下一个成员
                    }
                    else {
                        throw json_exception("Expected ',' or '}' after object member");
                    }
                }
                return json(std::move(obj));
            }

            json parseArray() {
                consume(); // '['

                array arr;
                // 处理空数组
                if (peek().type == TokenType::RBracket) {
                    consume();
                    return json(std::move(arr));
                }

                while (true) {
                    // 解析数组元素
                    arr.push_back(parseValue());

                    // 检查后续符号
                    TokenType next = peek().type;
                    if (next == TokenType::RBracket) {
                        consume();
                        break;
                    }
                    else if (next == TokenType::Comma) {
                        consume();
                        // 禁止尾部逗号和连续逗号
                        if (peek().type == TokenType::RBracket)
                            throw json_exception("Trailing comma is not allowed in array");
                        if (peek().type == TokenType::Comma)
                            throw json_exception("Empty element is not allowed in array");
                        // 继续循环解析下一个元素
                    }
                    else {
                        throw json_exception("Expected ',' or ']' after array element");
                    }
                }
                return json(std::move(arr));
            }
        };

        // ---------- 序列化器 ----------
        class Serializer {
            std::ostringstream oss_;
            bool pretty_, escape_;
            int indent_ = 0;
            size_t depth_ = 0;
            static constexpr size_t MAX_DEPTH = 256;

        public:
            Serializer(bool pretty, bool escape) : pretty_(pretty), escape_(escape) {
                // 设置足够精度以保留 double 值
                oss_ << std::setprecision(std::numeric_limits<double>::max_digits10);
            }
            std::string str() const { return oss_.str(); }

            void visit(const json& j) {
                if (++depth_ > MAX_DEPTH) throw json_exception("JSON too deeply nested");
                if (j.is_null()) oss_ << "null";
                else if (j.is_bool()) oss_ << (j.as_bool() ? "true" : "false");
                else if (j.is_double()) {
                    double val = j.as_double();
                    if (std::isfinite(val)) {
                        char buf[64];
                        const size_t len = detail::float_to_chars(buf, sizeof(buf), val);
                        if (len > 0) {
                            std::string_view sv(buf, len);
                            oss_ << sv;
                            // 只有当既没有点，也没有 e 时，才补 .0
                            if (sv.find_first_of(".eE") == std::string_view::npos) {
                                oss_ << ".0";
                            }
                        }
                        else {
                            oss_ << std::fixed << val; // 回退方案
                        }
                    }
                    else {
                        oss_ << "null";
                    }
                }
                else if (j.is_uint()) oss_ << j.as_uint();
                else if (j.is_int()) oss_ << j.as_int();
                else if (j.is_nulnum()) {
                    // 直接输出原始数字字符串
                    oss_ << j.as_raw_number().to_string();
                }
                else if (j.is_string()) {
                    if (escape_) writeEscaped(j.as_string());
                    else oss_ << '"' << j.as_string() << '"';
                }
                else if (j.is_array()) serializeArray(j.as_array());
                else if (j.is_object()) serializeObject(j.as_object());
                --depth_;
            }

        private:
            void writeIndent() { if (pretty_) oss_ << std::string(indent_, ' '); }
            void newline() { if (pretty_) oss_ << '\n'; }

            void writeEscaped(const std::string& s) {
                oss_ << '"';
                for (char c : s) {
                    switch (c) {
                    case '"': oss_ << "\\\""; break;
                    case '\\': oss_ << "\\\\"; break;
                    case '\b': oss_ << "\\b"; break;
                    case '\f': oss_ << "\\f"; break;
                    case '\n': oss_ << "\\n"; break;
                    case '\r': oss_ << "\\r"; break;
                    case '\t': oss_ << "\\t"; break;
                    default:
                        // 控制字符必须转义（虽已在解析时禁止，但序列化时仍可处理）
                        if (static_cast<unsigned char>(c) < 0x20) {
                            // 理论上不应出现，但为保险输出 \u00xx
                            oss_ << "\\u" << std::hex << std::setw(4) << std::setfill('0')
                                << static_cast<int>(static_cast<unsigned char>(c)) << std::dec;
                        }
                        else {
                            oss_ << c;
                        }
                    }
                }
                oss_ << '"';
            }

            void serializeArray(const array& a) {
                oss_ << '['; newline(); indent_ += 2;
                for (size_t i = 0; i < a.size(); ++i) {
                    writeIndent(); visit(a[i]);
                    if (i + 1 < a.size()) oss_ << ',';
                    newline();
                }
                indent_ -= 2; writeIndent(); oss_ << ']';
            }

            void serializeObject(const object& o) {
                oss_ << '{'; newline(); indent_ += 2;
                size_t i = 0;
                for (auto const& [k, v] : o) {
                    writeIndent(); oss_ << '"' << k << "\":";
                    if (pretty_) oss_ << ' ';
                    visit(v);
                    if (++i < o.size()) oss_ << ',';
                    newline();
                }
                indent_ -= 2; writeIndent(); oss_ << '}';
            }
        };

        // ---------- 路径解析 ----------
        struct PathStep {
            enum Type { NAME, INDEX } type;
            std::string name;
            size_t index;
        };

        // 解析路径字符串，支持转义 '.' '[' ']' '\'
        static std::vector<PathStep> parse_path(const std::string& path) {
            std::vector<PathStep> steps;
            if (path.empty()) return steps;

            std::string buffer;
            bool in_bracket = false;
            bool escape = false;

            for (size_t i = 0; i <= path.size(); ++i) {
                char c = (i < path.size()) ? path[i] : '\0';

                if (escape) {
                    if (c == '\0') throw json_exception("Invalid path: trailing \\");
                    buffer.push_back(c);
                    escape = false;
                    continue;
                }
                if (c == '\\') { escape = true; continue; }

                if (c == '.' || c == '[' || c == ']' || c == '\0') {
                    if (!buffer.empty()) {
                        if (in_bracket) {
                            // 索引处理
                            char* endptr = nullptr;
                            unsigned long long idx = std::strtoull(buffer.c_str(), &endptr, 10);
                            if (*endptr != '\0') throw json_exception("Invalid array index: " + buffer);
                            steps.push_back({ PathStep::INDEX, "", static_cast<size_t>(idx) });
                        }
                        else {
                            steps.push_back({ PathStep::NAME, buffer, 0 });
                        }
                        buffer.clear();
                    }
                    else if (c == '.' && i > 0 && path[i - 1] == '.') {
                        // 允许起始点号（如 .a.b），但不允许连续点号（如 a..b）
                        throw json_exception("Empty node in path (consecutive dots)");
                    }

                    if (c == '[') {
                        if (in_bracket) throw json_exception("Nested [");
                        in_bracket = true;
                    }
                    else if (c == ']') {
                        if (!in_bracket) throw json_exception("Unmatched ]");
                        in_bracket = false;
                    }
                    continue;
                }
                buffer.push_back(c);
            }
            if (in_bracket) throw json_exception("Unclosed [");
            if (!path.empty() && path.back() == '.') {
                throw json_exception("Trailing separator");
            }
            return steps;
        }
        // 非 const 路径查找
        json* find_path(const std::string& path) {
            auto steps = parse_path(path);
            if (steps.size() > 128) throw json_exception("Path depth too deep");
            json* current = this;
            for (const auto& step : steps) {
                if (step.type == PathStep::NAME) {
                    if (!current->is_object()) return nullptr;
                    auto& obj = current->as_object();
                    auto it = obj.find(step.name);
                    if (it == obj.end()) return nullptr;
                    current = &it->second;
                }
                else {
                    if (!current->is_array()) return nullptr;
                    auto& arr = current->as_array();
                    if (step.index >= arr.size()) return nullptr;
                    current = &arr[step.index];
                }
            }
            return current;
        }

        // const 路径查找
        const json* find_path(const std::string& path) const {
            auto steps = parse_path(path);
            const json* current = this;
            for (const auto& step : steps) {
                if (step.type == PathStep::NAME) {
                    if (!current->is_object()) return nullptr;
                    auto& obj = current->as_object();
                    auto it = obj.find(step.name);
                    if (it == obj.end()) return nullptr;
                    current = &it->second;
                }
                else {
                    if (!current->is_array()) return nullptr;
                    auto& arr = current->as_array();
                    if (step.index >= arr.size()) return nullptr;
                    current = &arr[step.index];
                }
            }
            return current;
        }

    public:
        // ---------- 构造函数 ----------
        json() noexcept : value_(std::monostate{}) {}
        json(std::nullptr_t) noexcept : value_(std::monostate{}) {}
        json(bool b) noexcept : value_(b) {}
        json(int64_t i) noexcept : value_(i) {}
        json(int i) noexcept : value_(static_cast<int64_t>(i)) {}
        json(uint64_t u) noexcept : value_(u) {}
        json(unsigned int u) noexcept : value_(static_cast<uint64_t>(u)) {}
        json(double d) noexcept : value_(d) {}
        json(const std::string& s) : value_(s) {}
        json(std::string&& s) : value_(std::move(s)) {}
        json(const char* s) : value_(std::string(s)) {}
        json(const array& a) : value_(a) {}
        json(array&& a) : value_(std::move(a)) {}
        json(const object& o) : value_(o) {}
        json(object&& o) : value_(std::move(o)) {}
        json(const krnln::unlnum& rn) : value_(rn) {}
        json(krnln::unlnum&& rn) : value_(std::move(rn)) {}
        json(std::initializer_list<object::value_type> init) : value_(object{ init }) {}

        /// 从字符串解析 JSON（严格模式）
        static json parse_from(std::string_view s) {
            Lexer lx(s);
            auto tks = lx.tokenize();
            return Parser(tks).parseValue();
        }

        /// 序列化为字符串
        /// \param escape 是否转义特殊字符（默认 true）
        /// \param pretty 是否美化输出（添加缩进和换行，默认 false）
        std::string dump(bool escape = true, bool pretty = false) const {
            Serializer sz(pretty, escape);
            sz.visit(*this);
            return sz.str();
        }

        // ---------- 类型检查 ----------
        bool is_null() const noexcept { return std::holds_alternative<std::monostate>(value_); }
        bool is_bool() const noexcept { return std::holds_alternative<bool>(value_); }
        bool is_int() const noexcept {
            return std::visit([](auto&& arg) -> bool {
                using T = std::decay_t<decltype(arg)>;
                if constexpr (std::is_same_v<T, int64_t>) {
                    return true;
                }
                else if constexpr (std::is_same_v<T, uint64_t>) {
                    return arg <= static_cast<uint64_t>(std::numeric_limits<int64_t>::max());
                }
                else if constexpr (std::is_same_v<T, double>) {
                    return std::isfinite(arg) &&
                        arg == std::floor(arg) &&
                        arg >= static_cast<double>(std::numeric_limits<int64_t>::min()) &&
                        arg <= static_cast<double>(std::numeric_limits<int64_t>::max());
                }
                else {
                    return false;
                }
                }, value_);
        }
        /// 值的类型标签。
        /// 注意名字：**不能**叫 type() —— 那会与上面的 enum class type 撞名，
        /// GCC 直接报 "declaration of 'const krnln::type krnln::json::type()'
        /// changes meaning of 'type'"，整个头文件编不过（MSVC 只是宽容）。
        /// 这与 AlGUI ABI 里 alg_widget_state 类型名撞函数名是同一类问题：
        /// 一个作用域里，类型名和函数名不能重名。
        const krnln::type kind() {
            switch (value_.index())
            {
            case 0: return type::Null;
            case 1: return type::Boolean;
            case 2:
            case 3:
            case 4:
            case 5:
                return type::Number;
            case 6: return type::String;
            case 7: return type::Array;
            case 8: return type::Object;
            default:
                break;
            }
            throw json_exception("Invalid JSON type");
        }
        bool is_uint() const noexcept {
            return std::visit([](auto&& arg) -> bool {
                using T = std::decay_t<decltype(arg)>;
                if constexpr (std::is_same_v<T, uint64_t>) {
                    return true;
                }
                else if constexpr (std::is_same_v<T, int64_t>) {
                    return arg >= 0;
                }
                else if constexpr (std::is_same_v<T, double>) {
                    return std::isfinite(arg) &&
                        arg == std::floor(arg) &&
                        arg >= 0.0 &&
                        arg <= static_cast<double>(std::numeric_limits<uint64_t>::max());
                }
                else {
                    return false;
                }
                }, value_);
        }
        bool is_double() const noexcept { return std::holds_alternative<double>(value_); }
        bool is_string() const noexcept { return std::holds_alternative<std::string>(value_); }
        bool is_array() const noexcept { return std::holds_alternative<array>(value_); }
        bool is_object() const noexcept { return std::holds_alternative<object>(value_); }
        bool is_nulnum() const noexcept { return std::holds_alternative<krnln::unlnum>(value_); }
        bool is_number() const noexcept { return is_int() || is_uint() || is_double() || is_nulnum(); }

        // 快速判断原始数字的具体类型


        // ---------- 值访问（会进行类型转换或抛出异常）----------
        bool as_bool() const {
            if (!is_bool()) throw json_exception("Not a boolean");
            return std::get<bool>(value_);
        }

        int64_t as_int(bool check_exact = false) const {
            return std::visit([check_exact](auto&& arg) -> int64_t {
                using T = std::decay_t<decltype(arg)>;
                if constexpr (std::is_same_v<T, int64_t>) {
                    return arg;
                }
                else if constexpr (std::is_same_v<T, uint64_t>) {
                    if (check_exact && arg > static_cast<uint64_t>(std::numeric_limits<int64_t>::max()))
                        throw json_exception("UInt64 value cannot be represented as int64 (overflow)");
                    return static_cast<int64_t>(arg);
                }
                else if constexpr (std::is_same_v<T, double>) {
                    if (!std::isfinite(arg))
                        throw json_exception("Double is not finite");
                    if (check_exact && arg != std::floor(arg))
                        throw json_exception("Double value has fractional part, cannot be exactly represented as int64");
                    if (arg < static_cast<double>(std::numeric_limits<int64_t>::min()) ||
                        arg > static_cast<double>(std::numeric_limits<int64_t>::max()))
                        throw json_exception("Double value out of range for int64");
                    return static_cast<int64_t>(arg);
                }
                else if constexpr (std::is_same_v<T, krnln::unlnum>) {
                    // 尝试从原始字符串转换
                    int64_t val;
                    const std::string& s = arg.to_string();
                    auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), val);
                    if (ec != std::errc()) {
                        throw json_exception("raw_number cannot be represented as int64");
                    }
                    return val;
                }
                else {
                    throw json_exception("Not a number");
                }
                }, value_);
        }

        uint64_t as_uint(bool check_exact = false) const {
            return std::visit([check_exact](auto&& arg) -> uint64_t {
                using T = std::decay_t<decltype(arg)>;
                if constexpr (std::is_same_v<T, uint64_t>) {
                    return arg;
                }
                else if constexpr (std::is_same_v<T, int64_t>) {
                    if (check_exact && arg < 0)
                        throw json_exception("Negative int64 cannot be represented as uint64");
                    return static_cast<uint64_t>(arg);
                }
                else if constexpr (std::is_same_v<T, double>) {
                    if (!std::isfinite(arg))
                        throw json_exception("Double is not finite");
                    if (check_exact && arg != std::floor(arg))
                        throw json_exception("Double value has fractional part, cannot be exactly represented as uint64");
                    if (arg < 0.0 || arg > static_cast<double>(std::numeric_limits<uint64_t>::max()))
                        throw json_exception("Double value out of range for uint64");
                    return static_cast<uint64_t>(arg);
                }
                else if constexpr (std::is_same_v<T, krnln::unlnum>) {
                    uint64_t val;
                    const std::string& s = arg.to_string();
                    auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), val);
                    if (ec != std::errc()) {
                        throw json_exception("raw_number cannot be represented as uint64");
                    }
                    return val;
                }
                else {
                    throw json_exception("Not a number");
                }
                }, value_);
        }

        double as_double(bool check_exact = false) const {
            return std::visit([check_exact](auto&& arg) -> double {
                using T = std::decay_t<decltype(arg)>;
                if constexpr (std::is_same_v<T, double>) {
                    return arg;
                }
                else if constexpr (std::is_same_v<T, int64_t>) {
                    if (check_exact) {
                        if (arg > (1LL << 53) || arg < -(1LL << 53))
                            throw json_exception("Int64 value cannot be represented as double without loss of precision");
                    }
                    return static_cast<double>(arg);
                }
                else if constexpr (std::is_same_v<T, uint64_t>) {
                    if (check_exact) {
                        if (arg > (1ULL << 53))
                            throw json_exception("UInt64 value cannot be represented as double without loss of precision");
                    }
                    return static_cast<double>(arg);
                }
                else if constexpr (std::is_same_v<T, krnln::unlnum>) {
                    double val = 0.0;
                    const std::string& s = arg.to_string();
                    if (!detail::chars_to_float(s.data(), s.data() + s.size(), val)) {
                        throw json_exception("raw_number cannot be represented as double");
                    }
                    return val;
                }
                else {
                    throw json_exception("Not a number");
                }
                }, value_);
        }
        double as_number() const { return as_double(); }

        const std::string& as_string() const {
            if (!is_string()) throw json_exception("Not a string");
            return std::get<std::string>(value_);
        }

        const array& as_array() const {
            if (!is_array()) throw json_exception("Not an array");
            return std::get<array>(value_);
        }

        const object& as_object() const {
            if (!is_object()) throw json_exception("Not an object");
            return std::get<object>(value_);
        }

        array& as_array() {
            if (!is_array()) throw json_exception("Not an array");
            return std::get<array>(value_);
        }

        object& as_object() {
            if (!is_object()) throw json_exception("Not an object");
            return std::get<object>(value_);
        }

        const krnln::unlnum& as_raw_number() const {

            if (!is_nulnum()) throw json_exception("Not a raw_number");
            return std::get<krnln::unlnum>(value_);
        }

        krnln::unlnum& as_raw_number() {
            if (!is_nulnum()) throw json_exception("Not a raw_number");
            return std::get<krnln::unlnum>(value_);

        }

        /// 返回未转义的原始 JSON 字符串（相当于 dump(false, false)）
        std::string as_raw() const { return dump(false, false); }

        // ---------- 修改容器 ----------
        void push_back(const json& j) {
            if (is_null()) { value_ = array(); }
            if (!is_array()) throw json_exception("push_back on non-array");
            std::get<array>(value_).push_back(j);
        }

        void add(const std::string& k, const json& v) {
            if (is_null()) { value_ = object(); }
            if (!is_object()) throw json_exception("add on non-object");
            std::get<object>(value_)[k] = v;
        }

        // ---------- 下标访问 ----------
        json& operator[](const std::string& k) {
            if (is_null()) { value_ = object(); }
            if (!is_object()) throw json_exception("Indexing non-object");
            return std::get<object>(value_)[k];
        }

        const json& operator[](const std::string& k) const {
            if (!is_object()) throw json_exception("Indexing non-object");
            auto const& obj = std::get<object>(value_);
            auto it = obj.find(k);
            if (it == obj.end()) throw json_exception("Key not found: " + k);
            return it->second;
        }

        json& operator[](size_t i) {
            if (is_null()) { value_ = array(); }
            if (!is_array()) throw json_exception("Indexing non-array");
            auto& arr = std::get<array>(value_);
            if (i >= arr.size()) throw json_exception("Out of bounds");
            return arr[i];
        }

        const json& operator[](size_t i) const {
            if (!is_array()) throw json_exception("Indexing non-array");
            auto const& arr = std::get<array>(value_);
            if (i >= arr.size()) throw json_exception("Out of bounds");
            return arr[i];
        }

        // ---------- 路径访问 ----------
        /// 通过路径字符串查询值，若路径不存在返回 nullptr（const 版本）
        const json& select(const std::string& path) const {
            auto ptr = find_path(path);
            if (!ptr) throw json_exception("Path not found: " + path);
            return *ptr;
        }

        /// 通过路径字符串查询值，若路径不存在返回 nullptr（非 const 版本）
        json& select(const std::string& path) {
            auto ptr = find_path(path);
            if (!ptr) throw json_exception("Path not found: " + path);
            return *ptr;
        }

        /// 检查对象中是否存在指定键（仅用于对象）
        bool contains(const std::string& key) const {
            if (!is_object()) throw json_exception("contains on non-object");
            return std::get<object>(value_).contains(key);
        }

        /// 检查路径是否存在
        bool exists(const std::string& path) const {
            return find_path(path) != nullptr;
        }

        /// 路径赋值：按路径设置值，中间节点不存在时自动创建（对象或数组根据下一步类型决定）
        /// 数组自动扩展时，最大允许索引为 100000（可调整）
        void set_path(const std::string& path, const json& value) {
            auto steps = parse_path(path);
            if (steps.empty()) {
                *this = value;
                return;
            }

            json* current = this;
            for (size_t i = 0; i < steps.size(); ++i) {
                const auto& step = steps[i];
                if (step.type == PathStep::NAME) {
                    // 确保当前是对象
                    if (!current->is_object()) {
                        *current = object();
                    }
                    auto& obj = current->as_object();

                    // 如果是最后一步，直接赋值（无论键是否存在）
                    if (i == steps.size() - 1) {
                        obj[step.name] = value;
                        return;
                    }

                    // 中间节点处理
                    auto it = obj.find(step.name);
                    if (it == obj.end()) {
                        const auto& next_step = steps[i + 1];
                        if (next_step.type == PathStep::NAME) {
                            obj[step.name] = object();
                        }
                        else {
                            obj[step.name] = array();
                        }
                        current = &obj[step.name];
                    }
                    else {
                        current = &it->second;
                    }
                }
                else {
                    if (current->is_null()) {
                        *current = array();
                    }
                    if (!current->is_array())
                        throw json_exception("Cannot set index on non-array");

                    auto& arr = current->as_array();
                    constexpr size_t MAX_ARRAY_INDEX = 100000;
                    if (step.index > MAX_ARRAY_INDEX)
                        throw json_exception("Array index too large: " + std::to_string(step.index));

                    if (step.index >= arr.size()) {
                        arr.resize(step.index + 1);
                    }

                    if (i == steps.size() - 1) {
                        arr[step.index] = value;
                        return;
                    }
                    else {
                        if (arr[step.index].is_null()) {
                            const auto& next_step = steps[i + 1];
                            if (next_step.type == PathStep::NAME) {
                                arr[step.index] = object();
                            }
                            else {
                                arr[step.index] = array();
                            }
                        }
                        current = &arr[step.index];
                    }
                }
            }
        }
    };

    // ---------------------------------------------------------------------
    //  object 的方法体：放在 json 完整之后
    //  （在 json 定义里写会立刻要求 json 完整，那正是原来编不过的原因）
    // ---------------------------------------------------------------------
    inline object::object() = default;
    inline object::object(std::initializer_list<value_type> init)
        : items_(std::make_unique<container>(init)) {}
    inline object::object(const object& other)
        : items_(other.items_ ? std::make_unique<container>(*other.items_) : nullptr) {}
    inline object::object(object&& other) noexcept : items_(std::move(other.items_)) {}
    inline object& object::operator=(const object& other) {
        if (this != &other) {
            // 深拷贝：JSON 是值语义，拷贝出来的对象必须能独立修改
            items_ = other.items_ ? std::make_unique<container>(*other.items_) : nullptr;
        }
        return *this;
    }
    inline object& object::operator=(object&& other) noexcept {
        items_ = std::move(other.items_);
        return *this;
    }
    inline object::~object() = default;

    inline void object::ensure() {
        if (!items_) items_ = std::make_unique<container>();
    }

    inline const object::container& object::storage() const noexcept {
        static const container kEmpty{};
        return items_ ? *items_ : kEmpty;
    }

    inline object::iterator object::begin() noexcept { ensure(); return items_->begin(); }
    inline object::iterator object::end() noexcept { ensure(); return items_->end(); }
    inline object::const_iterator object::begin() const noexcept { return storage().begin(); }
    inline object::const_iterator object::end() const noexcept { return storage().end(); }
    inline size_t object::size() const noexcept { return storage().size(); }
    inline bool object::empty() const noexcept { return storage().empty(); }

    inline object::iterator object::find(std::string_view key) noexcept {
        ensure();
        for (auto it = items_->begin(); it != items_->end(); ++it) {
            if (it->first == key) return it;
        }
        return items_->end();
    }

    inline object::const_iterator object::find(std::string_view key) const noexcept {
        const container& c = storage();
        for (auto it = c.begin(); it != c.end(); ++it) {
            if (it->first == key) return it;
        }
        return c.end();
    }

    inline bool object::contains(std::string_view key) const noexcept {
        return find(key) != storage().end();
    }

    inline json& object::operator[](const std::string& key) {
        ensure();
        auto it = find(key);
        if (it != items_->end()) return it->second;
        items_->emplace_back(key, json());
        return items_->back().second;
    }

    inline const json& object::at(std::string_view key) const {
        auto it = find(key);
        if (it == storage().end()) throw json_exception("Key not found: " + std::string(key));
        return it->second;
    }

    inline void object::emplace(std::string key, json value) {
        ensure();
        auto it = find(key);
        if (it != items_->end()) return;          // 已存在则保持原值
        items_->emplace_back(std::move(key), std::move(value));
    }

    inline size_t object::erase(std::string_view key) {
        auto it = find(key);
        if (it == end()) return 0;
        items_->erase(it);
        return 1;
    }

    inline void object::clear() noexcept {
        if (items_) items_->clear();
    }

} // namespace krnln

#endif