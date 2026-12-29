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
// Long lines are shaped in bounded chunks so a giant single-line import never
// hands a multi-megabyte string to one backend layout call; if the backend
// fails we fall back to linear approximation instead of O(n^2) prefix shaping.
std::vector<float> edit_shape_line(alg_widget owner, std::string_view line) {
    if (line.empty()) return {0.0f};
    constexpr int32_t kChunkClusters = 16384;
    std::vector<float> widths;
    widths.push_back(0.0f);
    float base = 0.0f;
    size_t pos = 0;
    while (pos < line.size()) {
        size_t end = pos;
        for (int32_t n = 0; end < line.size() && n < kChunkClusters; ++n) {
            end = cluster_next(line, end);
        }
        const std::string_view chunk = line.substr(pos, end - pos);
        const auto offsets = edit_offsets(chunk);
        std::vector<float> cw(offsets.size(), 0.0f);
        if (!algui_edit_line_positions(owner, chunk, offsets.data(), offsets.size(), cw.data())) {
            const alg_window window = alg_widget_window(owner);
            float base_w = 8.0f;
            if (window) {
                const float w = alg_window_measure_text(window, owner, "0", 1.0e6f).w;
                if (w > 0.5f) base_w = w;
            }
            const float tab_w = base_w * 4.0f;
            for (size_t i = 1; i < offsets.size(); ++i) {
                const std::string_view piece =
                    chunk.substr(offsets[i - 1], offsets[i] - offsets[i - 1]);
                if (piece.size() == 1 && piece[0] == '\t') {
                    const int32_t stop = static_cast<int32_t>(cw[i - 1] / tab_w) + 1;
                    cw[i] = static_cast<float>(stop) * tab_w;
                    continue;
                }
                const unsigned char c0 = static_cast<unsigned char>(chunk[offsets[i - 1]]);
                const float adv = (c0 < 0x80u) ? base_w : base_w * 2.0f;
                cw[i] = cw[i - 1] + adv;
            }
        }
        for (size_t i = 1; i < cw.size(); ++i) widths.push_back(base + cw[i]);
        base += cw.back();
        pos = end;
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
