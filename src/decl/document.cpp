#include "decl/document.h"

#include "decl/json_value.h"    // JSON 后端只在这里与 document.cpp 出现（见 json_value.h 的说明）

#include <algui/algui_extras.h>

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

using json = JsonValue;

// operator[] 缺键时返回空值，读取前先检查类型。
bool has_field(const json& obj, const char* key) {
    return obj.is_object() && obj.contains(key);
}

std::string string_field(const json& obj, const char* key, const std::string& fallback = {}) {
    if (!has_field(obj, key)) return fallback;
    const json& value = obj[key];
    // 节点的生命周期可能长于源文档，因此需要复制 as_string() 返回的字符串视图。
    return value.is_string() ? std::string(value.as_string()) : fallback;
}

float number_field(const json& obj, const char* key, float fallback) {
    if (!has_field(obj, key)) return fallback;
    const json& value = obj[key];
    if (value.is_bool()) return value.as_bool() ? 1.0f : 0.0f;
    return value.is_number() ? static_cast<float>(value.as_double()) : fallback;
}

/// rect 支持 [x, y, w, h] 数组和包含 x、y、w、h 字段的对象。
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
    if (style.is_string()) return std::string(style.as_string());   // 要所有权（见 string_field 的注释）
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
void append_split_classes(std::string_view text, std::vector<std::string>& out) {
    size_t i = 0;
    while (i < text.size()) {
        while (i < text.size() && (text[i] == ' ' || text[i] == '\t' || text[i] == '\r' || text[i] == '\n')) {
            ++i;
        }
        const size_t start = i;
        while (i < text.size() && text[i] != ' ' && text[i] != '\t' && text[i] != '\r' && text[i] != '\n') {
            ++i;
        }
        if (i > start) out.emplace_back(text.substr(start, i - start));
    }
}

std::vector<std::string> class_list(const json& spec) {
    std::vector<std::string> classes;
    const char* keys[] = {"class", "classes"};
    for (const char* key : keys) {
        if (!has_field(spec, key)) continue;
        const json& value = spec[key];
        if (value.is_string()) {
            append_split_classes(value.as_string(), classes);
        } else if (value.is_array()) {
            for (const json& item : value.as_array()) {
                if (item.is_string()) append_split_classes(item.as_string(), classes);
            }
        }
    }
    return classes;
}

} // namespace

ImageResolver Document::make_resolver() {
    ImageResolver r;
    if (assets_ != nullptr) {
        r.resolve = [this](const std::string& name) {
            return assets_->get(name, diagnostics_);
        };
    }
    return r;
}

