# Lexbor

AlGUI 使用 [Lexbor v3.0.1](https://github.com/lexbor/lexbor/tree/7e278c0188489bfce6b71ced0cc900cbb31e6244) 解析 CSS 规则与选择器。
本目录包含 `core`、`css` 及 Windows 和 POSIX 平台的内存分配实现。

启用 `ALGUI_BUILD_DECL` 时，CMake 以 `LEXBOR_STATIC` 编译这些源文件。
[样式表适配层](../../src/decl/stylesheet.cpp) 将解析结果转换为 AlGUI 样式。

上游代码采用 [Apache License 2.0](LICENSE)。
