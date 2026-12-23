/* AlGUI 控件反射与自省公共 C ABI（纯 C，零 C++ / 平台类型）
 *
 * 统一登记每个控件类的元信息（显示名、分类、默认尺寸、属性表、事件表）及
 * 字符串化属性读写 / 事件绑定适配器，供声明式层（alg_decl）、多语言绑定
 * 与外部设计工具共同消费。 */
#ifndef ALGUI_REFLECT_H
#define ALGUI_REFLECT_H

#include <algui/algui.h>

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum alg_prop_kind {
    ALG_PROP_TEXT        = 0,
    ALG_PROP_INT         = 1,
    ALG_PROP_DOUBLE      = 2,
    ALG_PROP_BOOL        = 3,
    ALG_PROP_COLOR       = 4,
    ALG_PROP_CHOICE      = 5, /* choices_utf8 格式："显示名=实际值|显示名2=实际值2" 或 "值1|值2" */
    ALG_PROP_STRING_LIST = 6  /* 多项文本列表，默认以 | 或换行分隔 */
} alg_prop_kind;

#define ALG_PROP_FLAG_READONLY    (1u << 0)
#define ALG_PROP_FLAG_DESIGN_ONLY (1u << 1) /* 仅设计时/JSON 结构字段（如 name / class / layout） */
#define ALG_PROP_FLAG_STYLE       (1u << 2) /* 映射到控件 CSS / 样式属性 */
#define ALG_PROP_FLAG_GROUP_START (1u << 3) /* 属性面板在此项前插入分组线 */

typedef struct alg_prop_meta {
    uint32_t    struct_size;   /* = sizeof(alg_prop_meta) */
    const char* key_utf8;      /* JSON / API 属性键，如 "text"、"value"、"style.background-color" */
    const char* label_utf8;    /* 中文显示名，如 "标题"、"当前值"、"背景颜色" */
    const char* explain_utf8;  /* 属性说明 */
    int32_t     kind;          /* alg_prop_kind */
    uint32_t    flags;         /* ALG_PROP_FLAG_* */
    const char* default_utf8;  /* 放置新控件或重置时的默认值文本（可为 NULL） */
    const char* choices_utf8;  /* ALG_PROP_CHOICE 选项表："标签=值|标签2=值2"（可为 NULL） */
} alg_prop_meta;

typedef struct alg_event_meta {
    uint32_t    struct_size;   /* = sizeof(alg_event_meta) */
    const char* key_utf8;      /* 规范英文事件键，如 "click"、"change"、"activate" */
    const char* label_utf8;    /* 中文事件名，如 "被单击"、"状态被改变"、"页被切换" */
    const char* explain_utf8;  /* 事件说明 */
} alg_event_meta;

/* 统一事件通知回调 */
typedef void (ALG_CALL *alg_reflect_event_fn)(alg_widget widget, const char* event_key_utf8,
                                              void* user);

/* 签名单独登记，既有 alg_event_meta 数组和类描述保持原有步长。 */
typedef enum alg_event_value_kind {
    ALG_EVENT_VOID   = 0,
    ALG_EVENT_INT    = 1,
    ALG_EVENT_BOOL   = 2,
    ALG_EVENT_DOUBLE = 3,
    ALG_EVENT_TEXT   = 4
} alg_event_value_kind;

#define ALG_EVENT_MAX_ARGS 12

typedef struct alg_event_arg_meta {
    const char* name_utf8;
    int32_t     kind;          /* alg_event_value_kind，不能为 VOID */
} alg_event_arg_meta;

typedef struct alg_event_signature {
    uint32_t                  struct_size;    /* = sizeof(alg_event_signature) */
    const alg_event_arg_meta* args;
    int32_t                   arg_count;      /* 0..ALG_EVENT_MAX_ARGS */
    int32_t                   result_kind;    /* VOID、INT、BOOL 或 DOUBLE */
} alg_event_signature;

typedef struct alg_event_value {
    int32_t kind;
    union {
        int32_t     i32;        /* INT 或 BOOL（0/1） */
        double      f64;        /* DOUBLE */
        const char* text_utf8;  /* TEXT，仅在此次同步调用期间有效 */
    };
} alg_event_value;

/* 有返回值时 result 指向已设置 kind 的输出值，VOID 时为 NULL。
 * 返回 1 表示已处理并提交结果，返回 0 则保留触发方的缺省行为。 */
