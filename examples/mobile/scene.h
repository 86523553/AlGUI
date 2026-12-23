#pragma once
#include <algui/algui.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct alg_mobile_scene alg_mobile_scene;
alg_mobile_scene* scene_create(int width_px, int height_px, float scale);
int scene_resize(alg_mobile_scene* scene, int width_px, int height_px, float scale);
int scene_pointer(alg_mobile_scene* scene, const alg_pointer_event* event);
int scene_wake_fd(alg_mobile_scene* scene);
void scene_cancel(alg_mobile_scene* scene);
/* Return zero to let the system handle Back. */
int scene_back(alg_mobile_scene* scene);
/* The pixels are borrowed until the next step, resize or destruction.
   A null pixel buffer keeps the last displayed frame unchanged.
   Return -2 on failure or quit, -1 for idle, or the next deadline in ms. */
int scene_step(alg_mobile_scene* scene, alg_host_frame* frame);
void scene_destroy(alg_mobile_scene* scene);

#ifdef __cplusplus
}
#endif
