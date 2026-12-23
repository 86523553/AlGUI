#include <algui/algui_decl.h>

#include "decl/document.h"
#include "decl/stylesheet.h"

#include <memory>
#include <string>
#include <vector>

struct alg_decl_doc {
    struct CommandSlot {
        alg_widget         widget =  0;
        std::string         command;
        std::string         id;
        alg_decl_command_fn fn = nullptr;
        void*               user = nullptr;
    };

    alg::decl::Document                        doc;
    std::string                                diagnostics_cache;
    int32_t                                    last_error_count = 0;
    int32_t                                    last_warning_count = 0;
    std::vector<std::unique_ptr<CommandSlot>>  command_slots;

    void sync_diagnostics(const alg::decl::Diagnostics& diags) {
        diagnostics_cache = diags.report();
        last_error_count = static_cast<int32_t>(diags.error_count());
        last_warning_count = static_cast<int32_t>(diags.warning_count());
    }

    void clear_command_bindings() {
        for (const auto& slot : command_slots) {
            if (slot && slot->widget != 0) {
                alg_widget_on_click(slot->widget, nullptr, nullptr);
            }
        }
        command_slots.clear();
    }

    ~alg_decl_doc() { clear_command_bindings(); }
};

namespace {

void ALG_CALL decl_command_click_thunk(alg_widget widget, void* user) {
    auto* slot = static_cast<alg_decl_doc::CommandSlot*>(user);
    if (slot != nullptr && slot->fn != nullptr) {
        slot->fn(widget, slot->command.c_str(), slot->id.c_str(), slot->user);
    }
}

} // namespace

extern "C" {

alg_decl_doc* ALG_CALL alg_decl_build(alg_engine engine, alg_widget parent,
                                      const char* json_utf8) {
    if (engine == 0 || parent == 0 || json_utf8 == 0) return 0;
    try {
        auto holder = std::make_unique<alg_decl_doc>();
        holder->doc = alg::decl::Document::build(engine, parent, json_utf8);
        holder->sync_diagnostics(holder->doc.diagnostics());
        return holder.release();
    } catch (...) {
        return nullptr;
    }
}

void ALG_CALL alg_decl_destroy(alg_decl_doc* doc) {
    delete doc;
}

int32_t ALG_CALL alg_decl_ok(const alg_decl_doc* doc) {
    if (doc == nullptr) return 0;
    return doc->last_error_count == 0 ? 1 : 0;
}

int32_t ALG_CALL alg_decl_error_count(const alg_decl_doc* doc) {
    return doc == nullptr ? 0 : doc->last_error_count;
}

int32_t ALG_CALL alg_decl_warning_count(const alg_decl_doc* doc) {
    return doc == nullptr ? 0 : doc->last_warning_count;
}

const char* ALG_CALL alg_decl_diagnostics(const alg_decl_doc* doc) {
    return doc == nullptr ? "" : doc->diagnostics_cache.c_str();
}

alg_widget ALG_CALL alg_decl_root(const alg_decl_doc* doc) {
    return doc == 0 ? 0 : doc->doc.root().widget;
}

alg_widget ALG_CALL alg_decl_find(const alg_decl_doc* doc, const char* id_utf8) {
    if (doc == 0 || id_utf8 == 0 || id_utf8[0] == '\0') return 0;
    auto* mutable_doc = const_cast<alg_decl_doc*>(doc);
    alg::decl::Node* node = mutable_doc->doc.root().find_by_id(id_utf8);
    return node != 0 ? node->widget : 0;
}

const char* ALG_CALL alg_decl_type(const alg_decl_doc* doc, const char* id_utf8) {
    if (doc == nullptr || id_utf8 == nullptr || id_utf8[0] == '\0') return nullptr;
    auto* mutable_doc = const_cast<alg_decl_doc*>(doc);
    alg::decl::Node* node = mutable_doc->doc.root().find_by_id(id_utf8);
    if (node == nullptr || node->type.empty()) return nullptr;
    return node->type.c_str();
}

const char* ALG_CALL alg_decl_command(const alg_decl_doc* doc, const char* id_utf8) {
    if (doc == nullptr || id_utf8 == nullptr || id_utf8[0] == '\0') return nullptr;
    auto* mutable_doc = const_cast<alg_decl_doc*>(doc);
    alg::decl::Node* node = mutable_doc->doc.root().find_by_id(id_utf8);
    if (node == nullptr || node->command.empty()) return nullptr;
    return node->command.c_str();
}

int32_t ALG_CALL alg_decl_node_count(const alg_decl_doc* doc) {
    return doc == nullptr ? 0 : static_cast<int32_t>(doc->doc.root().count());
}

int32_t ALG_CALL alg_decl_reapply_css(alg_decl_doc* doc, const char* css_utf8) {
    if (doc == nullptr || css_utf8 == nullptr) return -1;
    try {
        const alg::decl::StyleSheet sheet = alg::decl::StyleSheet::parse(css_utf8);
        if (sheet.error_count() > 0) {
            doc->sync_diagnostics(sheet.diagnostics());
            return -1;
        }
        const int changed = doc->doc.reapply_styles(sheet);
        doc->sync_diagnostics(sheet.diagnostics());
        return static_cast<int32_t>(changed);
    } catch (...) {
        return -1;
    }
}

int32_t ALG_CALL alg_decl_bind_commands(alg_decl_doc* doc, alg_decl_command_fn fn, void* user) {
    if (doc == nullptr) return 0;
    try {
        doc->clear_command_bindings();
        if (fn == nullptr) return 0;
        int32_t bound = 0;
        doc->doc.root().visit([&](alg::decl::Node& node) {
            if (node.widget == 0 || node.command.empty()) return;
            auto slot = std::make_unique<alg_decl_doc::CommandSlot>();
            slot->widget = node.widget;
            slot->command = node.command;
            slot->id = node.id;
            slot->fn = fn;
            slot->user = user;
            alg_widget_on_click(node.widget, &decl_command_click_thunk, slot.get());
            doc->command_slots.push_back(std::move(slot));
            ++bound;
        });
        return bound;
    } catch (...) {
        return 0;
    }
}

} // extern "C"
