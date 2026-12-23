#pragma once

#include <algui/algui.h>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

// Lazy allocation for declarative instances. The corresponding control
// releases its projection (including the borrowed slot) on ALG_WE_DESTROY.
namespace algui::extras {
struct MenuBarReflection {
    std::string spec;
    std::vector<alg_widget> menus;
    std::unordered_map<alg_widget, int32_t> id_base;
    int32_t last_id = -1;
    std::string last_text;
    void* event_slot = nullptr;
};
struct BarReflection {
    std::string spec;
    std::unordered_map<int32_t, std::string> cmd_text;
    int32_t last_cmd = 0;
    std::string last_text;
    int32_t last_panel = -1;
    void* event_slot = nullptr;
};
MenuBarReflection* menu_bar_reflection(alg_widget w);
BarReflection* bar_reflection(alg_widget w);
}
