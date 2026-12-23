#pragma once

#include <algui/algui_reflect.h>

// The built-in catalog is available before an engine is created.
bool algui_builtin_event_signature(const char* name, const char* event, alg_event_signature& out);
