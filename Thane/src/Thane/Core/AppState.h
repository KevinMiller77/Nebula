#pragma once

#include <string>
#include <vector>

#include <Actions/ActionSet.h>
#include <Core/Layer.h>
#include <Core/Ref.h>
#include <Math/Math.h>

namespace Thane {
    class AppState : public Layer {
    public:
        AppState(const std::string& name = "AppState") : Layer(name) {}

        virtual void OnDraw(const Vec2f& screenSize) {}

        void Close();

        bool PausesBelow = false;
        bool HidesBelow = false;

        ActionBlocks Blocks = ActionBlocks::Everything;
        std::vector<Ref<ActionSet>> ActionSets;
    };
}
