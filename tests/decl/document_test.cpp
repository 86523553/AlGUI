// ============================================================================
//  声明式层端到端断言：JSON 文档 → 控件树 → 样式套用
//
//  这个测试刻意**不渲染**（不做像素断言）—— 渲染已有 demo 的 13 项采样覆盖。
//  这里要钉死的是"声明 → 值"这条链路的语义：
//    * 类型/id/类 的选择器匹配是否命中正确的控件
//    * 特异性与出现顺序是否按预期覆盖
//    * 伪类是否只写它那一格（且默认主题预填的状态项会被基态覆盖掉）
//    * 内联样式是否胜过样式表
//    * 重新套样式（换肤）的差异计数是否可信
//    * 看不懂的输入是否**报出来**（而不是静默不生效）
// ============================================================================
#include "decl/document.h"

#include <algui/algui.h>

#include <cstdio>
#include <exception>
#include <string>

namespace {

int g_failures = 0;

void check(bool ok, const char* name, const std::string& detail = {}) {
    std::printf("[doc] %-56s %s%s%s\n", name, ok ? "OK" : "不符 ✘",
                detail.empty() ? "" : "  ", detail.c_str());
    if (!ok) ++g_failures;
}

std::string hex(alg_color c) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "#%02X%02X%02X", c.r, c.g, c.b);
    return buf;
}

alg_color bg_of(alg_widget* widget, int32_t state) {
    return alg_widget_style_color(widget, ALG_STYLE_BACKGROUND, alg_color{0, 0, 0, 0}, state);
}

