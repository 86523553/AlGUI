# krnln（vendor 进来的第三方头文件）

只 vendored 了两个 header-only 文件，**未做任何修改**：

| 文件 | 行数 | 来源 |
|---|---|---|
| `include/krnln/json.hpp` | 1066 | `D:\CODE\krnln\include\krnln\json.hpp` |
| `include/krnln/unlnum.hpp` | 755 | `D:\CODE\krnln\include\krnln\unlnum.hpp` |

来源哈希（拷贝当时）：

```
json.hpp    46552 字节
unlnum.hpp  28613 字节
```

## 为什么 vendor

AlGUI 的声明式层要解析 JSON，但**不想自己写一个 JSON 解析器**（那是典型的"重新发明"，
而且易语言生态里的数值有超长整数/超长小数的现实需求，自己写必然踩精度的坑）。
`krnln::json` 的值模型正好覆盖这些需求：

* `std::variant<null, bool, int64_t, uint64_t, double, krnln::unlnum, std::string, array, object>`
  —— 整数与小数分开保存，不会"读到就变 double"；
* `krnln::unlnum` 保留超长数字的**原始文本形式**，解析再输出不失真；
* 对象是 `unordered_map<string, json>`，路径访问 `select()/exists()/set_path()` 现成；
* 只依赖标准库（`unlnum.hpp` 也只用 `<vector>/<string>/<sstream>` 等），
  **没有引入任何第三方依赖**，符合 AlGUI "系统 SDK 之外零依赖"的取向。

## 授权与出处

代码作者即本项目委托方本人（`D:\CODE\krnln` 是自有代码库），已授权拷贝进本仓库。
因此这里**不附加额外许可证**；如果将来要对外发布 AlGUI，需要先给 krnln 定一个明确许可证，
届时本节与仓库根部的 LICENSE 一并补齐。

## 升级方式

直接从 `D:\CODE\krnln\include\krnln\` 覆盖同名文件即可，**不要在本目录里改代码**
（改了就再也没法干净升级）。确有必要的行为调整请写在 `src/decl/` 的适配层里：

* 缺键会抛 `json_exception`（`operator[]`、`select`），适配层统一用
  `is_object()` / `contains()` / `exists()` 先探再取，对外只给 `std::optional` 或无异常接口；
* `json()` 的解析错误也走异常，适配层在边界处捕获并转成错误字符串。

编译期处理：include 目录用 `SYSTEM` 引入（`target_include_directories(... SYSTEM ...)`），
这样 `/W4`、`-Wall -Wextra` 不会被第三方头里的告警污染。
