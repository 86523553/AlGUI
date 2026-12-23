#include "scene_content.hpp"
#include <algui/algui_controls.h>

alg_mobile_scene* scene_create(int width, int height, float scale) {
    auto* s = make_content();
    if (!s) return nullptr;
    s->engine = alg_engine_create(nullptr);
    const alg_window_desc desc{sizeof(alg_window_desc), "AlGUI", 320, 480,
                               ALG_WINDOW_FRAMELESS | ALG_WINDOW_TOUCH_INPUT, 0};
    if (s->engine && algui_extras_register(s->engine) == ALGUI_EXTRAS_CLASS_COUNT)
        s->window = alg_window_create(s->engine, &desc);
    if (!s->window || !s->populate() || !scene_resize(s, width, height, scale)) {
        scene_destroy(s);
        return nullptr;
    }
    alg_window_show(s->window);
    return s;
}

int scene_resize(alg_mobile_scene* s, int width, int height, float scale) {
    if (!s || !alg_host_resize(s->window, width, height, scale)) return 0;
    scene_cancel(s);
    s->width = width;
    s->height = height;
    s->layout(width / scale, height / scale);
    return 1;
}

int scene_pointer(alg_mobile_scene* s, const alg_pointer_event* event) {
    if (!s || !event) return 0;
    const int handled = alg_window_inject_pointer(s->window, event);
    if (handled && event->phase == ALG_POINTER_UP) s->editor.sync(s->window, true);
    return handled;
}
bool scene_editor_state(alg_mobile_scene* s, SceneEditorState& state) {
    s->editor.sync(s->window);
    return s->editor.take(state);
}
bool scene_edit(alg_mobile_scene* s, const SceneEdit& edit) {
    s->editor.apply(s->window, edit);
    s->editor.sync(s->window, false, &edit);
    return true;
}
void scene_cancel(alg_mobile_scene* s) {
    if (s) alg_window_cancel_contacts(s->window);
}
int scene_back(alg_mobile_scene*) { return 0; }
int scene_wake_fd(alg_mobile_scene* s) {
    alg_wait_source source{};
    return s && alg_engine_wait_sources(s->engine, &source, 1) == 1 ? int(source.value) : -1;
}
int scene_step(alg_mobile_scene* s, alg_host_frame* frame) {
    int32_t wait = -1;
    if (!s || !frame || alg_engine_pump(s->engine, &wait) != 1 ||
        !alg_host_get_frame(s->window, frame) || frame->width_px != s->width ||
        frame->height_px != s->height) return -2;
    return wait;
}
void scene_destroy(alg_mobile_scene* s) {
    if (!s) return;
    if (s->engine) alg_engine_destroy(s->engine);
    delete s;
}
