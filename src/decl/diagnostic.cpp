#include "decl/diagnostic.h"

#include <cstdio>

namespace alg::decl {

size_t Diagnostics::error_count() const noexcept {
    size_t count = 0;
    for (const Diagnostic& d : items_) {
        if (d.level == Diagnostic::Level::Error) ++count;
    }
    return count;
}

size_t Diagnostics::warning_count() const noexcept {
    size_t count = 0;
    for (const Diagnostic& d : items_) {
        if (d.level == Diagnostic::Level::Warning) ++count;
    }
    return count;
}

bool Diagnostics::contains(std::string_view substring) const {
    for (const Diagnostic& d : items_) {
        if (d.message.find(substring) != std::string::npos) return true;
    }
    return false;
}

std::string Diagnostics::report() const {
    std::string out;
    for (const Diagnostic& d : items_) {
        char head[64];
        if (d.line > 0) {
            std::snprintf(head, sizeof(head), "%s %d:%d ",
                          d.level == Diagnostic::Level::Error ? "[错误]" : "[警告]",
                          d.line, d.column);
        } else {
            std::snprintf(head, sizeof(head), "%s ",
                          d.level == Diagnostic::Level::Error ? "[错误]" : "[警告]");
        }
        out += head;
        out += d.message;
        out += "\n";
    }
    return out;
}

} // namespace alg::decl
