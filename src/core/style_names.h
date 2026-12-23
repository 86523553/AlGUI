// 内核样式名。公共头不参与内核编译，ABI 层负责检查字符串一致性。
#pragma once

#include <string_view>

namespace alg::style_names {

/// 背景色按控件状态查找。
inline constexpr std::string_view kBackground    = "background-color";
inline constexpr std::string_view kTextColor     = "color";
inline constexpr std::string_view kBorderColor   = "border-color";
inline constexpr std::string_view kBorderRadius  = "border-radius";
inline constexpr std::string_view kBorderWidth   = "border-width";
inline constexpr std::string_view kPaddingX      = "padding-x";
inline constexpr std::string_view kPaddingY      = "padding-y";
inline constexpr std::string_view kGradientStart  = "gradient-start";
inline constexpr std::string_view kGradientEnd    = "gradient-end";
inline constexpr std::string_view kGradientAxis   = "gradient-axis";
inline constexpr std::string_view kBorderGradient = "border-gradient";
inline constexpr std::string_view kBorderGlow     = "border-glow";
inline constexpr std::string_view kBorderSpin     = "border-spin";
inline constexpr std::string_view kPressOffsetX   = "press-offset-x";
inline constexpr std::string_view kPressDuration = "press-duration";
inline constexpr std::string_view kPressOffsetY  = "press-offset-y";
inline constexpr std::string_view kFontSize      = "font-size";
inline constexpr std::string_view kBackgroundImage = "background-image";
inline constexpr std::string_view kBgAnimFrames    = "bg-anim-frames";
inline constexpr std::string_view kBgAnimFps       = "bg-anim-fps";
inline constexpr std::string_view kBgAnimMode      = "bg-anim-mode";
// 字体与排版
inline constexpr std::string_view kFontFamily    = "font-family";
inline constexpr std::string_view kFontWeight    = "font-weight";
inline constexpr std::string_view kFontItalic    = "font-italic";
inline constexpr std::string_view kTextEllipsis  = "text-ellipsis";

} // namespace alg::style_names
