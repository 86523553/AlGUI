# krnln（vendor 进来的第三方头文件）

只 vendored 了两个 header-only 文件：

| 文件 | 行数 | 来源 |
|---|---|---|
| `include/krnln/json.hpp` | 1066 | `D:\CODE\krnln\include\krnln\json.hpp` |
| `include/krnln/unlnum.hpp` | 755 | `D:\CODE\krnln\include\krnln\unlnum.hpp` |

来源哈希（拷贝当时）：

```
json.hpp    46552 字节
unlnum.hpp  28613 字节
```

## 与上游的关系：一致（跨平台修复已合入 krnln 本体）

`json.hpp` 曾经只能在 MSVC 下编译，跑到 Linux 回归时暴露了两条结构性问题，
修复**已经写回 `D:\CODE\krnln`**（作者即本项目委托方，已授权），所以这里的文件与上游
**逐字节相同，本仓库不打任何补丁**：

1. **递归值模型**：`std::variant<…, object>` 里放 `std::unordered_map<std::string, json>`
   （`json` 在类定义内还是不完整类型）。
   * libstdc++ 会急切实例化 `std::pair<const std::string, json>` → `has incomplete type`；
   * 换成 `std::vector<std::pair<…>>` 也不行 —— MSVC 反过来要求 pair 元素完整。
   最终把容器放在 `std::unique_ptr<container>` 后面（unique_ptr 允许不完整类型），
   方法体移到 `json` 定义之后，**拷贝构造显式深拷贝**（JSON 的值语义不变）。
   顺带好处：对象的键序 = 插入序（原来 `unordered_map` 让 pretty 输出的键序看着随机，
   对"人读 + 进版本库"的声明式文件是硬伤）；空对象 `{}` 不再分配堆。
2. **`const type type()` 与 `enum class type` 撞名**：GCC 直接报
   `declaration of 'const krnln::type krnln::json::type()' changes meaning of 'type'`，
   MSVC 只是宽容。已改名 `kind()`（改名前确认过 krnln 与 ConsoleApplication1 全树都没调用 `.type()`）。
   这与 AlGUI 自己踩的 `alg_widget_state` 类型名撞函数名是**同一类问题**：
   一个作用域里类型名与函数名不能重名 —— 两个库各踩一次。
3. **浮点 `std::to_chars` / `std::from_chars`**：C++17 有、但实现很晚（libstdc++ 要 GCC 11）。
   现在统一走可移植实现（`snprintf("%.17g")` + locale 无关的 `istringstream`），
   两个平台行为完全一致。这里**刻意不猜宏**：`__GLIBCXX__` 是**发布日期**不是特性版本，
   Ubuntu 20.04 的 GCC 9.5 日期（2022）比 GCC 11 的特性门槛（20210427）还晚，
   按它判断会得出"有浮点重载"的错误结论 —— 我按这个思路写的第一版补丁当场翻车过一次。

> 上面前两条是**结构性**的，不是"补个宏就能过"。它们合起来说明一件事：
> 一份代码只在 MSVC 下编过，就还不能算跨平台。这个判断是 Linux 回归给出的，
> 不是推测出来的 —— 所以双平台回归不做"以后再说"。

## 为什么 vendor

AlGUI 的声明式层要解析 JSON，但**不想自己写一个 JSON 解析器**（那是典型的"重新发明"，
而且易语言生态里的数值有超长整数/超长小数的现实需求，自己写必然踩精度的坑）。
`krnln::json` 的值模型正好覆盖这些需求：

* `std::variant<null, bool, int64_t, uint64_t, double, krnln::unlnum, std::string, array, object>`
  —— 整数与小数分开保存，不会"读到就变 double"；
* `krnln::unlnum` 保留超长数字的**原始文本形式**，解析再输出不失真；
* 路径访问 `select()/exists()/set_path()` 现成（对象现在是插入序的键值对序列）；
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
  `is_object()` / `contains()` / `exists()` 先探再取，对外只给 `Optional` 或无异常接口；
* 解析错误也走异常，适配层在边界处捕获并转成诊断（`src/decl/document.cpp` 的做法）；
* 对象是**键值对序列**（插入序），键比较大小写敏感、逐字节。

编译期处理：include 目录用 `SYSTEM` 引入（`target_include_directories(... SYSTEM ...)`），
这样 `/W4`、`-Wall -Wextra` 不会被第三方头里的告警污染。
两平台各有一个冒烟测试（`tests/decl/json_smoke.cpp`，23 项断言）：
**MSVC 与 GCC 都要过** —— 上面第 1、2 条就是它抓出来的。
