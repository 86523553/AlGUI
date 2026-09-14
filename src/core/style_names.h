// ============================================================================
//  样式属性名的唯一真源（内核侧）
//
//  为什么内核不直接 include 公共头的 ALG_STYLE_* 宏：
//  core/ 与 ABI 层是分开的（core 不认识 alg_widget，ABI 层负责翻译）。
//  但属性名两边必须一致，所以这里定一份，并在 ABI 层用 static_assert 把
//  公共宏与这里逐个钉住 —— 名字写错在编译期就报，而不是运行时静默查不到值。
// ============================================================================
#pragma once

#include <string_view>

namespace alg::style_names {

/// 对应 XCGUI 的 bkColor / ExDUIR 的 CRBKGNORMAL（状态维度由调用方给）
inline constexpr std::string_view kBackground    = "background-color";
inline constexpr std::string_view kTextColor     = "color";
inline constexpr std::string_view kBorderColor   = "border-color";
inline constexpr std::string_view kBorderRadius  = "border-radius";
inline constexpr std::string_view kBorderWidth   = "border-width";
inline constexpr std::string_view kPaddingX      = "padding-x";
inline constexpr std::string_view kPaddingY      = "padding-y";
inline constexpr std::string_view kGradientStart = "gradient-start";
inline constexpr std::string_view kGradientEnd   = "gradient-end";
inline constexpr std::string_view kGradientAxis  = "gradient-axis";
inline constexpr std::string_view kPressOffsetX  = "press-offset-x";
inline constexpr std::string_view kPressOffsetY  = "press-offset-y";
inline constexpr std::string_view kFontSize      = "font-size";
// ---- 排版分级（v0.9 ②）：这四个属性让"大数字 / 等宽路径 / 图标字体"能被样式表表达 ----
inline constexpr std::string_view kFontFamily    = "font-family";
inline constexpr std::string_view kFontWeight    = "font-weight";
inline constexpr std::string_view kFontItalic    = "font-italic";
inline constexpr std::string_view kTextEllipsis  = "text-ellipsis";

} // namespace alg::style_names
