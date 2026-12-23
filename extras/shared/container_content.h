#pragma once

#include <algui/algui.h>

using AlgDescendantHandler = void (*)(alg_widget host, alg_widget target, bool focused);
void algui_observe_descendants(alg_widget frame, AlgDescendantHandler handler);
void algui_mdi_raise_child(alg_widget widget);
bool algui_reparent_content(alg_widget widget, alg_widget new_parent);
alg_widget algui_restore_content_focus(alg_widget content, alg_widget preferred);
void algui_observe_back(alg_widget host, void (*handler)(alg_widget));
alg_widget algui_add_layer(alg_widget host);
void algui_present_layer(alg_widget layer, float dx, float opacity);

// Widget bounds are stored in window coordinates. Move compound content including
// descendants that use fixed coordinates rather than a row/column layout.
inline void algui_translate_children(alg_widget host, float dx, float dy) {
    if (dx == 0 && dy == 0) return;
    for (int i = 0, count = alg_widget_child_count(host); i < count; ++i) {
        auto widget = alg_widget_child_at(host, i);
        auto rect = alg_widget_get_bounds(widget);
        rect.x += dx;
        rect.y += dy;
        alg_widget_set_bounds(widget, &rect);
        algui_translate_children(widget, dx, dy);
    }
}
