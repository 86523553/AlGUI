#include "../scene_editor.hpp"

#include <android/bitmap.h>
#include <android/input.h>
#include <jni.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>

namespace {
// One owner per View. Java creates, draws and releases it on the UI thread.
struct Host {
    alg_mobile_scene* scene;
    int width, height;
    uint64_t serial = 0;
    bool copied = false;
    bool mouse_down = false;
    std::unique_ptr<uint8_t[]> previous;
};

Host* host(jlong handle) { return reinterpret_cast<Host*>(handle); }

bool unchanged(const uint8_t* src, int stride, const uint8_t* previous, int width, int height) {
    for (int row = 0; row < height; ++row)
        if (std::memcmp(src + row * stride, previous + row * stride, width * 4)) return false;
    return true;
}

bool copy_tile(JNIEnv* env, jobject bitmap, int width, int height,
               const uint8_t* src, int stride, uint8_t* previous) {
    AndroidBitmapInfo info{};
    if (AndroidBitmap_getInfo(env, bitmap, &info) != ANDROID_BITMAP_RESULT_SUCCESS ||
        info.format != ANDROID_BITMAP_FORMAT_RGBA_8888 || info.width != uint32_t(width) ||
        info.height != uint32_t(height) || info.stride < info.width * 4) return false;
    void* pixels = nullptr;
    if (AndroidBitmap_lockPixels(env, bitmap, &pixels) != ANDROID_BITMAP_RESULT_SUCCESS) return false;
    // Both buffers use premultiplied alpha. Android's ARGB_8888 bitmap stores RGBA bytes.
    for (uint32_t y = 0; y < info.height; ++y) {
        auto* out = static_cast<uint8_t*>(pixels) + size_t(y) * info.stride;
        const auto* in = src + size_t(y) * stride;
        if (previous) std::memcpy(previous + size_t(y) * stride, in, width * 4);
        for (uint32_t x = 0; x < info.width; ++x, in += 4, out += 4) {
            out[0] = in[2];
            out[1] = in[1];
            out[2] = in[0];
            out[3] = in[3];
        }
    }
    return AndroidBitmap_unlockPixels(env, bitmap) == ANDROID_BITMAP_RESULT_SUCCESS;
}

bool copy_frame(JNIEnv* env, jobjectArray tiles, int edge, Host& view, const alg_host_frame& frame) {
    if (!tiles || edge < 1 || edge > 16384) return false;
    const int columns = (view.width + edge - 1) / edge;
    const int rows = (view.height + edge - 1) / edge;
    if (env->GetArrayLength(tiles) != columns * rows) return false;

    const int stride = frame.stride_bytes;
    if (!view.copied)
        view.previous.reset(new (std::nothrow) uint8_t[size_t(view.height) * stride]);
    const bool full = !view.copied || frame.serial != view.serial + 1;
    const auto& dirty = frame.dirty_px;
    for (int y = 0; y < view.height; y += edge) {
        const int h = std::min(edge, view.height - y);
        if (!full && (y >= dirty.y + dirty.h || y + h <= dirty.y)) continue;
        for (int x = 0; x < view.width; x += edge) {
            const int w = std::min(edge, view.width - x);
            if (!full && (x >= dirty.x + dirty.w || x + w <= dirty.x)) continue;
            const auto offset = size_t(y) * stride + x * 4;
            const auto* src = frame.bgra + offset;
            auto* previous = view.previous ? view.previous.get() + offset : nullptr;
            // Compare before locking. Unlocking even an untouched Bitmap tells
            // Android to refresh its texture. Without a cache, copy every dirty tile.
            if (view.copied && previous && unchanged(src, stride, previous, w, h)) continue;
            jobject bitmap = env->GetObjectArrayElement(tiles, (y / edge) * columns + x / edge);
            if (!bitmap) return false;
            const bool ok = copy_tile(env, bitmap, w, h, src, stride, previous);
            env->DeleteLocalRef(bitmap);
            if (!ok) return false;
        }
    }
    return true;
}
} // namespace

