#pragma once

#include <algui/algui.h>

// Scrollbar construction belongs to a registered class, including its engine lifetime.
using AlguiScrollFactory = alg_widget (*)(alg_widget host, bool vertical);
int32_t algui_register_scroll_host(alg_engine engine, const alg_widget_class* cls,
                                  AlguiScrollFactory factory);
alg_widget algui_create_host_bar(alg_widget host, bool vertical);
bool algui_widget_class_registered(alg_engine engine, const char* name);

// Borrow the state only after checking the handle and the registered class.
void* algui_instance_data_of_class(alg_widget widget, const char* name);
void algui_list_keep_editor_focus(alg_widget list, bool keep);
void algui_scrollbar_invalidate_owner(alg_widget widget);

// Reacquire only attached state after a user callback. A deferred removal
// already ends the current interaction even though the data still exists.
void* algui_attached_instance_data(alg_widget widget);
