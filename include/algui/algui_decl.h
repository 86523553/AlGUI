/* AlGUI 声明式 UI 公共 C ABI（纯 C，零 C++ / 平台类型）
 *
 *  底层为 C++20 实现（JSON 文档 + CSS 样式表 + 素材表），通过纯 C ABI 稳定
 *  导出到静态库与动态库（DLL / .so）。C++ 业务代码可直接使用配套的
 *  header-only 链式封装 <algui/algui_decl.hpp>。 */
#ifndef ALGUI_DECL_H
#define ALGUI_DECL_H

#include <algui/algui.h>

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct alg_decl_doc alg_decl_doc;

typedef void (ALG_CALL *alg_decl_command_fn)(alg_widget widget, const char* command_utf8,
                                             const char* id_utf8, void* user);

/* 从 JSON 文本构建控件树并应用内嵌样式表。
 * parent 可传根容器（alg_window_root(win)）或任意容器控件句柄。
 * 即使 JSON/CSS 有错误也返回非 NULL 文档对象以便读取 diagnostics，调用方需
 * 用 alg_decl_destroy 释放；仅在参数为空或内存不足时返回 NULL。 */
ALG_API alg_decl_doc* ALG_CALL alg_decl_build(alg_engine engine, alg_widget parent,
                                              const char* json_utf8);
ALG_API void          ALG_CALL alg_decl_destroy(alg_decl_doc* doc);

ALG_API int32_t       ALG_CALL alg_decl_ok(const alg_decl_doc* doc);
ALG_API int32_t       ALG_CALL alg_decl_error_count(const alg_decl_doc* doc);
ALG_API int32_t       ALG_CALL alg_decl_warning_count(const alg_decl_doc* doc);
ALG_API const char*   ALG_CALL alg_decl_diagnostics(const alg_decl_doc* doc);

ALG_API alg_widget   ALG_CALL alg_decl_root(const alg_decl_doc* doc);
ALG_API alg_widget   ALG_CALL alg_decl_find(const alg_decl_doc* doc, const char* id_utf8);
ALG_API const char*   ALG_CALL alg_decl_type(const alg_decl_doc* doc, const char* id_utf8);
ALG_API const char*   ALG_CALL alg_decl_command(const alg_decl_doc* doc, const char* id_utf8);
ALG_API int32_t       ALG_CALL alg_decl_node_count(const alg_decl_doc* doc);

/* 用新的 CSS 文本重新求值并差量应用样式（在线换肤，不重建控件）。
 * 成功返回发生实际变化的属性条数（>= 0）；CSS 存在解析错误时返回 -1，
 * 详细诊断可通过 alg_decl_diagnostics 获取。 */
ALG_API int32_t       ALG_CALL alg_decl_reapply_css(alg_decl_doc* doc, const char* css_utf8);

/* 为文档内所有带非空 "command" 属性的节点绑定点击命令路由回调；
 * 传 fn == NULL 可解绑。返回已绑定的节点数。 */
ALG_API int32_t       ALG_CALL alg_decl_bind_commands(alg_decl_doc* doc,
                                                      alg_decl_command_fn fn, void* user);

#ifdef __cplusplus
}
#endif

#endif /* ALGUI_DECL_H */
