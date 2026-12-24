#pragma once

#include <string>
#include <vector>

#include <Core/Ref.h>
#include <Events/InputCodes.h>
#include <Graphics/Texture.h>
#include "PromptSet.h"

namespace Thane {
    class InputPrompts {
    public:
        static Ref<Texture2D> GetPicture(const InputCode& input);
        static std::string GetText(const InputCode& input);

        static std::vector<InputCode> GetInputs(const std::string& action);
        static Ref<Texture2D> GetPicture(const std::string& action);
        static std::string GetText(const std::string& action);

        static Ref<PromptSet> GetPromptSet(InputCode::DeviceKind device);

        static void SetGamepadKind(GamepadKind kind);
        static GamepadKind GetGamepadKind();
    };
}
