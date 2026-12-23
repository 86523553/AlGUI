# 选择公共头和定位 C 接口

已有程序继续包含 `<algui/algui_extras.h>`。如果只用列表，下面这段 C 代码仅需列表头。引擎创建后调用一次 `algui_extras_register(engine)`，窗口和引擎的生命周期见[上手教程](getting-started.md)。

```c
#include <algui/algui_list_view.h>

alg_widget make_tasks(alg_widget parent, alg_rect bounds) {
    alg_widget list = alg_widget_create_ex(parent, ALGUI_CLASS_LIST_VIEW, &bounds);
    if (list) algui_list_view_set_selection_mode(list, ALG_LIST_SEL_EXTENDED);
    return list;
}
```

## 模块选择

下列文件均在 `include/algui/`。单个控件头会引入所需的模型、注册和核心声明，无需预先包含聚合头。包含头文件只影响编译范围，链接与运行时注册方式不变。

| 用途 | C 头 |
| --- | --- |
| 核心、剪贴板与桌面 | `algui.h`，含 `algui_transfer.h` 和 `algui_desktop.h` |
| 注册、共享条目模型与选择、滚动条 | `algui_controls.h`、`algui_items.h`、`algui_scroll.h` |
| 列表、树、属性表 | `algui_list_view.h`、`algui_tree.h`、`algui_property_grid.h` |
| 编辑框、富文本、代码页、控制台 | `algui_edit.h`、`algui_rich_text.h`、`algui_code_editor.h`、`algui_console.h` |
| 按钮和开关、日期和数字、颜色 | `algui_buttons.h`、`algui_fields.h`、`algui_color.h` |
| 布局和分隔板、弹层和菜单、对话框、选项卡和工具栏 | `algui_layout.h`、`algui_popup.h`、`algui_dialogs.h`、`algui_navigation.h` |
| 动效、图片和图表、办公控件 | `algui_animation.h`、`algui_visual.h`、`algui_office.h` |
| 停靠、多文档、声明式页面 | `algui_dock.h`、`algui_mdi.h`、`algui_decl.h` |

声明式页面单独包含，链接时要求 `ALGUI_BUILD_DECL=ON`。C++ 包装仍从 `algui.hpp`、`algui_extras.hpp`、`algui_decl.hpp` 进入。各 C 函数原型见[接口索引](API.md)。

## 改接口时定位到哪个文件

公开 C 名称由[导出层](../src/abi/exports.cpp)统一提供，声明来自公开目录下的 C 头。内部模块直接调用私有映射。新增声明后重配 CMake，并重新生成接口索引。

| 关注点 | `src/abi/` 下的实现 |
| --- | --- |
| 句柄检查、值转换、布局断言、错误翻译 | `access.h`、`algui_abi.cpp`、`result.h` |
| 引擎、调度、原生消息过滤、字体枚举 | `engine_api.cpp` |
| 窗口创建、事件注入、窗口级回调 | `window_api.cpp` |
| 基础控件、点击与焦点、用户标识 | `widget_api.cpp` |
| 控件类、滚动宿主注册、实例状态与测量 | `widget_class_api.cpp` |
| 自绘控件共用的编辑、窗口、焦点及剪贴板服务 | `control_services.cpp` |
| 画布、图像、样式、动效、原生宿主 | `canvas_api.cpp`、`image_api.cpp`、`style_api.cpp`、`animation_api.cpp`、`native_host_api.cpp` |
| 多格式剪贴板和文件拖放、桌面集成 | `transfer.cpp`、`desktop.cpp` |

## 兼容与演进

- **现有窗口入口**。IDE 主窗口和独立示例均传入 `alg_window_desc`。继续读取调用方声明的有效前缀。追加可选字段时给短结构提供原默认值，旧二进制无需同步更新。
- **多参数绘制入口**。现有 `alg_canvas_draw_text_weighted` 等便利调用保持原型。若新增多个可选参数，优先把新能力放到带 `struct_size` 的新入口，保留原函数并在实现中转交，避免所有示例、C++ 包装和外部语言绑定同时改参。没有新需求时无需新增导出。
- **数组入口**。订单和表格示例都用 `algui_list_view_set_column_defs`。数组步长由已发布类型决定，直接给 `alg_list_column` 追加字段会改变后续元素的位置。后续扩展应另设显式步长入口或使用单独的设置函数。详见[尺寸契约](struct-size.md)。
