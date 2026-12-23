#pragma once

#include "edit_box_builtin.h"
#include "../shared/utf8.h"

#include <vector>

namespace {

std::vector<size_t> edit_offsets(std::string_view text) {
    std::vector<size_t> result{0};
    for (size_t i = 0; i < text.size();) {
        i = cluster_next(text, i);
        result.push_back(i);
    }
    return result;
}

// One position per grapheme boundary, including the origin and trailing spaces.
std::vector<float> edit_shape_line(alg_widget owner, std::string_view line) {
    const auto offsets = edit_offsets(line);
    std::vector<float> widths(offsets.size(), 0.0f);
    if (!line.empty() && !algui_edit_line_positions(owner, line, offsets.data(),
                                                    offsets.size(), widths.data())) {
        // The backend measures tab stops in the context of the entire prefix.
        const auto window = alg_widget_window(owner);
        for (size_t i = 1; i < offsets.size(); ++i) {
            const std::string prefix(line.substr(0, offsets[i]));
            widths[i] = alg_window_measure_text(window, owner, prefix.c_str(), 1.0e6f).w;
        }
    }
    return widths;
}

inline int32_t edit_caret_at_x(alg_widget owner, std::string_view line, float x) {
    if (x <= 0 || line.empty()) return 0;
    const auto positions = edit_shape_line(owner, line);
    size_t i = 0;
    while (i + 1 < positions.size() && x > (positions[i] + positions[i + 1]) * 0.5f) ++i;
    return static_cast<int32_t>(i);
}

} // namespace
