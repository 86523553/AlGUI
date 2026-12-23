// 声明式文档只通过本接口读取 yyjson。底层 API 使用非 const 指针，对外仅提供只读视图。
// 缺键或类型不匹配时返回空值，数值和字符串访问器分别回退为 0 和空串。
// 对象保留插入顺序，整数与实数统一按 double 读取。
#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

/// 后端的值类型：只前向声明，不要把 yyjson.h 带进本头文件
/// （否则每个 include 它的翻译单元都要吃第三方头，`SYSTEM` include 也就白设了）
struct yyjson_val;
struct yyjson_doc;

namespace alg::decl {

/// 后端解析失败时的诊断（错误码 + `pos` 字节位置）。成功时 `ok == true`、`message` 为空。
struct JsonParseError {
    bool        ok = true;
    std::string message;   ///< 已经包含"位置 N"的完整文案，可直接进 Diagnostic
    size_t      pos = 0;   ///< 出错字节位置（0 起）；ok 时无意义
};

/// 一个 JSON 值（只读）。空值（没有这个键 / null）用默认构造表示。
class JsonValue {
public:
    JsonValue() = default;
    JsonValue(yyjson_doc* doc, yyjson_val* value) : doc_(doc), value_(value) {}

    bool is_null() const;
    bool is_object() const;
    bool is_array() const;
    bool is_string() const;
    bool is_bool() const;
    bool is_number() const;      ///< 整数与实数都算

    /// 布尔值；不是布尔返回 false（与"先探再取"的约定一致）
    bool as_bool() const;
    /// 以 double 读取数值，非数字返回 0。
    double as_double() const;
    /// 字符串；不是字符串返回空。视图的生存期 = 文档（`JsonValue` 持有文档指针）
    std::string_view as_string() const;

    // 对象
    class Object;
    /// 键值对序列（插入序）。不是对象时返回空序列（size()==0），不抛
    Object as_object() const;
    /// 键是否存在（非对象恒 false）
    bool contains(std::string_view key) const;
    /// 读取键值，缺键返回空值。
    JsonValue operator[](std::string_view key) const;

    // 数组
    class Array;
    /// 元素序列。不是数组时返回空序列（size()==0），不抛
    Array as_array() const;
    /// 按索引读取数组元素，越界或类型不匹配时返回空值。
    JsonValue operator[](size_t index) const;

private:
    yyjson_doc* doc_ = nullptr;
    yyjson_val* value_ = nullptr;
};

/// 对象的键值对序列。按插入序遍历（转储/版本库友好）。
class JsonValue::Object {
public:
    struct Member {
        std::string_view key;
        JsonValue        value;
    };

    Object() = default;
    explicit Object(yyjson_doc* doc, yyjson_val* value) : doc_(doc), value_(value) {}

    size_t size() const;
    bool empty() const { return size() == 0; }

    class const_iterator;
    const_iterator begin() const;
    const_iterator end() const;

    /// 按键线性查找，适用于较小的文档对象。
    const_iterator find(std::string_view key) const;

private:
    /// 键（yyjson 里键是独立对象，不在字符串池里）→ 视图；生存期与文档相同
    static std::string_view key_view(yyjson_val* key);

    yyjson_doc* doc_ = nullptr;
    yyjson_val* value_ = nullptr;
};

class JsonValue::Object::const_iterator {
public:
    const_iterator() = default;
    const_iterator(yyjson_doc* doc, yyjson_val* value, size_t index, bool at_end)
        : doc_(doc), value_(value), index_(index), at_end_(at_end) {}

    Member operator*() const;

    const_iterator& operator++();
    bool operator==(const const_iterator& other) const {
        return at_end_ == other.at_end_ && (at_end_ || index_ == other.index_);
    }
    bool operator!=(const const_iterator& other) const { return !(*this == other); }

private:
    yyjson_doc* doc_ = nullptr;
    yyjson_val* value_ = nullptr;
    size_t      index_ = 0;
    bool        at_end_ = true;
};

/// 数组的元素序列。
class JsonValue::Array {
public:
    Array() = default;
    explicit Array(yyjson_doc* doc, yyjson_val* value) : doc_(doc), value_(value) {}

    size_t size() const;
    bool empty() const { return size() == 0; }
    /// 越界返回空值（不抛）—— 调用方要自己先看 size()
    JsonValue operator[](size_t index) const;

    class const_iterator;
    const_iterator begin() const;
    const_iterator end() const;

private:
    yyjson_doc* doc_ = nullptr;
    yyjson_val* value_ = nullptr;
};

class JsonValue::Array::const_iterator {
public:
    const_iterator() = default;
    const_iterator(yyjson_doc* doc, yyjson_val* value, size_t index, bool at_end)
        : doc_(doc), value_(value), index_(index), at_end_(at_end) {}

    JsonValue operator*() const;

    const_iterator& operator++();
    bool operator==(const const_iterator& other) const {
        return (at_end_ && other.at_end_) ||
               (!at_end_ && !other.at_end_ && value_ == other.value_ && index_ == other.index_);
    }
    bool operator!=(const const_iterator& other) const { return !(*this == other); }

private:
    yyjson_doc* doc_ = nullptr;
    yyjson_val* value_ = nullptr;
    size_t      index_ = 0;
    bool        at_end_ = true;
};


//  解析


/// doc_ 拥有 yyjson 文档内存，root_ 及其派生视图仅在文档存活时有效。
class JsonDocument {
public:
    JsonDocument() = default;
    ~JsonDocument();
    JsonDocument(const JsonDocument&) = delete;
    JsonDocument& operator=(const JsonDocument&) = delete;
    JsonDocument(JsonDocument&& other) noexcept;
    JsonDocument& operator=(JsonDocument&& other) noexcept;

    /// 解析 UTF-8 JSON 文本。失败时 `error().ok == false`，`root()` 是空值。
    /// 不抛异常（后端的错误码 + 字节位置在这里翻成诊断）。
    static JsonDocument parse(std::string_view json_utf8);

    bool                  ok() const { return error_.ok; }
    const JsonParseError& error() const { return error_; }
    JsonValue             root() const { return root_; }

private:
    yyjson_doc*   doc_ = nullptr;
    JsonValue     root_{};
    JsonParseError error_{};
};

} // namespace alg::decl
