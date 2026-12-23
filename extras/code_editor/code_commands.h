#pragma once

#include "source_document.h"

#include <optional>
#include <span>

namespace algui::code_editor {

struct CellAddress {
    int row;
    int col;
    bool operator==(const CellAddress&) const = default;
};

// Traverse visible rows only. Skip read-only cells without wrapping at document ends.
inline std::optional<CellAddress> tab_destination(const SourceDocument& doc, std::span<const int> visible,
                                                  int slot, int current_col, bool backward) {
    const int step = backward ? -1 : 1;
    int col = current_col + step;
    while (slot >= 0 && slot < static_cast<int>(visible.size())) {
        const int row = visible[static_cast<size_t>(slot)];
        const auto& cells = doc.rows[static_cast<size_t>(row)];
        while (col >= 0 && col < static_cast<int>(cells.size())) {
            if (cells[static_cast<size_t>(col)].editable) return CellAddress{row, col};
            col += step;
        }
        slot += step;
        if (slot < 0 || slot >= static_cast<int>(visible.size())) break;
        const int next = visible[static_cast<size_t>(slot)];
        col = backward ? static_cast<int>(doc.rows[static_cast<size_t>(next)].size()) - 1 : 0;
    }
    return std::nullopt;
}

// Source snapshots belong to the document. Inline editors maintain their own history.
struct DocumentHistory {
    std::vector<std::string> undo, redo;

    void set_budget(int32_t kb) {
        if (kb == budget_kb) return;
        budget_kb = kb;
        trim(undo);
        trim(redo);
    }

    void record(const std::string& snapshot) {
        if (!undo.empty() && undo.back() == snapshot) return;
        undo.push_back(snapshot);
        trim(undo);
        redo.clear();
    }

    void trim(std::vector<std::string>& stack) const {
        // Keep the newest snapshot even when it alone exceeds the byte budget.
        constexpr size_t max_count = 2048;
        size_t start = stack.size() > max_count ? stack.size() - max_count : 0;
        if (budget_kb > 0 && !stack.empty()) {
            const size_t budget = static_cast<size_t>(budget_kb) * 1024u;
            size_t bytes = stack.back().size();
            size_t i = stack.size() - 1;
            while (i > start && bytes <= budget && stack[i - 1].size() <= budget - bytes) {
                bytes += stack[--i].size();
            }
            start = i;
        }
        if (start) stack.erase(stack.begin(), stack.begin() + static_cast<ptrdiff_t>(start));
    }

private:
    int32_t budget_kb = 4096;
};

} // namespace algui::code_editor
