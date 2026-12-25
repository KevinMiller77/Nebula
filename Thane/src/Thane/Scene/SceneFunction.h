#pragma once

#include <functional>
#include <string>

namespace Thane {
    class Scene;

    struct SceneFunction {
        std::string Name;
        std::function<void(Scene&)> Build;
    };
}
