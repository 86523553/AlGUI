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

## 唯一的改动：`patches/0001-gcc9-float-chars.patch`

`json.hpp` **有一处移植性补丁**（除此之外逐字节等于来源文件）：

> libstdc++ 9（Ubuntu 20.04 自带）**只有整数版** `std::to_chars` / `std::from_chars`，
> 浮点重载要到 GCC 11（libstdc++ 日期宏 `20210427`）才有。原文件在 `Serializer` 与
> `as_double()` 里直接用了浮点重载，于是 **GCC 9 下整个 json.hpp 编不过**
> （MSVC 侧完全正常 —— 这个坑只在 Linux 跨平台回归里才暴露）。

补丁加了一层 `detail::float_to_chars` / `detail::chars_to_float` 薄封装：能用的平台照旧走
`std::to_chars/from_chars`，否则退回 `snprintf("%.17g")` 与 locale 无关的 `istringstream`。
行为约束是原文件自己的意图：文本往返无精度损失（`%.17g` 就是 `max_digits10`），解析与 locale 无关。

```bash
cd third_party/krnln && git apply -p1 patches/0001-gcc9-float-chars.patch
```

补丁是**可复现**的：生成脚本打完补丁后，会在临时 git 仓库里把补丁应用到原始文件上，
再与入库文件做逐字节比较（"能打上"和"打出来就是我现在这份"是两件事，都得验）。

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

覆盖同类文件后**重打补丁**：

```bash
cp /d/CODE/krnln/include/krnln/{json.hpp,unlnum.hpp} third_party/krnln/include/krnln/
cd third_party/krnln && git apply -p1 patches/0001-gcc9-float-chars.patch
```

不要直接在本目录里改代码（改了就再也没法干净升级）。确有必要的行为调整请写在
`src/decl/` 的适配层里：

* 缺键会抛 `json_exception`（`operator[]`、`select`），适配层统一用
  `is_object()` / `contains()` / `exists()` 先探再取，对外只给 `std::optional` 或无异常接口；
* 解析错误也走异常，适配层在边界处捕获并转成错误字符串；
* `dump()` 的对象键序**不稳定**（`unordered_map`），所以 dump 结果不能当指纹用，
  往返比较必须做结构比较。

编译期处理：include 目录用 `SYSTEM` 引入（`target_include_directories(... SYSTEM ...)`），
这样 `/W4`、`-Wall -Wextra` 不会被第三方头里的告警污染。
两平台各有一个冒烟测试（`tests/decl/json_smoke.cpp`，22 项断言）：
MSVC 与 GCC 都要过 —— 上面那个补丁就是它抓出来的。
