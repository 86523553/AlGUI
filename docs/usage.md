# 控件与常用操作

[项目首页](../README.md) · [从第一个窗口开始](getting-started.md) · [控件手册](widgets.md) · [C 接口参考](API.md)

沿用[计数器](getting-started.md#counter)的工程。保留引擎、窗口和消息循环，把从 `alg_rect caption` 到 `alg_widget_on_click` 的代码换成想试的例子。下文的函数放在 `main` 之前，初始化代码放在设置窗口背景之后、`alg_window_show` 之前。

```c
#include <algui/algui_extras.h>
#include <algui/algui_decl.h>
#include <algui/algui_transfer.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
```

使用布局容器、表格等扩展控件时，每个引擎先调用一次 `algui_extras_register(engine)`。普通标签和按钮可以直接创建。只用 C 接口手写控件时，可以省去 `algui_decl.h`。没有剪贴板和拖放操作时可以省去 `algui_transfer.h`。

## 输入文字，实时预览

在 `main` 里定义 `struct Form form = {0};`，然后调用 `build_form(window, &form)`。如果返回 0，打印 `alg_last_error(engine)` 并退出。试着在输入框中粘贴一段长文字，再清空输入框。

```c
struct Form {
    alg_widget input;
    alg_widget preview;
};

static void ALG_CALL preview_text(alg_widget input, void *user) {
    struct Form *form = user;
    const char *text = alg_widget_get_text(input);
    alg_widget_set_text(form->preview, *text ? text : "这里会显示你输入的文字");
}

static int build_form(alg_window window, struct Form *form) {
    alg_rect empty = {0};
    alg_widget col = alg_widget_create_ex(alg_window_root(window),
                                           ALGUI_CLASS_COLUMN, &empty);
    if (!col) return 0;
    alg_widget_set_style_number(col, ALGUI_STYLE_FILL_PARENT, 1, ALG_STYLE_ANY_STATE);
    alg_widget_set_style_number(col, ALGUI_STYLE_PADDING, 16, ALG_STYLE_ANY_STATE);
    alg_widget_set_style_number(col, ALGUI_STYLE_GAP, 10, ALG_STYLE_ANY_STATE);

    form->input = alg_widget_create_ex(col, ALGUI_CLASS_EDIT_BOX, &empty);
    form->preview = alg_label_create(col, &empty, "");
    if (!form->input || !form->preview) return 0;

    algui_edit_box_set_placeholder(form->input, "输入一段文字");
    alg_widget_set_style_number(form->input, ALGUI_STYLE_HEIGHT, 36, ALG_STYLE_ANY_STATE);
    alg_widget_set_text_wrap(form->preview, 1);
    alg_widget_set_style_string(form->preview, ALGUI_STYLE_HEIGHT, "auto", ALG_STYLE_ANY_STATE);
    algui_edit_box_on_change(form->input, preview_text, form);
    preview_text(form->input, form);
    algui_layout_apply(col);
    return 1;
}
```

### 如何决定大小和位置

- 固定位置可以直接设置 `alg_rect`。四个数依次是横坐标、纵坐标、宽度和高度。手动摆放时使用窗口正文坐标。比如容器位于 (40, 60)，希望按钮距它左边和上边各 8，就把按钮放在 (48, 68)。控件收到的指针事件则使用控件自身的局部坐标。布局使用逻辑像素，系统缩放到 150% 时，宽 100 的控件会占 150 个物理像素。
- 上例把初始矩形留空，由 `ALGUI_CLASS_COLUMN` 从上到下排版。换成 `ALGUI_CLASS_ROW` 可以横排。让某一项占据剩余空间，给它设置 `ALGUI_STYLE_FLEX_GROW` 为 1。
- 预览标签开启换行并将高度设为 `"auto"`，布局会根据可用宽度测量文本。可用 `ALGUI_STYLE_MIN_HEIGHT` 和 `ALGUI_STYLE_MAX_HEIGHT` 限制高度。长内容需要滚动时，可以把它放进 `ALGUI_CLASS_SCROLL_VIEW`。
- 容器会在布局时更新子控件的位置。创建完就要读取坐标时，调用 `algui_layout_apply`。想试窗口缩放效果，将计数器里的 `ALG_WINDOW_FIXED_SIZE` 换成 `ALG_WINDOW_RESIZABLE`。

### 常用控件怎么选

`alg_widget_create_ex(parent, 类名, &rect)` 用于按类名创建扩展控件。带专用创建函数的控件也可以直接调该函数。

| 要做什么 | 创建入口 | 接下来用到的接口 |
| --- | --- | --- |
| 开关 | `ALGUI_CLASS_SWITCH` | `algui_switch_set_on` 设置状态，`algui_switch_is_on` 读取 |
| 数值输入 | `algui_number_box_create` | `algui_number_box_on_change` 监听数值变化 |
| 下拉选择 | `ALGUI_CLASS_COMBO_BOX` | `algui_combo_box_add_item` 追加选项 |
| 多页设置 | `ALGUI_CLASS_TAB` | `algui_tab_add_page` 返回页容器，把控件建在它下面 |
| 列表与详情之间切换 | `ALGUI_CLASS_PAGE_HOST` | `algui_page_host_add` 创建页面，`algui_page_host_show` 切换到指定页面 |
| 目录树 | `ALGUI_CLASS_TREE` | `algui_tree_insert` 插入节点，父节点传 -1 表示根层 |
| 表单行列对齐 | `ALGUI_CLASS_GRID` | 用 `ALGUI_STYLE_GRID_COLUMNS` 指定列数 |
| 订单、任务等数据表 | `ALGUI_CLASS_LIST_VIEW` | `algui_list_view_set_columns` 定义列，`algui_list_view_add_row` 添加数据 |

## 在同一窗口内切换页面

用 `alg_widget_create_ex(parent, ALGUI_CLASS_PAGE_HOST, &rect)` 创建页面容器。调用两次 `algui_page_host_add(host)`，分别保存返回的 `list` 和 `detail`。把它们作为 `alg_decl_build` 的父控件即可复用独立布局。两页中的组件可同名，按各自的声明文档查找。

```c
algui_page_host_show(host, list, ALGUI_PAGE_NONE, 0, 0);
/* 用户选中商品后 */
algui_page_host_show(host, detail, ALGUI_PAGE_SLIDE, 250, 0);
/* 返回列表时 */
algui_page_host_show(host, list, ALGUI_PAGE_SLIDE, 250, 1);
```

应用保存访问历史并决定能否返回。用 `algui_page_host_on_back(host, 1, on_back, user)` 接收左边缘右滑、Alt + 左方向键和鼠标返回键。把第二个参数改为 0 可以关闭手势。

页面里可以继续创建页面容器。返回键优先交给焦点或指针所在的最内层容器。没有焦点时，沿唯一可见且可用的分支向下查找。遇到并列分支时交给它们最近的公共容器。一次操作只调用一个返回回调。应用可在回调中检查内层历史，只有内层已经到首页时才尝试返回外层。

切换时保留旧页面即可保留其中的输入与滚动位置。若不再复用旧页，可在新页的 `algui_page_host_on_shown` 回调中释放旧页文档，再调用 `algui_page_host_remove(host, old_page)`。首次显示和无动画切换会同步调用回调。嵌套时先释放子页面的文档，再移除父页面。

<a id="table"></a>
## 保存表格里的修改

把窗口正文区改成 500 × 220，在 `main` 里调用 `make_table(alg_window_root(window))`。双击第一列修改任务名，双击第二列选择状态。按回车提交文本，终端会打印出发生变化的单元格。按 Esc 取消编辑，不会收到通知。

用 `algui_list_view_add_row` 加入的行默认由控件保存。注册编辑回调后，应用负责把单元格的值写回去。这里用 `printf` 标出可以同步保存任务的位置。

```c
static void ALG_CALL save_cell(alg_widget table, int32_t display, int32_t column,
                               const char *text, void *user) {
    (void)user;
    int32_t row = algui_list_view_model_row(table, display);
    if (row < 0) return;
    algui_list_view_set_cell_text(table, row, column, text);
    printf("第 %d 行，第 %d 列改为 %s\n", row + 1, column + 1, text);
}

static alg_widget make_table(alg_widget parent) {
    alg_rect rect = {16, 16, 468, 188};
    alg_widget table = alg_widget_create_ex(parent, ALGUI_CLASS_LIST_VIEW, &rect);
    if (!table) return 0;
    const float widths[] = {0, 128};
    const char *titles[] = {"任务", "状态"};
    const char *states[] = {"待办", "完成"};
    const char *row[] = {"校对说明书", "待办"};
    algui_list_view_set_columns(table, widths, titles, 2);
    if (algui_list_view_add_row(table, row, 2) < 0) {
        alg_widget_destroy(table);
        return 0;
    }
    algui_list_view_set_cell_mode(table, 1);
    algui_list_view_set_column_editor(table, 1, ALG_LIST_EDIT_CHOICE);
    algui_list_view_set_column_choices(table, 1, states, 2);
    algui_list_view_on_cell_edit(table, save_cell, NULL);
    return table;
}
```

排序后屏幕上的第一行可能对应原始数据的第十行。回调传入的是显示行号，`algui_list_view_model_row` 将它换成数据行号。若已有独立的数据源，用 `algui_list_view_set_model` 提供行数及取值回调，编辑时更新自己的数据源。回调中的 `text` 仅在本次调用内有效。

## 事件和对象的寿命

`alg_engine`、`alg_window`、`alg_widget`、`alg_image` 和 `alg_timer` 都是 64 位整数句柄，由库查表找到对象。0 表示空句柄。不要把句柄强转为地址，也不要把它保存到配置文件供下次启动使用。

先检查函数返回值。失败后立即调用 `alg_last_error(0)` 读取当前线程的最近诊断。成功调用不清除旧信息，需要保留时请复制字符串。回调不要向外抛出异常。跨版本传递结构体时按[尺寸检查表](struct-size.md)填入实际分配的大小。

- 按钮绑定 `alg_widget_on_click`，输入框绑定 `algui_edit_box_on_change`。回调声明保留 `ALG_CALL`，最后的 `user` 原样传回。上例的 `form` 必须活到回调解绑或窗口关闭。`alg_widget_get_text` 返回控件持有的字符串，跨次修改仍要使用时先复制。
- 单独删除控件用 `alg_widget_destroy`，它的子控件也会销毁。关闭窗口会清理整棵控件树。最后一个窗口关闭后，`alg_run` 返回，再调用 `alg_engine_destroy`。
- 有未保存的内容时，用 `alg_window_on_close_request` 拦截用户关闭窗口的操作，返回 0 可以暂缓关闭。等用户确认后再调用 `alg_window_request_close`，它会直接进入关闭流程。需要在关闭前保存窗口位置，可用 `alg_window_on_close`。

<a id="tasks"></a>
## 后台任务与定时器

在同一 UI 线程创建各个引擎、运行 `alg_run` 和操作界面。最后一个引擎销毁后可以更换 UI 线程。工作线程可用 `alg_engine_thread_id` 查询所属线程，返回 0 表示引擎已注销或句柄无效。查询成功无法保证下一次投递成功，仍须处理投递返回值。

工作线程把结果交给 `alg_engine_post` 或 `alg_engine_post_ex`。下面让工作线程调用 `report_progress(engine, label, 60)`，UI 线程把标签更新为“已完成 60%”。

```c
struct Progress {
    alg_widget label;
    unsigned percent;
};

static void ALG_CALL show_progress(void *user) {
    struct Progress *p = user;
    char text[64];
    snprintf(text, sizeof text, "已完成 %u%%", p->percent);
    alg_widget_set_text(p->label, text);
}

static void ALG_CALL release_progress(void *user) {
    free(user);
}

static int report_progress(alg_engine engine, alg_widget label, unsigned percent) {
    struct Progress *p = malloc(sizeof *p);
    if (!p) return 0;
    p->label = label;
    p->percent = percent;
    if (alg_engine_post_ex(engine, show_progress, p, release_progress)) return 1;
    free(p);
    return 0;
}
```

返回 1 表示已入队。执行完毕或因退出而取消时，`release_progress` 都会在 UI 线程执行一次。入队失败则由工作线程自己释放内存。关闭应用时先通知工作线程停止投递，等它退出后再销毁引擎。

需要每秒刷新一次进度，可在 UI 线程启动定时器。`alg_timer_start(engine, 500, 1000, tick, user)` 会在 500 毫秒后首次回调，此后每隔 1000 毫秒触发。回调的签名是 `void ALG_CALL tick(alg_engine engine, alg_timer timer, void *user)`。第三个参数填 0 只触发一次。定时器属于引擎，关联页面提前关闭时，调用 `alg_timer_cancel(engine, timer)` 后再释放 `user`。

## 图标与图片

用 `alg_image_load(engine, "logo.png")` 加载图片。SVG 图标可以指定光栅化的物理像素尺寸。下面创建一个 24 × 24 的图标，150% 缩放时会按 36 像素宽度加载。高度传 0 表示保留宽高比。

```c
static alg_image add_icon(alg_engine engine, alg_window window, const char *path) {
    alg_rect rect = {16, 16, 24, 24};
    int32_t pixels = (int32_t)(rect.w * alg_window_dpi_scale(window) + 0.5f);
    alg_image icon = alg_image_load_svg(engine, path, pixels, 0);
    if (!icon) return 0;
    alg_widget view = algui_image_view_create(alg_window_root(window), &rect);
    if (!view) {
        alg_image_destroy(icon);
        return 0;
    }
    algui_image_view_set(view, icon);
    return icon;
}
```

`algui_image_view_set` 引用传入的图像。多个控件共用一张图时，在最后一个使用它的控件移除后才调用 `alg_image_destroy`。贯穿整个应用的图像也可以留给引擎销毁时统一释放。

已有消息循环的程序可以按需驱动引擎。参见[宿主事件循环与多点输入](hosting.md)。

## 文件拖入、剪贴板与桌面

下面接收资源管理器拖入的文件，复制第一条路径到剪贴板。注册时调用 `alg_window_set_drop_files_handler(window, copy_path, NULL)`，取消时将回调和用户参数都传 NULL。

```c
static void ALG_CALL copy_path(alg_window window, const char *const *paths,
                               int32_t count, float x, float y, void *user) {
    (void)x;
    (void)y;
    (void)user;
    if (count <= 0) return;
    alg_clipboard_item item = {
        sizeof item, ALG_MIME_TEXT, paths[0], (int32_t)strlen(paths[0])
    };
    if (!alg_clipboard_set_data(window, &item, 1))
        fprintf(stderr, "无法写入剪贴板\n");
}
```

路径只在拖入回调期间有效。`alg_clipboard_set_data` 会复制内容，并一次性替换剪贴板上的所有格式。要同时提供纯文本和 HTML，将两个条目放到同一个数组里。读回时先用 `alg_clipboard_get_data(window, ALG_MIME_TEXT, NULL, 0)` 查询字节数，再分配缓冲区读取。文本末尾的 `\0` 由调用方补上。文件列表、PNG 等格式的字节约定见 [algui_transfer.h](../include/algui/algui_transfer.h)。

[algui_desktop.h](../include/algui/algui_desktop.h) 提供桌面相关接口。

| 需求 | 做法 |
| --- | --- |
| 记住上次关闭时的位置 | 用 `alg_window_get_bounds_px` 保存桌面像素矩形。下次首次显示前调用 `alg_window_restore_bounds`，移除副屏后也能回到可见工作区。 |
| 监听显示器或主题变化 | 使用 `alg_window_on_desktop_event`。收到 `ALG_DESKTOP_DISPLAY_CHANGED` 后可调用 `alg_window_restore_bounds(window, NULL)`，主题改变后重新查询 `alg_window_system_theme`。 |
| 放置托盘图标 | `alg_window_set_tray_icon` 接收预乘透明度的 BGRA 像素。无系统托盘时返回 0。Linux 需要支持 XEmbed 的面板。 |

## 用 JSON 描述窗口内容

![切换浅色、深色和暖色主题的按钮示例](images/gallery/47.png)

[画廊第 47 页](gallery.md#workspace)演示如何用同一组控件切换三套配色。

当页面经常调整时，可以把控件树和样式放进 UTF-8 文本文件。下面的 `window` 表示要挂到现有窗口里的内容。`id` 用于查找控件，`command` 是点击时发给应用的命令。

```json
{
  "styles": "button { background-color: #2563eb; }",
  "window": {
    "children": [
      { "type": "button", "id": "saveButton", "command": "save",
        "text": "保存", "rect": [16, 16, 96, 36] }
    ]
  }
}
```

将文件读成以 `\0` 结尾的字符串 `json`，在 `main` 中调用 `alg_decl_doc *doc = build_page(engine, window, json);`。点击按钮会在终端打印 `saveButton → save`。

```c
static void ALG_CALL run_command(alg_widget widget, const char *command,
                                 const char *id, void *user) {
    (void)widget;
    (void)user;
    printf("%s → %s\n", id, command);
}

static alg_decl_doc *build_page(alg_engine engine, alg_window window, const char *json) {
    alg_decl_doc *doc = alg_decl_build(engine, alg_window_root(window), json);
    if (!doc) return NULL;
    if (!alg_decl_ok(doc)) {
        fprintf(stderr, "%s\n", alg_decl_diagnostics(doc));
        alg_decl_destroy(doc);
        return NULL;
    }
    alg_decl_bind_commands(doc, run_command, NULL);
    return doc;
}
```

`alg_decl_find(doc, "saveButton")` 可以拿到按钮句柄，后面照常调用 `alg_widget_set_text`。更换样式时，向 `alg_decl_reapply_css` 传入新 CSS，返回值为变化的属性数，返回 -1 表示解析出错。

文档由应用持有，销毁引擎前调用 `alg_decl_destroy(doc)` 释放。控件仍归父容器管理。需要动态替换整个页面时，可先将页面挂在独立的容器下，再一起移除旧容器和旧文档。