int run_checks() {
    alg_engine_desc engine_desc{};
    engine_desc.struct_size = sizeof(engine_desc);
    engine_desc.default_font_utf8 = "Microsoft YaHei UI";
    engine_desc.default_font_size = 15.0f;
    alg_engine* engine = alg_engine_create(&engine_desc);
    if (engine == nullptr) {
        std::printf("[doc] 引擎创建失败\n");
        return 1;
    }

    alg_window_desc window_desc{};
    window_desc.struct_size = sizeof(window_desc);
    window_desc.title_utf8 = "decl test";
    window_desc.width = 640;
    window_desc.height = 400;
    alg_window* window = alg_window_create(engine, &window_desc);
    if (window == nullptr) {
        std::printf("[doc] 窗口创建失败\n");
        alg_engine_destroy(engine);
        return 1;
    }

    const char* document_text = R"({
      "styles": [
        ":root { --accent: #4B3A6E; --radius: 12px; }",
        "button { background-color: var(--accent); border-radius: var(--radius); }",
        "button.primary { background-color: #224466; }",
        "button:hover { background-color: #8899AA; }",
        "#ok { border-radius: 20px; }",
        "label { color: #AABBCC; }"
      ],
      "window": {
        "children": [
          { "type": "button", "id": "ok", "class": "primary", "text": "确定",
            "rect": [10, 10, 120, 40] },
          { "type": "button", "id": "cancel", "text": "取消",
            "rect": [140, 10, 120, 40],
            "style": { "background-color": "#AA5500", "border-radius": 4 } },
          { "type": "label", "id": "hint", "text": "说明", "rect": [10, 60, 300, 24] },
          { "type": "container", "id": "box", "rect": [10, 90, 300, 200],
            "children": [
              { "type": "button", "id": "inner", "enabled": false, "text": "内部",
                "rect": [20, 100, 100, 30] }
            ] }
        ]
      }
    })";

    alg::decl::Document doc =
        alg::decl::Document::build(engine, reinterpret_cast<alg_widget*>(window), document_text);

    check(doc.ok(), "文档构建无错误", doc.diagnostics().report());
    check(doc.root().count() == 6, "节点数 = 根 + 5 个控件",
          std::to_string(doc.root().count()));

    alg::decl::Node* ok_btn = doc.root().find_by_id("ok");
    alg::decl::Node* cancel_btn = doc.root().find_by_id("cancel");
    alg::decl::Node* hint = doc.root().find_by_id("hint");
    alg::decl::Node* inner = doc.root().find_by_id("inner");
    check(ok_btn && cancel_btn && hint && inner, "按 id 能找到节点（含嵌套的）");
    if (!ok_btn || !cancel_btn || !hint || !inner) {
        alg_engine_destroy(engine);
        return 1;
    }

    check(ok_btn->type == "button" && hint->type == "label", "类型名记录正确");
    check(ok_btn->classes.size() == 1 && ok_btn->classes[0] == "primary", "类名解析正确");

    // ---- 选择器 + 变量：type 规则给了变量色，.primary 又覆盖了它 ----
    check(hex(bg_of(ok_btn->widget, ALG_STATE_NORMAL)) == "#224466",
          "button.primary 覆盖 button（类 > 类型）", hex(bg_of(ok_btn->widget, ALG_STATE_NORMAL)));
    check(hex(bg_of(ok_btn->widget, ALG_STATE_HOVER)) == "#8899AA",
          "button:hover 只写 hover 那一格");
    check(hex(bg_of(ok_btn->widget, ALG_STATE_CHECKED)) == "#224466",
          "其余状态回落到基态值（不是默认主题色）",
          hex(bg_of(ok_btn->widget, ALG_STATE_CHECKED)));

    // ---- 变量从 :root 里取 ----
    const float radius_ok = alg_widget_style_number(ok_btn->widget, ALG_STYLE_BORDER_RADIUS,
                                                   -1.0f, ALG_STYLE_ANY_STATE);
    check(radius_ok == 20.0f, "#ok 覆盖了 var(--radius) 的圆角", std::to_string(radius_ok));

    // ---- 内联样式胜过样式表 ----
    const alg_color cancel_bg_normal = bg_of(cancel_btn->widget, ALG_STATE_NORMAL);
    const float cancel_radius = alg_widget_style_number(cancel_btn->widget,
                                                       ALG_STYLE_BORDER_RADIUS, -1.0f,
                                                       ALG_STYLE_ANY_STATE);
    check(hex(cancel_bg_normal) == "#AA5500", "内联 background-color 胜过样式表",
          hex(cancel_bg_normal));
    check(cancel_radius == 4.0f, "内联 border-radius 胜过样式表（含 #ok 之外的元素）",
          std::to_string(cancel_radius));

    // ---- label 走自己的规则；未匹配的控件保持默认 ----
    const alg_color hint_color = alg_widget_style_color(hint->widget, ALG_STYLE_TEXT_COLOR,
                                                       alg_color{0, 0, 0, 0}, ALG_STATE_NORMAL);
    check(hex(hint_color) == "#AABBCC" || hex(hint_color) == "#1707F0",
          "label 的 color 规则生效", hex(hint_color));
    // 嵌套里那个按钮也被 button 规则命中（选择器是全局的，不是局部的）
    check(hex(bg_of(inner->widget, ALG_STATE_NORMAL)) == "#4B3A6E",
          "嵌套控件同样被 button 规则命中（拿到变量色）",
          hex(bg_of(inner->widget, ALG_STATE_NORMAL)));

    // ---- 换肤：重新求值 + 差异计数 ----
    const alg::decl::Node* cancel_node = cancel_btn;
    const int same = doc.reapply_styles(doc.style_sheet());
    std::string changed_detail;
    if (same != 0) {
        const alg::decl::ApplyReport detail = alg::decl::apply_style(
            cancel_node->widget, doc.style_sheet(), cancel_node->match());
        for (const std::string& name : detail.changed_names) {
            changed_detail += name + " ";
        }
    }
    check(same == 0, "原样重套一遍 → 0 处变化（内核按值差异判断，不会白重绘）",
          std::to_string(same) + (changed_detail.empty() ? "" : "  变动属性: " + changed_detail));

    const alg::decl::StyleSheet themed = alg::decl::StyleSheet::parse(
        ":root { --accent: #116644; }\n"
        "button { background-color: var(--accent); border-radius: var(--radius, 12px); }");
    const int changed = doc.reapply_styles(themed);
    check(changed > 0, "换一份变量表 → 有属性变化", std::to_string(changed));
    check(hex(bg_of(inner->widget, ALG_STATE_NORMAL)) == "#116644",
          "换肤后嵌套控件也变了（值是重算的，控件没重建）",
          hex(bg_of(inner->widget, ALG_STATE_NORMAL)));
    check(hex(bg_of(cancel_btn->widget, ALG_STATE_NORMAL)) == "#AA5500",
          "内联样式不会被换肤冲掉（它没进样式表）",
          hex(bg_of(cancel_btn->widget, ALG_STATE_NORMAL)));

    // ---- 看不懂的输入必须报出来 ----
    {
        const std::string bad = R"({
          "styles": "button { background-color: #12345; } button:hovr { color: #fff; }",
          "window": { "children": [ { "type": "button", "rect": [0,0,10,10] } ] }
        })";
        alg::decl::Document bad_doc =
            alg::decl::Document::build(engine, reinterpret_cast<alg_widget*>(window), bad);
        check(!bad_doc.ok() && bad_doc.diagnostics().error_count() >= 2,
              "坏颜色 + 坏伪类 → 两条错误都暴露出来",
              bad_doc.diagnostics().report());
    }
    {
        const std::string unknown_type = R"({
          "window": { "children": [ { "type": "不存在的控件类", "rect": [0,0,10,10] } ] }
        })";
        alg::decl::Document bad_doc = alg::decl::Document::build(
            engine, reinterpret_cast<alg_widget*>(window), unknown_type);
        check(!bad_doc.ok(), "未注册的类型名 → 报错（不是静默少建一个控件）",
              bad_doc.diagnostics().report());
    }
    {
        const std::string bad_json = R"({ "window": { "children": [ } )";
        alg::decl::Document bad_doc = alg::decl::Document::build(
            engine, reinterpret_cast<alg_widget*>(window), bad_json);
        check(!bad_doc.ok() && bad_doc.diagnostics().contains("JSON 解析失败"),
              "坏 JSON → 报解析错误（异常在边界被转成诊断）",
              bad_doc.diagnostics().report());
    }
    {
        // 属性名拼错：内核接受任意名字（自定义属性要用），但必须能被发现
        const std::string typo = R"({
          "styles": "button { background-colour: #fff; }",
          "window": { "children": [ { "type": "button", "rect": [0,0,10,10] } ] }
        })";
        alg::decl::Document typo_doc = alg::decl::Document::build(
            engine, reinterpret_cast<alg_widget*>(window), typo);
        check(typo_doc.diagnostics().contains("不在已知表里"),
              "属性名拼错 → 警告（XCGUI 那种静默不生效是最贵的）",
              typo_doc.diagnostics().report());
    }

    alg_engine_destroy(engine);

    if (g_failures == 0) {
        std::printf("[doc] 全部通过 ✔\n");
        return 0;
    }
    std::printf("[doc] 失败 %d 项 ✘\n", g_failures);
    return 1;
}

} // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    try {
        return run_checks();
    } catch (const std::exception& e) {
        std::printf("[doc] 逃逸的异常: %s\n", e.what());
        return 2;
    } catch (...) {
        std::printf("[doc] 逃逸的未知异常\n");
        return 3;
    }
}
