#ifndef ALGUI_MDI_H
#define ALGUI_MDI_H

#include <algui/algui.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ALGUI_CLASS_MDI_WORKSPACE "algui.mdi_workspace"
#define ALGUI_CLASS_MDI_CHILD     "algui.mdi_child"

/* Color styles (may be set on the workspace to theme all children, or on an
   individual child frame to override). Unset tokens fall back to classic blue. */
#define ALGUI_STYLE_MDI_BORDER_ACTIVE       "mdi-border-active"
#define ALGUI_STYLE_MDI_BORDER_INACTIVE     "mdi-border-inactive"
#define ALGUI_STYLE_MDI_FRAME_BG            "mdi-frame-bg"
#define ALGUI_STYLE_MDI_TITLE_ACTIVE        "mdi-title-active"
#define ALGUI_STYLE_MDI_TITLE_INACTIVE      "mdi-title-inactive"
#define ALGUI_STYLE_MDI_TITLE_TEXT          "mdi-title-text"
#define ALGUI_STYLE_MDI_TITLE_TEXT_INACTIVE "mdi-title-text-inactive"
#define ALGUI_STYLE_MDI_BUTTON_HOVER        "mdi-button-hover"
#define ALGUI_STYLE_MDI_CLOSE_HOVER         "mdi-close-hover"
/* 非 0 时允许 MDI 子窗部分拖出工作区边缘（保留标题栏可抓回），超出部分连同原生客户区被硬裁剪。 */
#define ALGUI_STYLE_MDI_ALLOW_OVERFLOW      "mdi-allow-overflow"

/* Coordinates in normal_rect are relative to the workspace. Child and content handles
   belong to the workspace. Closing a document destroys its full widget subtree. */
ALG_API alg_widget ALG_CALL algui_mdi_create(alg_widget parent, const alg_rect* rect);
ALG_API alg_widget ALG_CALL algui_mdi_add_child(alg_widget workspace, const char* title_utf8,
                                                const alg_rect* normal_rect);
/* Put any widget in the content host. One immediate child fills it. For compound
   documents a row, splitter or other layout can serve as that child. */
ALG_API alg_widget ALG_CALL algui_mdi_content(alg_widget child);
ALG_API alg_widget ALG_CALL algui_mdi_active(alg_widget workspace);
ALG_API void ALG_CALL algui_mdi_activate(alg_widget child);
ALG_API void ALG_CALL algui_mdi_set_maximized(alg_widget child, int32_t maximized);
ALG_API int32_t ALG_CALL algui_mdi_is_maximized(alg_widget child);
ALG_API void ALG_CALL algui_mdi_close(alg_widget child);

/* 在指定 MDI 子窗内部署跨平台原生客户区（幂等：重复调用返回同一个 alg_native_host 控件）。
   部署后，业务既可通过 algui_mdi_native_client_handle 取平台原生父句柄往里自由建原生窗口/控件树
   （如窗体设计器画布、Qt/wx/Win32 子窗），也可对其调用 alg_native_host_attach /
   alg_native_host_set_adapter 接入已有外部窗口或第三方框架；且严格受限于 MDI 客户区视口与遮挡。 */
ALG_API alg_widget       ALG_CALL algui_mdi_deploy_native_client(alg_widget child);
/* 取得 MDI 子窗已部署的原生客户区宿主控件（未部署返回 NULL）。 */
ALG_API alg_widget       ALG_CALL algui_mdi_native_host(alg_widget child);
/* 便捷入口：直接取得 MDI 子窗原生客户区的跨平台原生句柄（未部署返回 kind == ALG_NATIVE_NONE）。 */
ALG_API alg_native_handle ALG_CALL algui_mdi_native_client_handle(alg_widget child);

#ifdef __cplusplus
}
#endif
#endif
