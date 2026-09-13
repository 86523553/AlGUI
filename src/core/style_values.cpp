#include "core/style_values.h"

namespace alg {

namespace {

bool same_color(Color a, Color b) noexcept {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

} // namespace

StyleValues::Entry* StyleValues::find(std::string_view name, int32_t state) {
    for (Entry& entry : entries_) {
        if (entry.state == state && entry.name == name) return &entry;
    }
    return nullptr;
}

const StyleValues::Entry* StyleValues::find(std::string_view name, int32_t state) const {
    for (const Entry& entry : entries_) {
        if (entry.state == state && entry.name == name) return &entry;
    }
    return nullptr;
}

StyleValues::Entry& StyleValues::prepare(std::string_view name, Kind kind, int32_t state,
                                         bool& changed) {
    if (Entry* existing = find(name, state)) {
        // 同名但类型不同：视为重设（例如先是 number 后来又当 color 用）
        changed = existing->kind != kind;
        existing->kind = kind;
        return *existing;
    }
    entries_.push_back(Entry{});
    Entry& entry = entries_.back();
    entry.name.assign(name);
    entry.state = state;
    entry.kind = kind;
    changed = true;
    return entry;
}

bool StyleValues::set_number(std::string_view name, float value, int32_t state) {
    if (name.empty()) return false;
    bool changed = false;
    Entry& entry = prepare(name, Kind::Number, state, changed);
    if (!changed && entry.kind == Kind::Number && entry.number == value) return false;
    entry.number = value;
    ++revision_;
    return true;
}

bool StyleValues::set_color(std::string_view name, Color color, int32_t state) {
    if (name.empty()) return false;
    bool changed = false;
    Entry& entry = prepare(name, Kind::Color, state, changed);
    if (!changed && entry.kind == Kind::Color && same_color(entry.color, color)) return false;
    entry.color = color;
    ++revision_;
    return true;
}

bool StyleValues::set_string(std::string_view name, std::string_view value, int32_t state) {
    if (name.empty()) return false;
    bool changed = false;
    Entry& entry = prepare(name, Kind::String, state, changed);
    if (!changed && entry.kind == Kind::String && entry.text == value) return false;
    entry.text.assign(value);
    ++revision_;
    return true;
}

bool StyleValues::set_image(std::string_view name, Handle image, int32_t state) {
    if (name.empty()) return false;
    bool changed = false;
    Entry& entry = prepare(name, Kind::Image, state, changed);
    if (!changed && entry.kind == Kind::Image && entry.image == image) return false;
    entry.image = image;
    ++revision_;
    return true;
}

Handle StyleValues::image(std::string_view name, Handle fallback, int32_t state) const {
    if (const Entry* exact = find(name, state); exact != nullptr && exact->kind == Kind::Image) {
        return exact->image;
    }
    if (state != kAnyState) {
        if (const Entry* any = find(name, kAnyState); any != nullptr && any->kind == Kind::Image) {
            return any->image;
        }
    }
    return fallback;
}

bool StyleValues::set_color_all(std::string_view name, Color color) {
    if (name.empty()) return false;

    // 先清掉按状态项（这一步才是"所有状态同色"的关键，否则状态项仍然优先）
    bool erased = false;
    for (size_t i = 0; i < entries_.size();) {
        const Entry& entry = entries_[i];
        if (entry.kind == Kind::Color && entry.name == name && entry.state != kAnyState) {
            entries_.erase(entries_.begin() + static_cast<std::ptrdiff_t>(i));
            erased = true;
            continue;
        }
        ++i;
    }
    const bool changed = set_color(name, color, kAnyState);   // 内部按需 ++revision_
    if (erased) ++revision_;
    return changed || erased;
}

bool StyleValues::has(std::string_view name, int32_t state) const {
    // **精确**判断该状态有没有被设过，不做 ANY 回退。
    // 之前这里带了回退，于是"声明式层做差异比对"时永远得到"已设置"，
    // 原样重套样式的变化数永远是"全部属性"（自检抓到：期望 0，实得 7）。
    // 需要回退语义的地方用取值函数 + fallback，不要用 has 猜。
    return find(name, state) != nullptr;
}

float StyleValues::number(std::string_view name, float fallback, int32_t state) const {
    if (const Entry* exact = find(name, state); exact != nullptr && exact->kind == Kind::Number) {
        return exact->number;
    }
    if (state != kAnyState) {
        if (const Entry* any = find(name, kAnyState); any != nullptr && any->kind == Kind::Number) {
            return any->number;
        }
    }
    return fallback;
}

Color StyleValues::color(std::string_view name, Color fallback, int32_t state) const {
    if (const Entry* exact = find(name, state); exact != nullptr && exact->kind == Kind::Color) {
        return exact->color;
    }
    if (state != kAnyState) {
        if (const Entry* any = find(name, kAnyState); any != nullptr && any->kind == Kind::Color) {
            return any->color;
        }
    }
    return fallback;
}

std::string_view StyleValues::string(std::string_view name, std::string_view fallback,
                                     int32_t state) const {
    if (const Entry* exact = find(name, state); exact != nullptr && exact->kind == Kind::String) {
        return exact->text;
    }
    if (state != kAnyState) {
        if (const Entry* any = find(name, kAnyState); any != nullptr && any->kind == Kind::String) {
            return any->text;
        }
    }
    return fallback;
}

bool StyleValues::reset(std::string_view name) {
    bool erased = false;
    for (size_t i = 0; i < entries_.size();) {
        if (entries_[i].name == name) {
            entries_.erase(entries_.begin() + static_cast<std::ptrdiff_t>(i));
            erased = true;
            continue;
        }
        ++i;
    }
    if (erased) ++revision_;
    return erased;
}

bool StyleValues::clear() {
    if (entries_.empty()) return false;
    entries_.clear();
    ++revision_;
    return true;
}

} // namespace alg