Document Document::build(alg_engine engine, alg_widget parent, std::string_view json_utf8) {
    Document doc;
    doc.engine_ = engine;
    if (engine == 0 || parent == 0) {
        doc.diagnostics_.add(Diagnostic::Level::Error, 0, 0, "Document::build: engine 或 parent 为空");
        return doc;
    }

    // 素材表：按需由 make_resolver() 临时绑定 this，避免 Document 移动后悬空引用
    doc.assets_ = std::make_unique<AssetTable>(engine);
    ImageResolver resolver = doc.make_resolver();

    // JSON 后端：解析失败不抛异常（错误码 + 字节位置已经翻成诊断文案）
    JsonDocument jdoc = JsonDocument::parse(json_utf8);
    if (!jdoc.ok()) {
        doc.diagnostics_.add(Diagnostic::Level::Error, 0, 0, jdoc.error().message);
        return doc;
    }
    json root = jdoc.root();
    if (!root.is_object()) {
        doc.diagnostics_.add(Diagnostic::Level::Error, 0, 0, "文档根必须是对象");
        return doc;
    }

    // 素材：{"名字": "路径"}，顺序无关（延迟解码，用到才读盘）
    if (has_field(root, "assets")) {
        const json& assets = root["assets"];
        if (!assets.is_object()) {
            doc.diagnostics_.add(Diagnostic::Level::Warning, 0, 0, "assets 必须是对象");
        } else {
            for (const auto& [name, value] : assets.as_object()) {
                if (!value.is_string()) {
                    // 键是 string_view（后端里的存活期与文档相同）→ 拼诊断时显式转 string
                    doc.diagnostics_.add(Diagnostic::Level::Warning, 0, 0,
                                         "素材 '" + std::string(name) + "' 的值必须是路径字符串");
                    continue;
                }
                doc.assets_->define(std::string(name), std::string(value.as_string()));
            }
        }
    }

    // 样式：字符串或字符串数组，按顺序拼接（后面的覆盖前面的）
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

    // 结构
    if (!has_field(root, "window")) {
        doc.diagnostics_.add(Diagnostic::Level::Error, 0, 0, "缺少 window 段");
        return doc;
    }
    const json& window = root["window"];
    if (!window.is_object()) {
        doc.diagnostics_.add(Diagnostic::Level::Error, 0, 0, "window 必须是对象");
        return doc;
    }

    alg_widget window_root = alg_window_root(static_cast<alg_window>(parent));
    if (window_root == 0) window_root = parent;   // 也允许往容器里塞一棵子树

    std::function<bool(const json&, alg_widget, const std::string&, Node&)> build_node =
        [&](const json& spec, alg_widget parent_widget, const std::string& path,
            Node& out) -> bool {
        if (!spec.is_object()) {
            doc.diagnostics_.add(Diagnostic::Level::Error, 0, 0, path + ": 节点必须是对象");
            return false;
        }
        const std::string type = string_field(spec, "type", "container");
        const alg_rect rect = rect_field(spec, alg_rect{0, 0, 0, 0});

        out.type = type;
        out.json_path = path;
        out.id = string_field(spec, "id");
        if (out.id.empty()) out.id = string_field(spec, "name");
        out.classes = class_list(spec);

        // 先解析内联样式（用于 container/box/div 按 CSS display: flex/grid/anchor 自动升级成布局容器）
        bool had_unrepresentable = false;
        const std::string inline_css = inline_style_text(spec, had_unrepresentable);
        if (had_unrepresentable) {
            doc.diagnostics_.add(Diagnostic::Level::Warning, 0, 0,
                                 path + ".style: 有值既不是字符串也不是数字，已跳过");
        }
        if (!inline_css.empty()) {
            out.inline_css = inline_css;
            const StyleSheet inline_sheet =
                StyleSheet::parse("* { " + inline_css + " }", &doc.sheet_.variables());
            for (const Diagnostic& d : inline_sheet.diagnostics()) doc.diagnostics_.push_back(d);
            if (!inline_sheet.rules().empty()) {
                out.inline_declarations = inline_sheet.rules()[0].declarations;
            }
        }

        const StyleSheet::Match element = out.match();

        // 若是普通容器（container / box / div），按 CSS display（flex/grid/anchor）自动选对应布局类，
        // 让标准 Web CSS 写法零改造就能直接驱动 AlGUI 原生布局。
        auto resolve_box_layout_class = [&]() -> const char* {
            std::string display_val;
            std::string dir_str;
            float dir_num = -1.0f;
            auto scan = [&](const Declaration& d) {
                if (d.name == ALGUI_STYLE_DISPLAY && d.value.kind == Value::Kind::String) {
                    display_val = d.value.text;
                } else if (d.name == ALGUI_STYLE_FLEX_DIRECTION) {
                    if (d.value.kind == Value::Kind::String) { dir_str = d.value.text; dir_num = -1.0f; }
                    else if (d.value.kind == Value::Kind::Number) { dir_num = d.value.number; dir_str.clear(); }
                }
            };
            for (const Declaration* d : doc.sheet_.resolve(element, StyleSheet::kAnyStateSlot)) scan(*d);
            for (const Declaration& d : out.inline_declarations) scan(d);
            if (display_val == "flex") {
                const bool is_col = (dir_str == "column" || dir_str == "column-reverse" ||
                                     dir_num == 1.0f || dir_num == 3.0f);
                return is_col ? ALGUI_CLASS_COLUMN : ALGUI_CLASS_ROW;
            }
            if (display_val == "grid") return ALGUI_CLASS_GRID;
            if (display_val == "anchor" || display_val == "relative") return ALGUI_CLASS_ANCHOR;
            return nullptr;
        };

        auto layout_class_from_name = [](std::string_view mode) -> const char* {
            if (mode == "column") return ALGUI_CLASS_COLUMN;
            if (mode == "row") return ALGUI_CLASS_ROW;
            if (mode == "grid") return ALGUI_CLASS_GRID;
            if (mode == "anchor" || mode == "relative") return ALGUI_CLASS_ANCHOR;
            return nullptr;
        };

        alg_widget widget =  0;
        if (type == "button") {
            widget = alg_button_create(parent_widget, &rect, "");
        } else if (type == "label") {
            widget = alg_label_create(parent_widget, &rect, "");
        } else if (type == "container" || type == "box" || type == "div") {
            const char* explicit_cls = layout_class_from_name(string_field(spec, "layout"));
            const char* auto_cls = explicit_cls ? explicit_cls : resolve_box_layout_class();
            if (auto_cls) {
                widget = alg_widget_create_ex(parent_widget, auto_cls, &rect);
            }
            if (widget == 0) widget = alg_container_create(parent_widget, &rect);
        } else if (type == "native_host" || type == "algui.native_host") {
            widget = alg_native_host_create(parent_widget, &rect);
        } else {
            widget = alg_widget_create_ex(parent_widget, type.c_str(), &rect);
            // 与 CSS 短名规则对称：无命名空间前缀时自动补全 "algui."（row/column/grid/anchor/edit_box/tab…）
            if (widget == 0 && type.find('.') == std::string::npos) {
                const std::string qualified = "algui." + type;
                widget = alg_widget_create_ex(parent_widget, qualified.c_str(), &rect);
            }
            // 第三方自定义命名空间支持：按反射注册表把短名/中文名解析为真实 class_name_utf8（如 "gauge" -> "ext.gauge"）
            if (widget == 0) {
                alg_widget_class_meta meta{};
                if (alg_widget_meta_find(engine, type.c_str(), &meta) &&
                    meta.class_name_utf8 && *meta.class_name_utf8) {
                    widget = alg_widget_create_ex(parent_widget, meta.class_name_utf8, &rect);
                }
            }
        }

        if (widget == 0) {
            doc.diagnostics_.add(Diagnostic::Level::Error, 0, 0,
                                 path + ": 建控件失败（类型 '" + type + "' 未注册？先调 algui_extras_register）");
            return false;
        }

        out.widget = widget;
        if (has_field(spec, "command")) {
            out.command = string_field(spec, "command");
            if (out.command.empty()) {
                doc.diagnostics_.add(Diagnostic::Level::Error, 0, 0,
                                     path + ".command must be a non-empty string");
            }
        }

        // 统一经 AlGUI 控件反射接口写入结构/行为/专有属性（支持全部内置与第三方注册控件）
        // 分两轮：先写结构/范围/列表项（如 min/max/items/columns/categories/page-titles），
        // 再写依赖它们的 value / selected，确保 JSON 键序无关且夹取正确。
        auto is_structural_key = [](std::string_view k) {
            return k == "type" || k == "id" || k == "name" || k == "rect" || k == "style" ||
                   k == "class" || k == "classes" || k == "children" || k == "command" ||
                   k == "onClick" || k == "events" || k == "layout" || k == "pages" || k == "rows";
        };
        auto json_val_to_prop_str = [](const json& v, std::string& out_str) -> bool {
            if (v.is_string()) { out_str = std::string(v.as_string()); return true; }
            if (v.is_bool()) { out_str = v.as_bool() ? "1" : "0"; return true; }
            if (v.is_number()) {
                char buf[48];
                std::snprintf(buf, sizeof(buf), "%.10g", v.as_double());
                out_str = buf;
                return true;
            }
            if (v.is_array()) {
                out_str.clear();
                for (const json& elem : v.as_array()) {
                    if (!elem.is_string()) continue;
                    if (!out_str.empty()) out_str.push_back('|');
                    out_str.append(elem.as_string());
                }
                return true;
            }
            return false;
        };
        if (spec.is_object()) {
            for (int pass = 0; pass < 2; ++pass) {
                for (const auto& [k, v] : spec.as_object()) {
                    if (is_structural_key(k)) continue;
                    const bool deferred = (k == "value" || k == "selected" || k == "checked-rows");
                    if ((pass == 0) == deferred) continue;
                    std::string val_str;
                    if (!json_val_to_prop_str(v, val_str)) continue;
                    const std::string key_copy(k);
                    (void)alg_widget_set_prop(widget, key_copy.c_str(), val_str.c_str());
                }
            }
        }

        // 一次算完再写：样式表按特异性层叠 + 内联覆盖（内联优先级最高，对所有状态都赢）
        const ApplyReport sheet_report =
            apply_style(widget, doc.sheet_, element, &out.inline_declarations, &resolver,
                        &out.applied_properties);
        if (sheet_report.unknown_properties > 0) {
            doc.diagnostics_.add(Diagnostic::Level::Warning, 0, 0,
                                 path + ": 有 " + std::to_string(sheet_report.unknown_properties) +
                                     " 个属性名不在已知表里（拼错了？或是控件自定义属性）");
        }

        // 选择夹（algui.tab / tab）专属声明式页面数组：
        //   "pages": [ { "title": "main.cpp", "id": "page_main", "icon": "cpp",
        //                "disabled": false, "hidden": false, "modified": true,
        //                "selected": true, "children": [ ... ] } ]
        if ((type == ALGUI_CLASS_TAB || type == "tab") && has_field(spec, "pages")) {
            const json& pages = spec["pages"];
            if (!pages.is_array()) {
                doc.diagnostics_.add(Diagnostic::Level::Error, 0, 0, path + ".pages 必须是数组");
            } else {
                int32_t wanted_sel = -1;
                size_t p_index = 0;
                for (const json& pspec : pages.as_array()) {
                    const std::string ppath = path + ".pages[" + std::to_string(p_index) + "]";
                    if (!pspec.is_object()) {
                        doc.diagnostics_.add(Diagnostic::Level::Error, 0, 0, ppath + ": 页定义必须是对象");
                        ++p_index;
                        continue;
                    }
                    const std::string ptitle = string_field(pspec, "title", "");
                    alg_widget page_w = algui_tab_add_page(widget, ptitle.c_str());
                    if (page_w == 0) {
                        doc.diagnostics_.add(Diagnostic::Level::Error, 0, 0, ppath + ": algui_tab_add_page 失败");
                        ++p_index;
                        continue;
                    }
                    const int32_t idx = algui_tab_count(widget) - 1;
                    const std::string icon_name = string_field(pspec, "icon", "");
                    if (!icon_name.empty() && doc.assets_ != nullptr) {
                        alg_image icon = doc.assets_->get(icon_name, doc.diagnostics_);
                        if (icon != 0) algui_tab_set_page_icon(widget, idx, icon);
                    }
                    uint32_t pflags = 0u;
                    if (number_field(pspec, "disabled", 0.0f) != 0.0f) pflags |= ALGUI_TAB_ITEM_DISABLED;
                    if (number_field(pspec, "hidden", 0.0f) != 0.0f) pflags |= ALGUI_TAB_ITEM_HIDDEN;
                    if (number_field(pspec, "modified", 0.0f) != 0.0f) pflags |= ALGUI_TAB_ITEM_MODIFIED;
                    if (pflags != 0u) algui_tab_set_page_flags(widget, idx, pflags);
                    if (number_field(pspec, "selected", 0.0f) != 0.0f) wanted_sel = idx;

                    Node page_node;
                    page_node.widget = page_w;
                    page_node.type = ALGUI_CLASS_COLUMN;
                    page_node.json_path = ppath;
                    page_node.id = string_field(pspec, "id");
                    page_node.classes = class_list(pspec);
                    bool p_unrep = false;
                    const std::string p_inline_css = inline_style_text(pspec, p_unrep);
                    if (!p_inline_css.empty()) {
                        page_node.inline_css = p_inline_css;
                        const StyleSheet ps =
                            StyleSheet::parse("* { " + p_inline_css + " }", &doc.sheet_.variables());
                        for (const Diagnostic& d : ps.diagnostics()) doc.diagnostics_.push_back(d);
                        if (!ps.rules().empty()) page_node.inline_declarations = ps.rules()[0].declarations;
                    }
                    apply_style(page_w, doc.sheet_, page_node.match(),
                                &page_node.inline_declarations, &resolver,
                                &page_node.applied_properties);

                    if (has_field(pspec, "children")) {
                        const json& pchildren = pspec["children"];
                        if (!pchildren.is_array()) {
                            doc.diagnostics_.add(Diagnostic::Level::Error, 0, 0,
                                                 ppath + ".children 必须是数组");
                        } else {
                            size_t cidx = 0;
                            for (const json& child : pchildren.as_array()) {
                                Node cnode;
                                if (build_node(child, page_w,
                                               ppath + ".children[" + std::to_string(cidx) + "]",
                                               cnode)) {
                                    page_node.children.push_back(std::move(cnode));
                                }
                                ++cidx;
                            }
                        }
                    }
                    out.children.push_back(std::move(page_node));
                    ++p_index;
                }
                if (has_field(spec, "selected")) {
                    wanted_sel = static_cast<int32_t>(number_field(spec, "selected", -1.0f));
                }
                if (wanted_sel >= 0 && wanted_sel < algui_tab_count(widget)) {
                    algui_tab_set_selected(widget, wanted_sel);
                }
            }
        }

        // 属性框（algui.property_grid）专属声明式行数组：
        //   "rows": [ { "name": "文本颜色", "kind": "color", "color": "#000000",
        //               "value": "黑色", "options": ["无", "凹入式"], "indent": 0,
        //               "read_only": false, "disabled_sub": false, "group_line": false } ]
        if ((type == ALGUI_CLASS_PROPERTY_GRID || type == "property_grid") && has_field(spec, "rows")) {
            const json& rows = spec["rows"];
            if (!rows.is_array()) {
                doc.diagnostics_.add(Diagnostic::Level::Error, 0, 0, path + ".rows 必须是数组");
            } else {
                size_t r_index = 0;
                for (const json& rspec : rows.as_array()) {
                    const std::string rpath = path + ".rows[" + std::to_string(r_index) + "]";
                    if (!rspec.is_object()) {
                        doc.diagnostics_.add(Diagnostic::Level::Error, 0, 0, rpath + ": 属性行必须是对象");
                        ++r_index;
                        continue;
                    }
                    const std::string rname  = string_field(rspec, "name", "");
                    const std::string rval   = string_field(rspec, "value", "");
                    const std::string rdesc  = string_field(rspec, "description", "");
                    const std::string rkind  = string_field(rspec, "kind", "text");
                    std::string ropts;
                    if (has_field(rspec, "options")) {
                        const json& opts = rspec["options"];
                        if (opts.is_string()) {
                            ropts = std::string(opts.as_string());
                        } else if (opts.is_array()) {
                            for (const json& o : opts.as_array()) {
                                if (!o.is_string()) continue;
                                if (!ropts.empty()) ropts.push_back('\n');
                                ropts.append(o.as_string());
                            }
                        }
                    }
                    algui_prop_row_desc rd{};
                    rd.struct_size = sizeof(rd);
                    rd.name_utf8 = rname.c_str();
                    rd.value_utf8 = rval.c_str();
                    rd.options_utf8 = ropts.empty() ? nullptr : ropts.c_str();
                    rd.description_utf8 = rdesc.empty() ? nullptr : rdesc.c_str();
                    if (rkind == "int") rd.kind = ALGUI_PROP_INT;
                    else if (rkind == "bool") rd.kind = ALGUI_PROP_BOOL;
                    else if (rkind == "enum") rd.kind = ALGUI_PROP_ENUM;
                    else if (rkind == "color") rd.kind = ALGUI_PROP_COLOR;
                    else if (rkind == "ellipsis") rd.kind = ALGUI_PROP_ELLIPSIS;
                    else if (rkind == "text_ellipsis") rd.kind = ALGUI_PROP_TEXT_ELLIPSIS;
                    else if (rkind == "category") rd.kind = ALGUI_PROP_CATEGORY;
                    else rd.kind = ALGUI_PROP_TEXT;

                    uint32_t rflags = 0u;
                    if (number_field(rspec, "read_only", 0.0f) != 0.0f) rflags |= ALGUI_PROP_FLAG_READ_ONLY;
                    if (number_field(rspec, "disabled_sub", 0.0f) != 0.0f) rflags |= ALGUI_PROP_FLAG_DISABLED_SUB;
                    if (number_field(rspec, "group_line", 0.0f) != 0.0f) rflags |= ALGUI_PROP_FLAG_GROUP_LINE;
                    if (number_field(rspec, "transparent", 0.0f) != 0.0f) rflags |= ALGUI_PROP_FLAG_COLOR_TRANSPARENT;
                    if (number_field(rspec, "allow_default", 0.0f) != 0.0f) rflags |= ALGUI_PROP_FLAG_COLOR_ALLOW_DEFAULT;
                    if (number_field(rspec, "collapsed", 0.0f) != 0.0f) rflags |= ALGUI_PROP_FLAG_COLLAPSED;
                    rd.flags = rflags;
                    rd.indent = static_cast<int32_t>(number_field(rspec, "indent", 0.0f));

                    if (rd.kind == ALGUI_PROP_COLOR) {
                        const std::string cstr = string_field(rspec, "color", "");
                        if (cstr == "default") {
                            rd.color_argb = ALGUI_PROP_COLOR_DEFAULT;
                        } else if (cstr == "unset") {
                            rd.color_argb = ALGUI_PROP_COLOR_UNSET;
                        } else if (cstr.size() == 7 && cstr[0] == '#') {
                            rd.color_argb = static_cast<uint32_t>(std::strtoul(cstr.c_str() + 1, nullptr, 16)) & 0x00FFFFFFu;
                        }
                    }
                    (void)algui_prop_grid_add_row(widget, &rd);
                    ++r_index;
                }
                if (has_field(spec, "selected")) {
                    const int32_t sel = static_cast<int32_t>(number_field(spec, "selected", -1.0f));
                    algui_prop_grid_set_selected(widget, sel);
                }
            }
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
                        if (type == ALGUI_CLASS_SPLITTER || type == "splitter") {
                            algui_splitter_add(widget, node.widget);
                        }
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

    bool win_unrep = false;
    const std::string win_inline_css = inline_style_text(window, win_unrep);
    if (!win_inline_css.empty()) {
        doc.root_.inline_css = win_inline_css;
        const StyleSheet ws =
            StyleSheet::parse("* { " + win_inline_css + " }", &doc.sheet_.variables());
        for (const Diagnostic& d : ws.diagnostics()) doc.diagnostics_.push_back(d);
        if (!ws.rules().empty()) doc.root_.inline_declarations = ws.rules()[0].declarations;
    }

    const StyleSheet::Match window_element = doc.root_.match();
    apply_style(window_root, doc.sheet_, window_element, &doc.root_.inline_declarations, &resolver,
                &doc.root_.applied_properties);

    // 若 window 指定了 layout（column / row / grid / anchor）或 style.display（flex / grid / anchor），
    // 在窗口根内自动建一个撑满父容器的原生布局宿主，实现桌面缩放与手机横竖屏自动响应式排布。
    const char* win_layout_cls = nullptr;
    {
        const std::string wl = string_field(window, "layout");
        if (wl == "column") win_layout_cls = ALGUI_CLASS_COLUMN;
        else if (wl == "row") win_layout_cls = ALGUI_CLASS_ROW;
        else if (wl == "grid") win_layout_cls = ALGUI_CLASS_GRID;
        else if (wl == "anchor" || wl == "relative") win_layout_cls = ALGUI_CLASS_ANCHOR;
        if (!win_layout_cls) {
            std::string display_val;
            std::string dir_str;
            float dir_num = -1.0f;
            auto scan_win = [&](const Declaration& d) {
                if (d.name == ALGUI_STYLE_DISPLAY && d.value.kind == Value::Kind::String) {
                    display_val = d.value.text;
                } else if (d.name == ALGUI_STYLE_FLEX_DIRECTION) {
                    if (d.value.kind == Value::Kind::String) { dir_str = d.value.text; dir_num = -1.0f; }
                    else if (d.value.kind == Value::Kind::Number) { dir_num = d.value.number; dir_str.clear(); }
                }
            };
            for (const Declaration* d : doc.sheet_.resolve(window_element, StyleSheet::kAnyStateSlot)) scan_win(*d);
            for (const Declaration& d : doc.root_.inline_declarations) scan_win(d);
            if (display_val == "flex") {
                const bool is_col = (dir_str == "column" || dir_str == "column-reverse" ||
                                     dir_num == 1.0f || dir_num == 3.0f);
                win_layout_cls = is_col ? ALGUI_CLASS_COLUMN : ALGUI_CLASS_ROW;
            } else if (display_val == "grid") {
                win_layout_cls = ALGUI_CLASS_GRID;
            } else if (display_val == "anchor" || display_val == "relative") {
                win_layout_cls = ALGUI_CLASS_ANCHOR;
            }
        }
    }

    alg_widget children_parent = window_root;
    if (win_layout_cls != nullptr) {
        const alg_rect wb = alg_widget_get_bounds(window_root);
        const alg_widget layout_host = alg_widget_create_ex(window_root, win_layout_cls, &wb);
        if (layout_host != 0) {
            alg_widget_set_style_number(layout_host, ALGUI_STYLE_FILL_PARENT, 1.0f, ALG_STYLE_ANY_STATE);
            apply_style(layout_host, doc.sheet_, window_element, &doc.root_.inline_declarations, &resolver,
                        &doc.root_.applied_properties);
            doc.root_.widget = layout_host;
            children_parent = layout_host;
        }
    }

    if (has_field(window, "children")) {
        const json& children = window["children"];
        if (!children.is_array()) {
            doc.diagnostics_.add(Diagnostic::Level::Error, 0, 0, "window.children 必须是数组");
            return doc;
        }
        size_t index = 0;
        for (const json& child : children.as_array()) {
            Node node;
            if (build_node(child, children_parent,
                           "window.children[" + std::to_string(index) + "]", node)) {
                doc.root_.children.push_back(std::move(node));
            }
            ++index;
        }
    }
    // 声明式建完树并套完样式后，立刻自顶向下落定全树布局（无需调用方再手调 algui_layout_apply）
    if (window_root != 0) {
        algui_layout_apply(window_root);
    }
    return doc;
}

int Document::reapply_styles(const StyleSheet& sheet) {
    sheet_ = sheet;
    ImageResolver resolver = make_resolver();
    int changed = 0;
    root_.visit([&](Node& node) {
        if (node.widget == 0) return;
        if (!node.inline_css.empty()) {
            const StyleSheet is =
                StyleSheet::parse("* { " + node.inline_css + " }", &sheet_.variables());
            if (!is.rules().empty()) {
                node.inline_declarations = is.rules()[0].declarations;
            }
        }
        // 内联声明一起参与计算（不是"再写一遍"），所以重套样式是幂等的
        changed += apply_style(node.widget, sheet_, node.match(), &node.inline_declarations,
                               &resolver, &node.applied_properties).changed_properties;
    });
    if (root_.widget != 0) {
        algui_layout_apply(root_.widget);
    }
    return changed;
}

} // namespace alg::decl
