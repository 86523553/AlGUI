// ============================================================================
//  样式表解析 + 层叠求值的断言测试
//
//  这个测试的重点不是"能解析"，而是**把语义钉死**：
//    特异性怎么算、同分谁赢、伪类落到哪个状态槽、变量怎么替换、
//    以及"不支持的东西必须报出来"（XCGUI 最大的坑就是静默失效：
//    颜色长度不对、资源名拼错、属性名写错，全都悄悄不生效）。
// ============================================================================
#include "decl/stylesheet.h"

#include <cstdio>
#include <exception>
#include <string>
#include <vector>

namespace {

int g_failures = 0;

void check(bool ok, const char* name, const std::string& detail = {}) {
    std::printf("[css] %-52s %s%s%s\n", name, ok ? "OK" : "不符 ✘",
                detail.empty() ? "" : "  ", detail.c_str());
    if (!ok) ++g_failures;
}

using alg::decl::Diagnostic;
using alg::decl::StyleSheet;

/// 取某元素某状态下"最终生效"的属性值文本（层叠之后）
std::string effective(const StyleSheet& sheet, const StyleSheet::Match& element, int32_t state,
                      const std::string& property) {
    const std::vector<const alg::decl::Declaration*> decls = sheet.resolve(element, state);
    const alg::decl::Declaration* winner = nullptr;
    for (const alg::decl::Declaration* decl : decls) {
        if (decl->name == property) winner = decl;      // 已按 (特异性, 顺序) 排序：后者覆盖前者
    }
    if (winner == nullptr) return "<缺失>";
    switch (winner->value.kind) {
        case alg::decl::Value::Kind::Color: {
            char buf[32];
            std::snprintf(buf, sizeof(buf), "#%02X%02X%02X%02X", winner->value.color.r,
                          winner->value.color.g, winner->value.color.b, winner->value.color.a);
            return buf;
        }
        case alg::decl::Value::Kind::Number: {
            char buf[32];
            std::snprintf(buf, sizeof(buf), "%.3f", static_cast<double>(winner->value.number));
            return buf;
        }
        case alg::decl::Value::Kind::String:
            return winner->value.text;
        default:
            return "<空值>";
    }
}

bool has_error(const StyleSheet& sheet, const char* keyword) {
    for (const Diagnostic& d : sheet.diagnostics()) {
        if (d.level == Diagnostic::Level::Error && d.message.find(keyword) != std::string::npos) {
            return true;
        }
    }
    return false;
}

int run_checks() {
    // ---- 1. 基本解析：注释、逗号选择器列表、三种值类型 ----
    {
        const char* css = R"(
            /* 注释里有 button {} 也不该被当成规则 */
            button, label {
                background-color: #4B3A6E;
                border-radius: 10px;
                text: "确定";
            }
        )";
        const StyleSheet sheet = StyleSheet::parse(css);
        check(sheet.error_count() == 0, "基本规则解析无错误", sheet.report());
        check(sheet.rules().size() == 1, "一条规则");
        check(sheet.rules()[0].selectors.size() == 2, "逗号选择器列表 = 2 个选择器");

        const StyleSheet::Match btn{"button", "", {}};
        check(effective(sheet, btn, StyleSheet::kAnyStateSlot, "background-color") == "#4B3A6EFF",
              "颜色值解析（#RRGGBB → 255 alpha）",
              effective(sheet, btn, StyleSheet::kAnyStateSlot, "background-color"));
        check(effective(sheet, btn, StyleSheet::kAnyStateSlot, "border-radius") == "10.000",
              "数字值解析（px 单位）");
        check(effective(sheet, btn, StyleSheet::kAnyStateSlot, "text") == "确定",
              "字符串值解析（去引号）");

        const StyleSheet::Match lbl{"label", "", {}};
        check(effective(sheet, lbl, StyleSheet::kAnyStateSlot, "background-color") == "#4B3A6EFF",
              "同一规则也命中 label");
        const StyleSheet::Match win{"window", "", {}};
        check(effective(sheet, win, StyleSheet::kAnyStateSlot, "background-color") == "<缺失>",
              "不命中的类型拿不到值");
    }

