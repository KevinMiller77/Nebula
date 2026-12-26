#pragma once

#include <fourwilds_common.h>

namespace Exit {
    struct Goal {
        std::string Scene;
        std::string EntryPoint;
    };

    class Leave : public Thane::NativeScript {
    protected:
        void OnOverlapBegin(const Thane::Contact2D& contact) override;
    };
}
