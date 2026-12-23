/* AlGUI 扩展控件 · 条目模型、列定义与选择模式 */
#ifndef ALGUI_ITEMS_H
#define ALGUI_ITEMS_H

#include <algui/algui_controls.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 列定义 */
#define ALG_LIST_COL_SORTABLE  0x1   /* 点标题可排序 */
#define ALG_LIST_COL_RESIZABLE 0x2   /* 可拖拽改宽 */
/* 只读列禁止就地编辑和复选框切换，即使模型的 cell_editable 允许编辑也不例外。 */
#define ALG_LIST_COL_READONLY  0x4
/* 列内容类型 */
#define ALG_LIST_CELL_TEXT     0
#define ALG_LIST_CELL_ICON     1
#define ALG_LIST_CELL_CHECKBOX 2
/* 列的就地编辑器。ALG_LIST_EDIT_NONE 表示按内容类型选择编辑行为。
   如需禁止编辑，请设置 ALG_LIST_COL_READONLY 或使用模型的 cell_editable 回调。 */
#define ALG_LIST_EDIT_NONE   0   /* 按 CELL_* 推断 */
#define ALG_LIST_EDIT_TEXT   1   /* algui.edit_box */
#define ALG_LIST_EDIT_CHOICE 2   /* algui.combo_box（下拉选项按列给一次） */
#define ALG_LIST_EDIT_DATE   3   /* algui.date_box（点开是月历） */
#define ALG_LIST_EDIT_CHECK  4   /* 复选框：不用子控件，点击即翻 + 直接提交 */
/* 颜色格接受 algui_color_parse 支持的十六进制串。改色后提交 #AARRGGBB，颜色相同时保留原始拼写。 */
#define ALG_LIST_EDIT_COLOR  5   /* 色块与取色器 */
/* 列定义数组按固定布局传递。 */
typedef struct alg_list_column {
    const char* title_utf8;  /* 列标题（可 NULL） */
    float width;             /* > 0 固定像素；<= 0 弹性（平分剩余宽度） */
    float min_width;         /* 拖拽下限，<=0 时用默认 40 */
    int32_t align;           /* alg_halign */
    int32_t flags;           /* ALG_LIST_COL_* 位或；0 = 默认（可排序 + 可拖拽） */
    int32_t kind;            /* ALG_LIST_CELL_*，0 表示文本。 */
} alg_list_column;

/* 列表、树和网格的选择模式。SINGLE 为单选。MULTI 通过单击或空格键切换单项状态。
   EXTENDED 通过单击设置锚点，按住 Shift 单击或使用上下键连续选择，按住 Ctrl 单击切换单项状态。 */
#define ALG_LIST_SEL_SINGLE   0
#define ALG_LIST_SEL_MULTI    1
#define ALG_LIST_SEL_EXTENDED 2

/* 条目模型供列表、树和组合框按需读取数据。业务数据由调用方管理，排序和筛选不改变原始数据。
   列表条目使用从 0 到 N-1 的下标。树通过 child_count 和 child_at 描述层级，parent 为 -1 表示根层。
   控件按 struct_size 复制完整字段并保存 user 指针，调用方须确保 user 在绑定期间有效。
   传入 NULL、struct_size 为 0 或缺少 row_count、cell_text 之一时解除绑定。 */
typedef struct alg_item_model {
    uint32_t struct_size;   /* = sizeof(alg_item_model) */
    void*    user;          /* 透传给每个回调 */
    /* 必填：条目总数（id 的取值范围就是 0..total-1） */
    int32_t (ALG_CALL *row_count)(void* user);
    /* 必填：把 (id, col) 的文字写进 buf（UTF-8、NUL 结尾），返回所需长度（不含 NUL）。
     * buf 为 NULL 或 cap 不够时只返回长度。每帧只对可见行调用。 */
    int32_t (ALG_CALL *cell_text)(void* user, int32_t id, int32_t col, char* buf, int32_t cap);
    /* 可选的行用户数据，随条目移动。 */
    void*   (ALG_CALL *row_data)(void* user, int32_t id);
    /* 可选：排序比较（a<b 返回负、相等 0、大于正）。不给就退化成按 cell_text 比较 */
    int32_t (ALG_CALL *compare)(void* user, int32_t a, int32_t b, int32_t col);
    /* 可选回调。struct_size 未覆盖的字段按 NULL 处理。 */
    /* 可选：某格的图标（图标列用） */
    alg_image (ALG_CALL *cell_icon)(void* user, int32_t id, int32_t col);
    /* 可选：复选框列的勾选状态 */
    int32_t (ALG_CALL *is_checked)(void* user, int32_t id);
    /* 可选：用户点了复选框 → 调用方改数据，然后自行 notify（库不替它改数据） */
    void    (ALG_CALL *set_checked)(void* user, int32_t id, int32_t checked);
    /* 树的层级关系。平铺列表可省略这些回调或返回 0。 */
    int32_t (ALG_CALL *child_count)(void* user, int32_t parent_id);   /* parent = -1 为根层 */
    int32_t (ALG_CALL *child_at)(void* user, int32_t parent_id, int32_t index);
    /* 可选的树节点增删回调。调用方修改数据后，控件刷新视图、展开状态和选区。
       insert_child 在指定父节点的第 index 个子节点前插入。索引越界时追加到末尾，parent 为 -1 表示根层。
       成功返回调用方分配的非负 id，失败返回负数。remove 删除整个子树，成功返回非零值。
       未提供相应回调时不能增删节点。 */
    int32_t (ALG_CALL *insert_child)(void* user, int32_t parent_id, int32_t index);
    int32_t (ALG_CALL *remove)(void* user, int32_t id);
    /* cell_editable 返回 0 时禁止编辑该单元格。省略此回调时按列定义处理。
       设有 ALG_LIST_COL_READONLY 的列始终只读。 */
    int32_t (ALG_CALL *cell_editable)(void* user, int32_t id, int32_t col);
    /* 返回单元格编辑器类型 ALG_LIST_EDIT_*。返回 ALG_LIST_EDIT_NONE 时沿用列的编辑器。
       编辑权限由 cell_editable 和列的只读标志决定。 */
    int32_t (ALG_CALL *cell_editor)(void* user, int32_t id, int32_t col);
    /* 候选项按模型行 ID 和列查询。NULL 回退到列选项；字符串与数组由模型持有，
       在编辑期间保持有效。非 NULL 且 count=0 表示该格无候选项。 */
    const char* const* (ALG_CALL *cell_choices)(void* user, int32_t id, int32_t col,
                                                int32_t* count);
} alg_item_model;

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* ALGUI_ITEMS_H */
