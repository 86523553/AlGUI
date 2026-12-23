#pragma once

#include "abi_size.h"
#include <algui/algui_extras.h>

#include <cstddef>

namespace algui::extras {

// Missing required fields detach the external model just like a null argument.
inline alg_item_model copy_item_model(const alg_item_model* source) {
    static_assert(offsetof(alg_item_model, cell_choices) + sizeof(alg_item_model::cell_choices)
                  == sizeof(alg_item_model), "Update item model prefixes when adding fields");
    alg_item_model result{};
    if (!abi::read_prefix(source, result, {
        offsetof(alg_item_model, row_data), offsetof(alg_item_model, compare),
        offsetof(alg_item_model, cell_icon), offsetof(alg_item_model, is_checked),
        offsetof(alg_item_model, set_checked), offsetof(alg_item_model, child_count),
        offsetof(alg_item_model, child_at), offsetof(alg_item_model, insert_child),
        offsetof(alg_item_model, remove), offsetof(alg_item_model, cell_editable),
        offsetof(alg_item_model, cell_editor), offsetof(alg_item_model, cell_choices)
    })) return {};
    if (!result.row_count || !result.cell_text) return {};
    return result;
}

} // namespace algui::extras
