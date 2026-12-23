# C ABI 结构体尺寸检查表

调用者按自己的头文件分配对象，先清零，再填写 `struct_size`。同一份代码移到 32 位平台后要重新计算尺寸。库只能校验调用者声明的字节数，调用者须保证实际内存足够。

```c
alg_window_desc window = {0};
window.struct_size = sizeof window;
window.width = 800;
window.height = 600;

alg_backend_info backend = {0};
backend.struct_size = sizeof backend;
if (alg_engine_backend_info(engine, &backend)) {
    /* 此时可以读取 backend.name 和 backend.flags。 */
}
```

## 输入

“完整”表示至少提供当前类型的 `sizeof` 字节。较大的单个对象只读取库认识的部分。表中“零尺寸兼容”要求调用者仍分配完整的当前对象。旧版小对象必须写入真实尺寸。

| 类型 | 最少提供的内容 | 零尺寸 | 后续字段 |
| --- | --- | --- | --- |
| `alg_engine_desc`、`alg_path_stroke_desc`、`alg_transform_3d`、`alg_layer_filter_desc` | 完整 | 兼容 | — |
| `alg_window_desc` | 到 `flags` | 兼容 | `owner` 缺失时无父窗口 |
| `alg_widget_class` | 到 `proc` | 兼容 | 缺失的 `user` 为 `NULL` |
| `alg_native_host_adapter` | 到 `on_sync` | 兼容 | 后续回调缺失时不调用 |
| `alg_popup_desc` | 到 `close_on_outside` | 拒绝 | `parent_popup` 和 `flags` 缺失时均为 0 |
| `alg_item_model` | 到 `cell_text`，且 `row_count` 与 `cell_text` 均有值 | 解绑 | 列表、树和组合框共用同一规则。缺少必填字段也解绑 |
| `alg_button_theme`、`algui_prop_row_desc` | 完整 | 拒绝 | — |
| `alg_message_dialog_desc`、`alg_font_desc`、`alg_find_replace_desc`、`alg_file_dialog_desc` | 完整 | 拒绝 | 允许传 `NULL` 的创建函数仍可使用默认值 |

当尺寸落在一个字段中间时，该字段视为缺失。例如老版本只提供完整的 `proc` 和半个 `user` 指针，控件类仍能注册，事件回调收到的 `user` 为 `NULL`。新加可选字段时，在[前缀读取处](../extras/shared/abi_size.h)列出可接受的边界，保留原版本边界。模型的边界表在 [item_model.h](../extras/shared/item_model.h)。

## 输出和回调

非零尺寸小于完整对象时，查询失败并保持缓冲区不变。容量大于当前对象时，库保留末尾多出的字节。调用方应根据函数返回值判断查询是否成功。每次调用前都应重新填写容量。

| 类型 | 零尺寸及特殊约定 |
| --- | --- |
| `alg_backend_info`、`alg_font_family`、`alg_button_theme` | 兼容完整的零初始化对象。`alg_button_get_default_theme` 无返回值，容量不足时通过 `alg_last_error(0)` 报告 |
| `alg_rich_format`、`alg_rich_para_format`、`algui_code_hover_info`、`algui_code_param_meta` | 单项查询兼容完整的零初始化对象 |
| `alg_font_desc`、`alg_find_replace_desc`、`alg_file_dialog_result` | 查询结果兼容完整的零初始化对象 |
| `alg_scrollbar_state` | 须明确填写容量，零尺寸失败 |
| `algui_code_context_info` | 库创建并传给回调。宿主读取新增字段前检查字段末尾是否在 `struct_size` 内 |

## 数组

以下接口按编译时的元素大小定位下一项。维护时冻结字段顺序、偏移、对齐和元素大小。要扩展元素，请新增带步长参数或新元素类型的入口。

| 类型 | Win32 字节 | Win64 / Linux x64 字节 | 调用约定 |
| --- | ---: | ---: | --- |
| `alg_accel_entry` | 16 | 16 | 应用传入快捷键数组 |
| `alg_message_dialog_button` | 8 | 16 | 对话框按 `button_count` 读取按钮 |
| `alg_list_column` | 24 | 32 | 列定义采用固定布局 |
| `algui_code_param_meta` | 392 | 392 | 库为参数提供者准备数组，提供者须保留每项的尺寸 |
| `alg_clipboard_item` | 16 | 32 | 单项可更大。多项须逐项匹配当前尺寸 |

## 指针与等待源

`alg_pointer_event` 使用 `struct_size = sizeof(alg_pointer_event)`，零尺寸或短结构会被拒绝。`alg_wait_source` 是固定布局数组元素，`value` 使用 `uintptr_t`。旧版控件可继续读取 `alg_widget_event_info` 原有字段，新增触点与手势数据位于末尾。使用新字段的程序应搭配同版本的运行库。参见[宿主与多点输入](hosting.md)。