    // ---- 2. 选择器：.class / #id / 复合 + 特异性排序 ----
    {
        const char* css = R"(
            button            { background-color: #111111; }
            button.primary    { background-color: #222222; }
            #ok               { background-color: #333333; }
            button.primary:disabled { background-color: #444444; }
        )";
        const StyleSheet sheet = StyleSheet::parse(css);
        check(sheet.error_count() == 0, "选择器用例无错误", sheet.report());

        const StyleSheet::Match plain{"button", "", {}};
        const StyleSheet::Match primary{"button", "", {"primary"}};
        const StyleSheet::Match other{"button", "", {"secondary"}};
        const StyleSheet::Match by_id{"button", "ok", {}};
        const StyleSheet::Match both{"button", "ok", {"primary"}};

        check(effective(sheet, plain, -1, "background-color") == "#111111FF", "类型选择器");
        check(effective(sheet, primary, -1, "background-color") == "#222222FF", "类选择器覆盖类型");
        check(effective(sheet, other, -1, "background-color") == "#111111FF", "没这个类就不命中");
        check(effective(sheet, by_id, -1, "background-color") == "#333333FF", "id 选择器");
        check(effective(sheet, both, -1, "background-color") == "#333333FF",
              "id(100) 胜过 class(10) + 类型(1)");
        check(effective(sheet, both, 4, "background-color") == "#444444FF",
              "伪类规则只写进它对应的状态槽（:disabled → 槽 4）");
        check(effective(sheet, both, -1, "background-color") == "#333333FF",
              "基态不受伪类规则影响");
        check(sheet.rules()[3].selectors[0].specificity == 21,
              "特异性 = 类型1 + 类10 + 伪类10（这条没有 id）",
              std::to_string(sheet.rules()[3].selectors[0].specificity));

        // 带 id 的那条：100 + 10(class) + 10(pseudo) + 1(type) = 121
        const StyleSheet with_id = StyleSheet::parse(
            "button#ok.primary:hover { color: #fff; }");
        check(with_id.rules()[0].selectors[0].specificity == 121,
              "button#ok.primary:hover 的特异性 = 121",
              std::to_string(with_id.rules()[0].selectors[0].specificity));
    }

    // ---- 3. 同分时靠出现顺序（不能靠"文件里谁先谁后看不出来"）----
    {
        const char* css = R"(
            button { background-color: #AAAAAA; }
            button { background-color: #BBBBBB; }
        )";
        const StyleSheet sheet = StyleSheet::parse(css);
        const StyleSheet::Match btn{"button", "", {}};
        check(effective(sheet, btn, -1, "background-color") == "#BBBBBBFF", "同特异性：后写的赢");
    }

    // ---- 4. 变量：先用后定义、fallback、循环、缺失 ----
    {
        const char* css = R"(
            button { background-color: var(--accent); border-radius: var(--radius, 8px); }
            :root { --accent: #102030; --radius: 12px; }
        )";
        const StyleSheet sheet = StyleSheet::parse(css);
        check(sheet.error_count() == 0, "变量用例无错误", sheet.report());
        const StyleSheet::Match btn{"button", "", {}};
        check(effective(sheet, btn, -1, "background-color") == "#102030FF",
              "变量先用后定义也能解析（收尾再求值）");
        check(effective(sheet, btn, -1, "border-radius") == "12.000", "变量覆盖 var() 的缺省值");

        const StyleSheet fallback = StyleSheet::parse(
            "button { border-radius: var(--missing, 6px); }");
        check(fallback.error_count() == 0, "缺失变量有 fallback 时不报错", fallback.report());
        check(effective(fallback, btn, -1, "border-radius") == "6.000", "缺失变量用 fallback");

        const StyleSheet missing = StyleSheet::parse(
            "button { background-color: var(--nope); }");
        check(has_error(missing, "没有定义"), "缺失变量且无 fallback → 报错（不静默）");
    }

    // ---- 5. 不该静默的东西必须报出来 ----
    {
        const auto errors = [](const char* css) { return StyleSheet::parse(css).error_count(); };
        check(errors("button { background-color: #12345; }") >= 1, "颜色长度不合法 → 报错");
        check(errors("button:hovr { color: #fff; }") >= 1, "不认识的伪类 → 报错");
        check(errors("button { color }") >= 1, "缺冒号 → 报错");
        check(errors("button .child { color: #fff; }") >= 1, "后代组合器 → 明确报不支持");
        check(errors("button > .child { color: #fff; }") >= 1, "子代组合器 → 明确报不支持");
        check(errors("button { color: #fff;") >= 1, "缺收尾大括号 → 报错");
        check(errors("@media screen { button { color: #fff; } }") >= 1, "@media → 明确报不支持");

        const StyleSheet warned = StyleSheet::parse("button { color: #fff; border-color: #000 }");
        check(warned.error_count() == 0 && warned.diagnostics().empty(),
              "最后一条声明不带分号 → 合法 CSS，不报错也不警告", warned.report());
        const StyleSheet mid = StyleSheet::parse("button { color: #fff border-color: #000; }");
        bool hinted_semicolon = false;
        for (const Diagnostic& d : mid.diagnostics()) {
            if (d.message.find("漏了 ';'") != std::string::npos) hinted_semicolon = true;
        }
        check(mid.error_count() >= 1 && hinted_semicolon,
              "中间漏分号 → 报错并**指向漏分号**（而非只说过滤颜不合法）", mid.report());
        const StyleSheet important = StyleSheet::parse("button { color: #fff !important; }");
        bool warned_important = false;
        for (const Diagnostic& d : important.diagnostics()) {
            if (d.message.find("!important") != std::string::npos) warned_important = true;
        }
        check(warned_important, "!important → 明确警告（本实现按特异性+顺序层叠）");

        const StyleSheet diag = StyleSheet::parse("button:hovr { color: #fff; }");
        check(!diag.report().empty() && diag.report().find(":hovr") != std::string::npos,
              "报错信息里带上面向人的细节", diag.report());
    }

    // ---- 6. 颜色写法与单位 ----
    {
        const StyleSheet sheet = StyleSheet::parse(R"(
            button {
                background-color: #abc;
                border-color: rgba(10, 20, 30, 128);
                color: rgb(255, 0, 0);
                border-width: 2px;
                transition: 0.4s;
                padding-x: 12;
            }
        )");
        check(sheet.error_count() == 0, "颜色/单位用例无错误", sheet.report());
        const StyleSheet::Match btn{"button", "", {}};
        check(effective(sheet, btn, -1, "background-color") == "#AABBCCFF", "#abc 展开为 #AABBCC");
        check(effective(sheet, btn, -1, "border-color") == "#0A141E80", "rgba() 带 alpha");
        check(effective(sheet, btn, -1, "color") == "#FF0000FF", "rgb()");
        check(effective(sheet, btn, -1, "border-width") == "2.000", "px");
        check(effective(sheet, btn, -1, "transition") == "400.000", "s → ms 换算");
        check(effective(sheet, btn, -1, "padding-x") == "12.000", "无单位数字");
    }

    // ---- 7. matched_states：样式层用它决定"这个元素要算哪几个状态" ----
    {
        const StyleSheet sheet = StyleSheet::parse(R"(
            button { color: #fff; }
            button:hover { color: #eee; }
            button:checked { color: #ddd; }
            button#x:disabled { color: #ccc; }
        )");
        const StyleSheet::Match plain{"button", "", {}};
        const std::vector<int32_t> states = sheet.matched_states(plain);
        check(states.size() == 3, "plain 命中 3 个状态槽（基态/hover/checked）",
              std::to_string(states.size()));
        const StyleSheet::Match with_id{"button", "x", {}};
        check(sheet.matched_states(with_id).size() == 4, "带 id 的元素多命中 :disabled 一条");
    }

    if (g_failures == 0) {
        std::printf("[css] 全部通过 ✔\n");
        return 0;
    }
    std::printf("[css] 失败 %d 项 ✘\n", g_failures);
    return 1;
}

} // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);   // 崩了也要看到"通过到哪一项"
    try {
        return run_checks();
    } catch (const std::exception& e) {
        std::printf("[css] 逃逸的异常: %s\n", e.what());
        return 2;
    } catch (...) {
        std::printf("[css] 逃逸的未知异常\n");
        return 3;
    }
}
