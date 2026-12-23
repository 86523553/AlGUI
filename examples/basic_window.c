#include <algui/algui.h>

#include <stdio.h>
#include <string.h>

struct app {
    alg_widget label;
    int clicks;
};

static void ALG_CALL clicked(alg_widget button, void* user) {
    struct app* app = user;
    (void)button;
    ++app->clicks;
    alg_widget_set_text(app->label, "Button clicked");
}

int main(int argc, char** argv) {
    const int self_test = argc > 1 && strcmp(argv[1], "--self-test") == 0;
    const alg_engine_desc engine_desc = {sizeof(alg_engine_desc), NULL, 16};
    const alg_window_desc window_desc = {
        sizeof(alg_window_desc), "AlGUI basic window", 320, 200, ALG_WINDOW_RESIZABLE, 0,
    };
    const alg_rect label_rect = {24, 24, 260, 28};
    const alg_rect button_rect = {24, 64, 128, 38};
    const alg_engine engine = alg_engine_create(&engine_desc);
    if (!engine) {
        fprintf(stderr, "Engine: %s\n", alg_last_error(0));
        return 1;
    }

    int status = 1;
    const alg_window window = alg_window_create(engine, &window_desc);
    const alg_widget parent = window ? alg_window_root(window) : 0;
    struct app state = {0, 0};
    if (parent) {
        const alg_color bg = {248, 249, 251, 255};
        alg_window_set_background_color(window, bg);
        state.label = alg_label_create(parent, &label_rect, "Hello from AlGUI");
        const alg_widget button = alg_button_create(parent, &button_rect, "Click me");
        if (state.label && button) {
            alg_widget_on_click(button, clicked, &state);
            if (self_test) {
                const char* output = argc > 2 ? argv[2] : "algui-basic.png";
                alg_window_inject_mouse(window, 0, 48, 80);
                alg_window_inject_mouse(window, 1, 48, 80);
                alg_window_inject_mouse(window, 2, 48, 80);
                const int rendered = alg_window_render_to_png(window, output, 320, 200);
                status = state.clicks == 1 && rendered ? 0 : 1;
                printf("AlGUI C API: callbacks=%d rendered=%d\n", state.clicks, rendered);
            } else {
                alg_window_show(window);
                status = alg_run(engine);
            }
        }
    }
    if (status != 0) {
        fprintf(stderr, "AlGUI: %s\n", alg_last_error(engine));
    }
    alg_engine_destroy(engine);
    return status;
}
