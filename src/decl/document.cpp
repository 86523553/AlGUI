#include "decl/document.h"

#include <krnln/json.hpp>

#include <cstdio>

namespace alg::decl {

Node* Node::find_by_id(std::string_view wanted) {
    if (id == wanted) return this;
    for (Node& child : children) {
        if (Node* hit = child.find_by_id(wanted)) return hit;
    }
    return nullptr;
}

void Node::visit(const std::function<void(Node&)>& fn) {
    fn(*this);
    for (Node& child : children) child.visit(fn);
}

size_t Node::count() const {
    size_t total = 1;
    for (const Node& child : children) total += child.count();
    return total;
}

namespace {

using krnln::json;

// krnln 的 operator[] 缺键会抛，所以一律"先探再取"（这一条写在 vendor README 里）
bool has_field(const json& obj, const char* key) {
    return obj.is_object() && obj.contains(key);
}

std::string string_field(const json& obj, const char* key, const std::string& fallback = {}) {
    if (!has_field(obj, key)) return fallback;
    const json& value = obj[key];
    return value.is_string() ? value.as_string() : fallback;
}

float number_field(const json& obj, const char* key, float fallback) {
    if (!has_field(obj, key)) return fallback;
    const json& value = obj[key];
    if (value.is_bool()) return value.as_bool() ? 1.0f : 0.0f;
    return value.is_number() ? static_cast<float>(value.as_double()) : fallback;
}

/// rect: [x, y, w, h] 或 { "x":…, "y":…, "w":…, "h":… }（两种都收，少一种写法就少一次"为什么没生效"）
alg_rect rect_field(const json& obj, alg_rect fallback) {
    if (!has_field(obj, "rect")) return fallback;
    const json& rect = obj["rect"];
    if (rect.is_array() && rect.as_array().size() == 4) {
        return alg_rect{static_cast<float>(rect[size_t{0}].as_double()),
                        static_cast<float>(rect[size_t{1}].as_double()),
                        static_cast<float>(rect[size_t{2}].as_double()),
                        static_cast<float>(rect[size_t{3}].as_double())};
    }
    if (rect.is_object()) {
        return alg_rect{number_field(rect, "x", 0.0f), number_field(rect, "y", 0.0f),
                        number_field(rect, "w", 0.0f), number_field(rect, "h", 0.0f)};
    }
    return fallback;
}

/// 内联样式：对象形式 {"background-color": "#fff"} 或字符串形式 "background-color: #fff;"
std::string inline_style_text(const json& obj, bool& had_unrepresentable) {
    had_unrepresentable = false;
    if (!has_field(obj, "style")) return {};
    const json& style = obj["style"];
    if (style.is_string()) return style.as_string();
    if (!style.is_object()) return {};
    std::string css;
    for (const auto& [key, value] : style.as_object()) {
        css += key;
        css += ": ";
        if (value.is_string()) {
            css += value.as_string();
        } else if (value.is_bool()) {
            css += value.as_bool() ? "1" : "0";
        } else if (value.is_number()) {
            char buf[40];
            std::snprintf(buf, sizeof(buf), "%.6g", value.as_double());
            css += buf;
        } else {
            had_unrepresentable = true;      // 数组/对象没法当 CSS 值 —— 报出去，别吞掉
            continue;
        }
        css += "; ";
    }
    return css;
}

/// 把 "a b" 形式的类名列表拆开
std::vector<std::string> class_list(const json& spec) {
    std::vector<std::string> classes;
    const char* keys[] = {"class", "classes"};
    for (const char* key : keys) {
        if (!has_field(spec, key)) continue;
        const json& value = spec[key];
        if (value.is_string()) {
            classes.push_back(value.as_string());
        } else if (value.is_array()) {
            for (const json& item : value.as_array()) {
                if (item.is_string()) classes.push_back(item.as_string());
            }
        }
    }
    return classes;
}

} // namespace

Document Document::build(alg_engine* engine, alg_widget* parent, std::string_view json_utf8) {
    Document doc;
    doc.engine_ = engine;
    if (engine == nullptr || parent == nullptr) {
        doc.diagnostics_.add(Diagnostic::Level::Error, 0, 0, "Document::build: engine 或 parent 为空");
        return doc;
    }

    // 素材表：doc.assets_ 与 resolver_ 一起建好，后面 apply 时用它解析 @名字
    doc.assets_ = std::make_unique<AssetTable>(engine);
    doc.resolver_.resolve = [assets = doc.assets_.get(), &diagnostics = doc.diagnostics_](const std::string& name) {
        return assets->get(name, diagnostics);
    };

    json root;
    try {
        root = json::parse_from(json_utf8);
    } catch (const krnln::json_exception& e) {
        doc.diagnostics_.add(Diagnostic::Level::Error, 0, 0,
                             std::string("JSON 解析失败: ") + e.what());
        return doc;
    }
    if (!root.is_object()) {
        doc.diagnostics_.add(Diagnostic::Level::Error, 0, 0, "文档根必须是对象");
        return doc;
    }

    // ---- 素材：{"名字": "路径"}，顺序无关（延迟解码，用到才读盘）----
    if (has_field(root, "assets")) {
        const json& assets = root["assets"];
        if (!assets.is_object()) {
            doc.diagnostics_.add(Diagnostic::Level::Warning, 0, 0, "assets 必须是对象");
        } else {
            for (const auto& [name, value] : assets.as_object()) {
                if (!value.is_string()) {
                    doc.diagnostics_.add(Diagnostic::Level::Warning, 0, 0,
                                         "素材 '" + name + "' 的值必须是路径字符串");
                    continue;
                }
                doc.assets_->define(name, value.as_string());
            }
        }
    }

    // ---- 样式：字符串或字符串数组，按顺序拼接（后面的覆盖前面的）----
    std::string css;
    if (has_field(root, "styles")) {
        const json& styles = root["styles"];
        if (styles.is_string()) {
            css = styles.as_string();
        } else if (styles.is_array()) {
            for (const json& piece : styles.as_array()) {
                if (piece.is_string()) {
                    css += piece.as_string();
                    css += "\n";
                }
            }
        } else {
            doc.diagnostics_.add(Diagnostic::Level::Warning, 0, 0,
                                 "styles 必须是字符串或字符串数组");
        }
    }
    doc.sheet_ = StyleSheet::parse(css);
    for (const Diagnostic& d : doc.sheet_.diagnostics()) {
        doc.diagnostics_.push_back(d);           // 样式表的诊断一并暴露（否则 CSS 报错会被吞掉）
    }

    // ---- 结构 ----
    if (!has_field(root, "window")) {
        doc.diagnostics_.add(Diagnostic::Level::Error, 0, 0, "缺少 window 段");
        return doc;
    }
    const json& window = root["window"];
    if (!window.is_object()) {
        doc.diagnostics_.add(Diagnostic::Level::Error, 0, 0, "window 必须是对象");
        return doc;
    }

    alg_widget* window_root = alg_window_root(reinterpret_cast<alg_window*>(parent));
    if (window_root == nullptr) window_root = parent;   // 也允许往容器里塞一棵子树

    std::function<bool(const json&, alg_widget*, const std::string&, Node&)> build_node =
        [&](const json& spec, alg_widget* parent_widget, const std::string& path,
            Node& out) -> bool {
        if (!spec.is_object()) {
            doc.diagnostics_.add(Diagnostic::Level::Error, 0, 0, path + ": 节点必须是对象");
            return false;
        }
        const std::string type = string_field(spec, "type", "container");
        const alg_rect rect = rect_field(spec, alg_rect{0, 0, 0, 0});

        alg_widget* widget = nullptr;
        if (type == "button")         widget = alg_button_create(parent_widget, &rect, "");
        else if (type == "label")     widget = alg_label_create(parent_widget, &rect, "");
        else if (type == "container") widget = alg_container_create(parent_widget, &rect);
        else                          widget = alg_widget_create_ex(parent_widget, type.c_str(), &rect);

        if (widget == nullptr) {
            doc.diagnostics_.add(Diagnostic::Level::Error, 0, 0,
                                 path + ": 建控件失败（类型 '" + type + "' 未注册？先调 algui_extras_register）");
            return false;
        }

        out.widget = widget;
        out.type = type;
        out.json_path = path;
        out.id = string_field(spec, "id");
        out.classes = class_list(spec);

        alg_widget_set_text(widget, string_field(spec, "text").c_str());
        // 结构/行为属性（不在样式表里表达）：可见、使能、选中、字号
        if (has_field(spec, "visible")) alg_widget_set_visible(widget, number_field(spec, "visible", 1.0f) != 0.0f ? 1 : 0);
        if (has_field(spec, "enabled")) alg_widget_set_enabled(widget, number_field(spec, "enabled", 1.0f) != 0.0f ? 1 : 0);
        if (has_field(spec, "checked") && type == "button") {
            alg_button_set_checkable(widget, 1);
            alg_button_set_checked(widget, number_field(spec, "checked", 0.0f) != 0.0f ? 1 : 0);
        }
        if (has_field(spec, "font-size")) {
            alg_widget_set_font_size(widget, number_field(spec, "font-size", 15.0f));
        }

        // 内联样式先解析进节点（换肤时要重算，内联不该被样式表冲掉）
        bool had_unrepresentable = false;
        const std::string inline_css = inline_style_text(spec, had_unrepresentable);
        if (had_unrepresentable) {
            doc.diagnostics_.add(Diagnostic::Level::Warning, 0, 0,
                                 path + ".style: 有值既不是字符串也不是数字，已跳过");
        }
        if (!inline_css.empty()) {
            const StyleSheet inline_sheet = StyleSheet::parse("* { " + inline_css + " }");
            for (const Diagnostic& d : inline_sheet.diagnostics()) doc.diagnostics_.push_back(d);
            if (!inline_sheet.rules().empty()) {
                out.inline_declarations = inline_sheet.rules()[0].declarations;
            }
        }

        // 一次算完再写：样式表按特异性层叠 + 内联覆盖（内联优先级最高，对所有状态都赢）
        const StyleSheet::Match element = out.match();
        const ApplyReport sheet_report =
            apply_style(widget, doc.sheet_, element, &out.inline_declarations, &doc.resolver_);
        if (sheet_report.unknown_properties > 0) {
            doc.diagnostics_.add(Diagnostic::Level::Warning, 0, 0,
                                 path + ": 有 " + std::to_string(sheet_report.unknown_properties) +
                                     " 个属性名不在已知表里（拼错了？或是控件自定义属性）");
        }

        if (has_field(spec, "children")) {
            const json& children = spec["children"];
            if (!children.is_array()) {
                doc.diagnostics_.add(Diagnostic::Level::Error, 0, 0, path + ".children 必须是数组");
            } else {
                size_t index = 0;
                for (const json& child : children.as_array()) {
                    Node node;
                    if (build_node(child, widget,
                                   path + ".children[" + std::to_string(index) + "]", node)) {
                        out.children.push_back(std::move(node));
                    }
                    ++index;
                }
            }
        }
        return true;
    };

    doc.root_.widget = window_root;
    doc.root_.type = "window";
    doc.root_.id = string_field(window, "id");
    doc.root_.classes = class_list(window);
    doc.root_.json_path = "window";

    const StyleSheet::Match window_element = doc.root_.match();
    apply_style(window_root, doc.sheet_, window_element, nullptr, &doc.resolver_);

    if (has_field(window, "children")) {
        const json& children = window["children"];
        if (!children.is_array()) {
            doc.diagnostics_.add(Diagnostic::Level::Error, 0, 0, "window.children 必须是数组");
            return doc;
        }
        size_t index = 0;
        for (const json& child : children.as_array()) {
            Node node;
            if (build_node(child, window_root,
                           "window.children[" + std::to_string(index) + "]", node)) {
                doc.root_.children.push_back(std::move(node));
            }
            ++index;
        }
    }
    return doc;
}

int Document::reapply_styles(const StyleSheet& sheet) {
    sheet_ = sheet;
    int changed = 0;
    root_.visit([&](Node& node) {
        if (node.widget == nullptr) return;
        // 内联声明一起参与计算（不是"再写一遍"），所以重套样式是幂等的
        changed += apply_style(node.widget, sheet_, node.match(), &node.inline_declarations,
                               &resolver_).changed_properties;
    });
    return changed;
}

} // namespace alg::decl
