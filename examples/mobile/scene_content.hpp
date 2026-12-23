#pragma once

#include "scene.h"
#include "scene_editor.hpp"

struct alg_mobile_scene {
    alg_engine engine{};
    alg_window window{};
    SceneEditor editor;
    int width{}, height{};
    virtual ~alg_mobile_scene() = default;
    virtual bool populate() = 0;
    virtual void layout(float w, float h) = 0;
};

// Each application links one content factory.
alg_mobile_scene* make_content();
