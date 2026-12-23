/* AlGUI 扩展控件 · 注册扩展类 */
#ifndef ALGUI_CONTROLS_H
#define ALGUI_CONTROLS_H

#include <algui/algui.h>

#ifdef __cplusplus
extern "C" {
#endif

/* algui_extras_register 全部注册成功时返回的类数量。 */

#define ALGUI_EXTRAS_CLASS_COUNT 72

/* 注册全部扩展控件类；返回注册成功的个数（引擎销毁前调用一次即可） */
ALG_API int32_t ALG_CALL algui_extras_register(alg_engine engine);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* ALGUI_CONTROLS_H */