typedef int32_t (ALG_CALL *alg_reflect_event_ex_fn)(alg_widget widget, const char* event_key_utf8,
                                                    const alg_event_value* args, int32_t arg_count,
                                                    alg_event_value* result, void* user);

/* 控件级反射适配器：
 *   - set_prop 返回 1 表示已处理，0 表示回退到内核通用属性 / style.* 处理；
 *   - get_prop 返回所需字节数（不含 NUL），-1 表示未处理（回退到通用属性 / style.*）；
 *   - bind_event 接收引擎托管的事件槽 event_slot，触发时调 alg_widget_reflect_fire_event(widget, event_slot)，
 *     返回 1 表示已绑定，0 表示不支持该事件。 */
typedef int32_t (ALG_CALL *alg_reflect_set_prop_fn)(alg_widget widget, const char* key_utf8,
                                                    const char* value_utf8, void* user);
typedef int32_t (ALG_CALL *alg_reflect_get_prop_fn)(alg_widget widget, const char* key_utf8,
                                                    char* out_buf, int32_t out_cap, void* user);
typedef int32_t (ALG_CALL *alg_reflect_bind_event_fn)(alg_widget widget, const char* event_key_utf8,
                                                      void* event_slot, void* user);

#define ALG_CLASS_META_CONTAINER   (1u << 0) /* 容器控件（可包含子组件） */
#define ALG_CLASS_META_DESIGNABLE  (1u << 1) /* 可在可视化设计器组件箱列出与拖放 */

typedef struct alg_widget_class_meta {
    uint32_t                  struct_size;       /* = sizeof(alg_widget_class_meta) */
    const char*               class_name_utf8;   /* 完整注册类名，如 "button" / "algui.slider" */
    const char*               short_name_utf8;   /* JSON type 短名，如 "button" / "slider" */
    const char*               display_name_utf8; /* 中文名称，如 "按钮" / "滑块条" */
    const char*               category_utf8;     /* 组件分类，如 "基础" / "布局" / "输入" / "导航" / "数据" / "展示" / "图表" */
    const char*               explain_utf8;      /* 简要说明 */
    float                     default_width;     /* 设计器默认宽度 */
    float                     default_height;    /* 设计器默认高度 */
    uint32_t                  flags;             /* ALG_CLASS_META_* */
    const alg_prop_meta*      props;             /* 属性元数据数组 */
    int32_t                   prop_count;
    const alg_event_meta*     events;            /* 事件元数据数组 */
    int32_t                   event_count;
    alg_reflect_set_prop_fn   set_prop;
    alg_reflect_get_prop_fn   get_prop;
    alg_reflect_bind_event_fn bind_event;
    void*                     user;
} alg_widget_class_meta;

/* 查询任意活控件句柄的注册类名（内置返回 "container"/"label"/"button"/"algui.native_host"）。
 * 返回借用指针，无效句柄返回 NULL。 */
ALG_API const char* ALG_CALL alg_widget_class_name_of(alg_widget widget);

/* 向引擎注册或更新一个控件类的反射元数据（引擎深拷贝全部字符串与数组，调用方无需持久化）。
 * 成功返回 1，失败返回 0。 */
ALG_API int32_t ALG_CALL alg_widget_meta_register(alg_engine engine,
                                                  const alg_widget_class_meta* meta);

/* 枚举引擎中已注册的全部控件元数据（含内置件与第三方扩展件）。 */
ALG_API int32_t ALG_CALL alg_widget_meta_count(alg_engine engine);
ALG_API int32_t ALG_CALL alg_widget_meta_at(alg_engine engine, int32_t index,
                                            alg_widget_class_meta* out_meta);
/* 按完整类名、短名或中文显示名查找控件元数据；找到返回 1，否则返回 0。 */
ALG_API int32_t ALG_CALL alg_widget_meta_find(alg_engine engine, const char* name_utf8,
                                              alg_widget_class_meta* out_meta);

/* 枚举指定控件类的全部属性与事件元数据。 */
ALG_API int32_t ALG_CALL alg_widget_meta_prop_count(alg_engine engine, const char* name_utf8);
ALG_API int32_t ALG_CALL alg_widget_meta_prop_at(alg_engine engine, const char* name_utf8,
                                                 int32_t index, alg_prop_meta* out_prop);
