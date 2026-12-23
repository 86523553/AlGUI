#pragma once

#include "backend/transfer.h"
#include <windows.h>
#include <shellapi.h>

namespace alg {

bool win_clipboard_set(HWND window, const ClipboardData& formats);
bool win_clipboard_get(const std::string& mime, std::string& result);
std::vector<std::string> win_drop_files(HDROP drop);

}  // namespace alg
