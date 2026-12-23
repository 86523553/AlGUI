/* 系统剪贴板和文件拖入。以下调用与回调均在 UI 线程上执行。 */
#ifndef ALGUI_TRANSFER_H
#define ALGUI_TRANSFER_H

#include <algui/algui.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ALG_MIME_TEXT  "text/plain"
#define ALG_MIME_HTML  "text/html"
#define ALG_MIME_RTF   "text/rtf"
#define ALG_MIME_PNG   "image/png"
#define ALG_MIME_DIB   "image/x-dib"
#define ALG_MIME_FILES "application/x-algui-files"

/* TEXT/HTML 为 UTF-8 文本和 HTML 片段，RTF 为原始 RTF 流，均不含末尾 NUL。
 * PNG 为完整文件，DIB 为无文件头的位图。FILES 为逐个以 NUL 结尾的 UTF-8
 * 绝对路径（最后一个也有 NUL），映射系统文件列表。其它 MIME 按二进制传输。 */
/* 每项须填 sizeof(alg_clipboard_item)。单项接受更大的结构体，多项要求每项尺寸
   与库一致，以便按固定步长查找下一项。 */
typedef struct alg_clipboard_item {
    uint32_t struct_size;
    const char* mime;
    const void* data;
    int32_t size;
} alg_clipboard_item;

/* 一次性替换所有格式。返回 1 表示成功，返回后可立即释放输入数据。
 * 同一 MIME 只传一次，最多 64 种，总数据量上限 128 MiB。 */
ALG_API int32_t ALG_CALL alg_clipboard_set_data(alg_window window,
    const alg_clipboard_item* items, int32_t count);
/* buf 为 NULL 时查询字节数。否则写入完整内容并返回写入字节数，不附加 NUL。
 * 格式不存在、读取失败或缓冲不足时返回 0，缓冲区不变。 */
ALG_API int32_t ALG_CALL alg_clipboard_get_data(alg_window window, const char* mime,
    void* buf, int32_t cap);

/* 路径仅在回调期间有效。x、y 为原生客户区内的逻辑坐标，含自绘标题栏。 */
typedef void (ALG_CALL *alg_drop_files_fn)(alg_window window, const char* const* paths_utf8,
    int32_t count, float x, float y, void* user);
/* 传 NULL 取消接收。返回 1 表示已设置。 */
ALG_API int32_t ALG_CALL alg_window_set_drop_files_handler(alg_window window,
    alg_drop_files_fn fn, void* user);

#ifdef __cplusplus
}
#endif
#endif