ALG_API int32_t ALG_CALL alg_widget_meta_event_count(alg_engine engine, const char* name_utf8);
ALG_API int32_t ALG_CALL alg_widget_meta_event_at(alg_engine engine, const char* name_utf8,
                                                  int32_t index, alg_event_meta* out_event);

/* 按类名、短名或显示名及事件键或中文名查询。engine=0 查询内置类。
 * 未声明签名的已知事件按无参、无返回值处理。args 借用至该类/签名被替换或引擎销毁。 */
ALG_API int32_t ALG_CALL alg_widget_meta_event_signature(alg_engine engine, const char* name_utf8,
                                                         const char* event_utf8, alg_event_signature* out_signature);
/* 先注册类，再为已有事件登记签名（深拷贝）。同一类重新注册后需重新登记签名。 */
ALG_API int32_t ALG_CALL alg_widget_meta_register_event_signature(alg_engine engine, const char* name_utf8,
                                                                  const char* event_utf8, const alg_event_signature* signature);

/* 无需创建引擎即可读取 AlGUI 内置标准组件反射表（供静态元数据导出或绑定生成场景使用）。 */
ALG_API int32_t ALG_CALL alg_widget_meta_builtin_count(void);
ALG_API int32_t ALG_CALL alg_widget_meta_builtin_at(int32_t index, alg_widget_class_meta* out_meta);
ALG_API int32_t ALG_CALL alg_widget_meta_builtin_find(const char* name_utf8,
                                                      alg_widget_class_meta* out_meta);

/* 将 AlGUI 全部内置标准组件的反射元数据注册到指定引擎（algui_extras_register 会自动调用）。 */
ALG_API int32_t ALG_CALL algui_reflect_register_builtins(alg_engine engine);

/* 通用反射属性读写与事件绑定（支持英文键、中文属性/事件名、style.<CSS> 与枚举标签自动转换）：
 *   - alg_widget_set_prop: 成功返回 1，失败返回 0；
 *   - alg_widget_get_prop: 成功返回所需 UTF-8 字节数（不含 NUL），未知属性返回 -1；
 *   - alg_widget_bind_event: 成功返回 1，不支持返回 0。 */
ALG_API int32_t ALG_CALL alg_widget_set_prop(alg_widget widget, const char* key_utf8,
                                             const char* value_utf8);
ALG_API int32_t ALG_CALL alg_widget_get_prop(alg_widget widget, const char* key_utf8,
                                             char* out_buf, int32_t out_cap);
ALG_API int32_t ALG_CALL alg_widget_bind_event(alg_widget widget, const char* event_utf8,
                                               alg_reflect_event_fn cb, void* cb_user);
/* 同一控件的同一事件只有一个槽。两种绑定方式均可替换已有回调，旧回调忽略参数。 */
ALG_API int32_t ALG_CALL alg_widget_bind_event_ex(alg_widget widget, const char* event_utf8,
                                                  alg_reflect_event_ex_fn cb, void* cb_user);

/* 供控件反射适配器在底层事件回调内触发引擎托管事件槽。 */
ALG_API void ALG_CALL alg_widget_reflect_fire_event(alg_widget widget, void* event_slot);
/* event_slot 由控件持有，仅对该控件有效。参数须与签名一致，结果成功时才写回。
 * 无有效回调、参数错误或未提交返回值时返回 0。 */
ALG_API int32_t ALG_CALL alg_widget_reflect_fire_event_ex(alg_widget widget, void* event_slot,
                                                         const alg_event_value* args, int32_t arg_count,
                                                         alg_event_value* result);

/* 枚举选项文本互转辅助（choices_utf8 格式 "显示名=实际值|..."）：
 *   - alg_prop_choice_to_value: 显示名或实际值 -> 规范实际值；
 *   - alg_prop_choice_to_label: 实际值或显示名 -> 中文显示名。
 * 返回写入/所需字节数（不含 NUL）。 */
ALG_API int32_t ALG_CALL alg_prop_choice_to_value(const char* choices_utf8, const char* input_utf8,
                                                  char* out_buf, int32_t out_cap);
ALG_API int32_t ALG_CALL alg_prop_choice_to_label(const char* choices_utf8, const char* input_utf8,
                                                  char* out_buf, int32_t out_cap);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* ALGUI_REFLECT_H */
