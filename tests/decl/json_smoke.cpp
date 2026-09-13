// ============================================================================
//  vendored krnln::json 的冒烟测试
//
//  为什么值得单独测一遍：这是**别人的代码被拷进来的第一道关**。
//  "拷了个 JSON 库"最常见的三种翻车是：
//    1. 拷错版本 / 拷漏依赖（拷来的是旧版，或者少一个 unlnum.hpp）
//    2. 数值语义不是自己以为的（整数被转成 double、超长数字被截断）
//    3. 缺键 / 坏 JSON 直接抛异常，调用方却按"返回空值"在写代码
//  这三条这里都断言一遍。返回 0 = 全部通过。
// ============================================================================
#include <krnln/json.hpp>

#include <cmath>
#include <cstdio>
#include <exception>
#include <string>

namespace {

int g_failures = 0;

void check(bool ok, const char* name, const std::string& detail = {}) {
    std::printf("[json] %-46s %s%s%s\n", name, ok ? "OK" : "不符 ✘",
                detail.empty() ? "" : "  ", detail.c_str());
    if (!ok) ++g_failures;
}

/// 安全取值（声明式层的适配层将来也是这么写的）：先探再取，不靠异常做流程控制
std::string get_string(const krnln::json& obj, const char* key) {
    if (!obj.is_object() || !obj.contains(key)) return {};
    const krnln::json& value = obj[key];
    return value.is_string() ? value.as_string() : std::string{};
}

/// 结构比较。
/// 为什么不能直接比 dump 出来的字符串：json 的对象是 **unordered_map**，
/// 遍历顺序不保证（两个内容相同的对象 dump 出来的键序可能不同）。
/// "dump 结果可以当指纹用"是个想当然的假设 —— 这条本身就是 vendor 一个库时该记下来的事实。
bool structural_equal(const krnln::json& a, const krnln::json& b) {
    using krnln::json;
    if (a.is_null() || b.is_null()) return a.is_null() && b.is_null();
    if (a.is_object() && b.is_object()) {
        const auto& oa = a.as_object();
        const auto& ob = b.as_object();
        if (oa.size() != ob.size()) return false;
        for (const auto& [key, value] : oa) {
            auto it = ob.find(key);
            if (it == ob.end() || !structural_equal(value, it->second)) return false;
        }
        return true;
    }
    if (a.is_array() && b.is_array()) {
        const auto& aa = a.as_array();
        const auto& ab = b.as_array();
        if (aa.size() != ab.size()) return false;
        for (size_t i = 0; i < aa.size(); ++i) {
            if (!structural_equal(aa[i], ab[i])) return false;
        }
        return true;
    }
    // 数值：同族比较（int/uint/unlnum/double 之间不混着比，避免掩盖精度问题）
    if (a.is_number() && b.is_number()) return a.as_raw() == b.as_raw();
    if (a.is_string() && b.is_string()) return a.as_string() == b.as_string();
    if (a.is_bool() && b.is_bool()) return a.as_bool() == b.as_bool();
    return false;
}

int run_checks() {
    using krnln::json;

    // ---- 1. 基本解析：嵌套对象 / 数组 / 中文 / 转义 ----
    const std::string text = R"({
        "window": { "title": "AlGUI 声明式层", "width": 900, "height": 540,
                    "children": [ { "type": "button", "text": "确定" },
                                  { "type": "label",  "text": "含引号" } ] },
        "styles": { "--bg": "#101216", "button": { "radius": 10.5 } }
    })";

    json doc;
    bool parsed = true;
    try {
        doc = json::parse_from(text);
    } catch (const krnln::json_exception& e) {
        parsed = false;
        std::printf("[json] 解析异常: %s\n", e.what());
    }
    check(parsed, "解析嵌套文档");
    if (!parsed) return 1;

    check(doc.is_object() && doc.contains("window"), "顶层是对象且含 window");
    const json& window = doc["window"];
    check(get_string(window, "title") == "AlGUI 声明式层", "UTF-8 字符串值正确",
          get_string(window, "title"));
    check(window.contains("width") && window["width"].is_int() && window["width"].as_int() == 900,
          "整数仍是整数（没被变成 double）");

    const json& children = window["children"];
    check(children.is_array() && children.as_array().size() == 2, "数组长度 2");
    check(get_string(children[size_t{1}], "text") == "含引号", "数组元素取值正确",
          get_string(children[size_t{1}], "text"));

    // ---- 2. 超长数字：必须原样保留，不能被 double 吃掉精度 ----
    const std::string big = "123456789012345678901234567890";
    json big_doc = json::parse_from("{\"n\": " + big + ", \"f\": 0.30000000000000004}");
    const json& n = big_doc["n"];
    check(n.is_nulnum() || n.is_uint(), "超长整数走 unlnum/uint 分支（不是 double）",
          n.is_nulnum() ? "unlnum" : "uint64");
    check(n.as_raw() == big, "超长整数原样往返", n.as_raw());

    // 高精度小数：这个库会把"double 存不下原样"的小数保留成 unlnum（原始文本），
    // 所以断言要看两种情况 —— 这正是不该"想当然以为就是 double"的例子
    const json& f = big_doc["f"];
    const std::string f_kind = f.is_double() ? "double" : (f.is_nulnum() ? "unlnum" : "其他");
    const bool f_ok = f.is_double()
                          ? std::fabs(f.as_double() - 0.30000000000000004) < 1e-18
                          : (f.is_nulnum() && f.as_raw() == "0.30000000000000004");
    check(f_ok, "高精度小数不丢精度", f_kind + " " + f.as_raw());
    check(std::fabs(f.as_double() - 0.30000000000000004) < 1e-17,
          "无论哪种存储，as_double() 都能拿到正确数值");

    // ---- 3. 往返：结构一致（不能拿 dump 字符串当指纹，见 structural_equal 注释）----
    const json round = json::parse_from(doc.dump(false, false));
    check(structural_equal(round, doc), "dump → parse 结构一致");
    check(doc.dump(false, false) == doc.dump(false, false), "同一对象重复 dump 稳定");
    check(!doc.dump(true, true).empty(), "pretty dump 可用（非空）");

    // ---- 3a. 键序 = 插入序（跨平台修复 object 时顺带得到的性质）----
    // 原来对象是 unordered_map，pretty 输出的键序看着是随机的 —— 对"人读/进版本库"的
    // 声明式文件来说这是硬伤。现在 dump 出来的顺序必须与插入顺序一致。
    {
        json ordered = json::parse_from(R"({"z":1,"a":2,"m":3})");
        const std::string dumped = ordered.dump(false, false);
        check(dumped == R"({"z":1,"a":2,"m":3})", "对象键序 = 插入序（不再随机）", dumped);
    }

    // ---- 3b. 转义与换行：值层面验证（放在普通字符串里写，免得跟原始字符串字面量的结束符打架）----
    const json esc = json::parse_from("{\"t\": \"a\\\"b\\\\c\\nd\"}");
    check(esc["t"].as_string() == "a\"b\\c\nd", "引号/反斜杠/换行转义正确还原",
          esc["t"].as_raw());

    // ---- 4. 坏 JSON：必须是异常，而不是静默给出半个结果 ----
    bool threw = false;
    try {
        json::parse_from("{\"a\": }");
    } catch (const krnln::json_exception&) {
        threw = true;
    }
    check(threw, "坏 JSON 抛 json_exception（调用方必须捕获）");

    // ---- 5. 缺键：contains/exists 是"不抛"的探路方式 ----
    bool contains_threw = false;
    bool missing_reported = false;
    try {
        missing_reported = !window.contains("不存在的键");
    } catch (const krnln::json_exception&) {
        contains_threw = true;
    }
    check(!contains_threw && missing_reported, "contains() 对缺键返回 false 且不抛");

    bool subscript_threw = false;
    try {
        (void)window["不存在的键"];
    } catch (const krnln::json_exception&) {
        subscript_threw = true;
    }
    check(subscript_threw, "operator[] 取缺键会抛（适配层必须先 contains）");

    // ---- 6. 路径访问：声明式层做变量/样式覆盖时会用 ----
    json styled = json::parse_from(R"({"button": {"radius": 4, "colors": ["#fff", "#000"]}})");
    check(styled.exists("button.radius"), "exists(路径) 能找到嵌套键");
    check(styled.exists("button.colors[1]"), "exists(路径) 支持数组下标");
    check(!styled.exists("button.nope"), "exists(路径) 对不存在的路径返回 false");
    styled.set_path("button.radius", json(12));
    check(styled["button"]["radius"].as_int() == 12, "set_path 覆盖已有值");
    styled.set_path("button.shadow.blur", json(6));
    check(styled["button"]["shadow"]["blur"].as_int() == 6, "set_path 自动创建中间对象");

    if (g_failures == 0) {
        std::printf("[json] 全部通过 ✔（vendor 版本可用）\n");
        return 0;
    }
    std::printf("[json] 失败 %d 项 ✘\n", g_failures);
    return 1;
}

} // namespace

int main() {
    // 不缓冲：万一中途崩了，也要能看到"最后通过到哪一项"。
    // 管道里 stdout 是全缓冲的，一崩就什么都不剩 —— 这个测试本身刚踩过一次。
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    try {
        return run_checks();
    } catch (const std::exception& e) {
        std::printf("[json] 逃逸的异常: %s\n", e.what());
        return 2;
    } catch (...) {
        std::printf("[json] 逃逸的未知异常\n");
        return 3;
    }
}
