# yyjson

AlGUI 使用 [yyjson 0.10.0](https://github.com/ibireme/yyjson/tree/0.10.0) 读取声明式界面文档。
启用 `ALGUI_BUILD_DECL` 时，CMake 编译 `src/yyjson.c`。
[JSON 适配层](../../src/decl/json_value.cpp) 检查嵌套深度并报告错误位置。

上游代码采用 [MIT 许可证](LICENSE)。

## 上游文件 SHA-256

```
adce02aef5dfd868f7c0b632bd23bc0e79fa710b70d93bfe334c2bd15b21a41d  src/yyjson.h
98489c068ab65298320710e5be4c1090af1b5676e41301a3525b2e732641aace  src/yyjson.c
45e384d32c73cba3a64d6e6c25d47cd738cd8a55c30629e3201046eda62947  LICENSE
```
