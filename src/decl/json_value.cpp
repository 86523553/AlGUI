// yyjson 适配器。将输入和解析错误转换为声明式文档所需的数据和诊断。
#include "decl/json_value.h"

#include <yyjson.h>

#include <utility>

namespace alg::decl {

namespace {

/// 将错误码转换为中文诊断，保留 yyjson 原始消息和错误位置。
std::string describe_read_error(const yyjson_read_err& err) {
    std::string out = "JSON 解析失败: ";
    out += (err.msg != nullptr && err.msg[0] != '\0') ? err.msg : "未知错误";
    out += "（字节位置 ";
    out += std::to_string(err.pos);
    out += "）";
    return out;
}

constexpr int32_t kMaxJsonDepth = 256;   ///< 允许的最大嵌套深度。

/// 解析前检查嵌套深度，扫描括号时跳过字符串中的内容，超限返回诊断。
bool depth_ok(std::string_view text, int32_t* out_max_depth) {
    int32_t depth = 0;
    int32_t max_depth = 0;
    bool in_string = false;
    bool escaped = false;
    for (char c : text) {
        if (in_string) {
            if (escaped) {
                escaped = false;
            } else if (c == '\\') {
                escaped = true;
            } else if (c == '"') {
                in_string = false;
            }
            continue;
        }
        if (c == '"') {
            in_string = true;
        } else if (c == '{' || c == '[') {
            if (++depth > kMaxJsonDepth) {
                if (out_max_depth != nullptr) *out_max_depth = depth;
                return false;
            }
            if (depth > max_depth) max_depth = depth;
        } else if (c == '}' || c == ']') {
            if (depth > 0) --depth;
        }
    }
    if (out_max_depth != nullptr) *out_max_depth = max_depth;
    return true;
}

} // namespace


//  JsonValue

bool JsonValue::is_null() const { return value_ == nullptr || yyjson_is_null(value_); }
bool JsonValue::is_object() const { return value_ != nullptr && yyjson_is_obj(value_); }
bool JsonValue::is_array() const { return value_ != nullptr && yyjson_is_arr(value_); }
bool JsonValue::is_string() const { return value_ != nullptr && yyjson_is_str(value_); }
bool JsonValue::is_bool() const { return value_ != nullptr && yyjson_is_bool(value_); }
bool JsonValue::is_number() const { return value_ != nullptr && yyjson_is_num(value_); }

bool JsonValue::as_bool() const { return is_bool() ? yyjson_get_bool(value_) : false; }

double JsonValue::as_double() const {
    if (!is_number()) return 0.0;
    // 整数与实数统一按 double 取：声明式层只用它做像素/字号/CSS 文本（见头文件的语义约定）
    return yyjson_get_num(value_);
}

std::string_view JsonValue::as_string() const {
    if (!is_string()) return {};
    const char* s = yyjson_get_str(value_);
    if (s == nullptr) return {};
    return std::string_view(s, static_cast<size_t>(yyjson_get_len(value_)));
}

bool JsonValue::contains(std::string_view key) const {
    return value_ != nullptr && yyjson_obj_getn(value_, key.data(), key.size()) != nullptr;
}

JsonValue JsonValue::operator[](std::string_view key) const {
    if (value_ == nullptr) return {};
    yyjson_val* v = yyjson_obj_getn(value_, key.data(), key.size());
    return v != nullptr ? JsonValue(doc_, v) : JsonValue{};
}

JsonValue JsonValue::operator[](size_t index) const {
    if (value_ == nullptr || !yyjson_is_arr(value_)) return {};
    if (index >= yyjson_arr_size(value_)) return {};
    return JsonValue(doc_, yyjson_arr_get(value_, index));
}

JsonValue::Object JsonValue::as_object() const { return Object(doc_, value_); }
JsonValue::Array  JsonValue::as_array() const { return Array(doc_, value_); }


//  Object

size_t JsonValue::Object::size() const {
    if (value_ == nullptr || !yyjson_is_obj(value_)) return 0;
    return yyjson_obj_size(value_);
}

JsonValue::Object::const_iterator JsonValue::Object::begin() const {
    if (size() == 0) return end();
    return const_iterator(doc_, value_, 0, /*at_end=*/false);
}

JsonValue::Object::const_iterator JsonValue::Object::end() const {
    return const_iterator(doc_, value_, size(), /*at_end=*/true);
}

JsonValue::Object::Member JsonValue::Object::const_iterator::operator*() const {
    // 用迭代器取第 index_ 个键值对（yyjson 的容器遍历就是这条 API）
    yyjson_obj_iter it = yyjson_obj_iter_with(value_);
    yyjson_val* k = nullptr;
    yyjson_val* v = nullptr;
    for (size_t i = 0; i <= index_; ++i) {
        k = yyjson_obj_iter_next(&it);
        if (k == nullptr) return Member{};
        v = yyjson_obj_iter_get_val(k);
    }
    return Member{key_view(k), JsonValue(doc_, v)};
}

JsonValue::Object::const_iterator& JsonValue::Object::const_iterator::operator++() {
    if (++index_ >= (value_ != nullptr && yyjson_is_obj(value_) ? yyjson_obj_size(value_) : 0)) {
        at_end_ = true;
    }
    return *this;
}

JsonValue::Object::const_iterator JsonValue::Object::find(std::string_view key) const {
    if (value_ == nullptr || !yyjson_is_obj(value_)) return end();
    yyjson_obj_iter it = yyjson_obj_iter_with(value_);
    size_t i = 0;
    while (yyjson_val* k = yyjson_obj_iter_next(&it)) {
        if (key_view(k) == key) return const_iterator(doc_, value_, i, /*at_end=*/false);
        ++i;
    }
    return end();
}

std::string_view JsonValue::Object::key_view(yyjson_val* key) {
    if (key == nullptr) return {};
    const char* s = yyjson_get_str(key);
    if (s == nullptr) return {};
    return std::string_view(s, static_cast<size_t>(yyjson_get_len(key)));
}


//  Array

size_t JsonValue::Array::size() const {
    if (value_ == nullptr || !yyjson_is_arr(value_)) return 0;
    return yyjson_arr_size(value_);
}

JsonValue JsonValue::Array::operator[](size_t index) const {
    if (value_ == nullptr || index >= yyjson_arr_size(value_)) return {};
    return JsonValue(doc_, yyjson_arr_get(value_, index));
}

JsonValue::Array::const_iterator JsonValue::Array::begin() const {
    if (size() == 0) return end();
    return const_iterator(doc_, value_, 0, /*at_end=*/false);
}

JsonValue::Array::const_iterator JsonValue::Array::end() const {
    return const_iterator(doc_, value_, size(), /*at_end=*/true);
}

JsonValue JsonValue::Array::const_iterator::operator*() const {
    if (value_ == nullptr || index_ >= yyjson_arr_size(value_)) return {};
    return JsonValue(doc_, yyjson_arr_get(value_, index_));
}

JsonValue::Array::const_iterator& JsonValue::Array::const_iterator::operator++() {
    if (++index_ >= (value_ != nullptr && yyjson_is_arr(value_) ? yyjson_arr_size(value_) : 0)) {
        at_end_ = true;
    }
    return *this;
}


//  JsonDocument

JsonDocument::JsonDocument(JsonDocument&& other) noexcept
    : doc_(other.doc_), root_(other.root_), error_(std::move(other.error_)) {
    other.doc_ = nullptr;
    other.root_ = JsonValue{};
}

JsonDocument& JsonDocument::operator=(JsonDocument&& other) noexcept {
    if (this != &other) {
        if (doc_ != nullptr) yyjson_doc_free(doc_);
        doc_ = other.doc_;
        root_ = other.root_;
        error_ = std::move(other.error_);
        other.doc_ = nullptr;
        other.root_ = JsonValue{};
    }
    return *this;
}

JsonDocument::~JsonDocument() {
    if (doc_ != nullptr) yyjson_doc_free(doc_);
}

JsonDocument JsonDocument::parse(std::string_view json_utf8) {
    JsonDocument out;
    if (json_utf8.empty()) {
        out.error_.ok = false;
        out.error_.message = "JSON 解析失败: 输入为空";
        return out;
    }
    // 先过深度闸门：超了给诊断，不喂给后端（递归解析器会爆栈，见 depth_ok 的注释）
    int32_t max_depth = 0;
    if (!depth_ok(json_utf8, &max_depth)) {
        out.error_.ok = false;
        out.error_.message = "JSON 解析失败: 嵌套太深（上限 " + std::to_string(kMaxJsonDepth) +
                             " 层，这一份超过 " + std::to_string(max_depth) + " 层）";
        return out;
    }
    yyjson_read_err err{};
    // 默认按 RFC 8259 解析，拒绝尾逗号、注释、非法 UTF-8 和多余前导零。
    yyjson_doc* doc = yyjson_read_opts(const_cast<char*>(json_utf8.data()), json_utf8.size(),
                                       YYJSON_READ_NOFLAG, nullptr, &err);
    if (doc == nullptr) {
        out.error_.ok = false;
        out.error_.pos = err.pos;
        out.error_.message = describe_read_error(err);
        return out;
    }
    out.doc_ = doc;
    out.root_ = JsonValue(doc, yyjson_doc_get_root(doc));
    out.error_.ok = true;
    return out;
}

} // namespace alg::decl