extern "C" JNIEXPORT jlong JNICALL
Java_org_alongscode_algui_demo_MainActivity_create(JNIEnv*, jclass, jint w, jint h, jfloat density) {
    auto* view = new (std::nothrow) Host{nullptr, w, h};
    if (!view) return 0;
    view->scene = scene_create(w, h, density);
    if (!view->scene) {
        delete view;
        return 0;
    }
    return reinterpret_cast<jlong>(view);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_org_alongscode_algui_demo_MainActivity_resize(JNIEnv*, jclass, jlong handle, jint w, jint h,
                                                 jfloat density) {
    auto& view = *host(handle);
    if (!scene_resize(view.scene, w, h, density)) return JNI_FALSE;
    view.width = w;
    view.height = h;
    view.previous.reset();
    view.copied = false;
    return JNI_TRUE;
}

extern "C" JNIEXPORT void JNICALL
Java_org_alongscode_algui_demo_MainActivity_pointer(JNIEnv*, jclass, jlong handle, jint tool,
                                                  jint action, jint id, jfloat x, jfloat y,
                                                  jfloat pressure, jint buttons, jlong time) {
    alg_pointer_event sample{};
    sample.struct_size = sizeof sample;
    sample.device = tool == AMOTION_EVENT_TOOL_TYPE_MOUSE ? ALG_POINTER_MOUSE :
                    tool == AMOTION_EVENT_TOOL_TYPE_STYLUS || tool == AMOTION_EVENT_TOOL_TYPE_ERASER
                        ? ALG_POINTER_PEN : ALG_POINTER_TOUCH;
    switch (action) {
        case AMOTION_EVENT_ACTION_DOWN:
        case AMOTION_EVENT_ACTION_POINTER_DOWN: sample.phase = ALG_POINTER_DOWN; break;
        case AMOTION_EVENT_ACTION_UP:
        case AMOTION_EVENT_ACTION_POINTER_UP: sample.phase = ALG_POINTER_UP; break;
        case AMOTION_EVENT_ACTION_MOVE: sample.phase = ALG_POINTER_MOVE; break;
        default: return;
    }
    sample.pointer_id = static_cast<uint32_t>(id);
    sample.x = x;
    sample.y = y;
    sample.pressure = std::clamp(pressure, 0.f, 1.f);
    if (buttons & AMOTION_EVENT_BUTTON_PRIMARY) sample.buttons |= ALG_MOUSE_BUTTON_LEFT;
    if (buttons & AMOTION_EVENT_BUTTON_SECONDARY) sample.buttons |= ALG_MOUSE_BUTTON_RIGHT;
    if (buttons & AMOTION_EVENT_BUTTON_TERTIARY) sample.buttons |= ALG_MOUSE_BUTTON_MIDDLE;
    sample.timestamp_ms = static_cast<uint64_t>(time);
    auto& view = *host(handle);
    if (scene_pointer(view.scene, &sample) && sample.device == ALG_POINTER_MOUSE &&
        sample.phase != ALG_POINTER_MOVE)
        view.mouse_down = sample.phase == ALG_POINTER_DOWN;
}

extern "C" JNIEXPORT void JNICALL
Java_org_alongscode_algui_demo_MainActivity_cancel(JNIEnv*, jclass, jlong handle) {
    auto& view = *host(handle);
    if (view.mouse_down) {
        // Mouse capture is separate from the touch and pen contacts.
        alg_pointer_event sample{};
        sample.struct_size = sizeof sample;
        sample.device = ALG_POINTER_MOUSE;
        sample.phase = ALG_POINTER_CANCEL;
        scene_pointer(view.scene, &sample);
        view.mouse_down = false;
    }
    scene_cancel(view.scene);
}

extern "C" JNIEXPORT jint JNICALL
Java_org_alongscode_algui_demo_MainActivity_wakeFd(JNIEnv*, jclass, jlong handle) {
    return scene_wake_fd(host(handle)->scene);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_org_alongscode_algui_demo_MainActivity_back(JNIEnv*, jclass, jlong handle) {
    return handle && scene_back(host(handle)->scene);
}

// Pass standard UTF-8, including supplementary characters. JNI's *UTFChars
// functions use modified UTF-8 and split surrogate pairs.
extern "C" JNIEXPORT jbyteArray JNICALL
Java_org_alongscode_algui_demo_MainActivity_editor(JNIEnv* env, jclass, jlong handle, jintArray state) {
    SceneEditorState s;
    if (!handle || !state || env->GetArrayLength(state) < 6 ||
        !scene_editor_state(host(handle)->scene, s)) return nullptr;
    const jint fields[] = {s.focus, s.flags, s.anchor, s.caret, s.ack, s.show};
    env->SetIntArrayRegion(state, 0, 6, fields);
    const auto size = static_cast<jsize>(s.text.size());
    auto bytes = env->NewByteArray(size);
    if (bytes && size)
        env->SetByteArrayRegion(bytes, 0, size, reinterpret_cast<const jbyte*>(s.text.data()));
    return bytes;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_org_alongscode_algui_demo_MainActivity_edit(JNIEnv* env, jclass, jlong handle, jint focus,
        jint sequence, jint op, jint start, jint end, jint anchor, jint caret, jbyteArray text) {
    if (!handle || !focus) return JNI_FALSE;
    SceneEdit edit{focus, sequence, op, start, end, anchor, caret, {}};
    if (op == SceneEdit::Key) {
        switch (start) {
        case AKEYCODE_ENTER: edit.start = ALG_KEY_ENTER; break;
        case AKEYCODE_DEL: edit.start = ALG_KEY_BACKSPACE; break;
        case AKEYCODE_FORWARD_DEL: edit.start = ALG_KEY_DELETE; break;
        case AKEYCODE_DPAD_LEFT: edit.start = ALG_KEY_LEFT; break;
        case AKEYCODE_DPAD_RIGHT: edit.start = ALG_KEY_RIGHT; break;
        case AKEYCODE_DPAD_UP: edit.start = ALG_KEY_UP; break;
        case AKEYCODE_DPAD_DOWN: edit.start = ALG_KEY_DOWN; break;
        case AKEYCODE_MOVE_HOME: edit.start = ALG_KEY_HOME; break;
        case AKEYCODE_MOVE_END: edit.start = ALG_KEY_END; break;
        default: return JNI_FALSE;
        }
    }
    if (text) {
        const auto size = env->GetArrayLength(text);
        edit.text.resize(size);
        if (size) env->GetByteArrayRegion(text, 0, size, reinterpret_cast<jbyte*>(edit.text.data()));
        if (env->ExceptionCheck()) return JNI_FALSE;
    }
    return scene_edit(host(handle)->scene, edit);
}

extern "C" JNIEXPORT jint JNICALL
Java_org_alongscode_algui_demo_MainActivity_step(JNIEnv* env, jclass, jlong handle, jobjectArray tiles, jint edge) {
    auto& view = *host(handle);
    alg_host_frame frame{};
    const int wait = scene_step(view.scene, &frame);
    if (wait >= -1 && frame.bgra && (!view.copied || view.serial != frame.serial)) {
        if (frame.width_px != view.width || frame.height_px != view.height) return -2;
        if (!copy_frame(env, tiles, edge, view, frame)) return -2;
        view.serial = frame.serial;
        view.copied = true;
    }
    return wait;
}

extern "C" JNIEXPORT void JNICALL
Java_org_alongscode_algui_demo_MainActivity_destroy(JNIEnv*, jclass, jlong handle) {
    auto* view = host(handle);
    scene_destroy(view->scene);
    delete view;
}
