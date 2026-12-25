#pragma once

#include <optional>
#include <string>
#include <vector>

#include <Core/Ref.h>
#include <Events/InputCodes.h>
#include <Graphics/Texture.h>
#include "PromptSet.h"

namespace Thane {
    class InputPrompts {
    public:
        static std::optional<Vec2i> GetPictureSize(const InputCode& input);
        static Ref<Texture2D> GetPicture(const InputCode& input);
        static std::string GetText(const InputCode& input);

        static std::vector<InputCode> GetInputs(const std::string& action);
        static Ref<Texture2D> GetPicture(const std::string& action);
        static std::string GetText(const std::string& action);

        static std::optional<std::vector<InputCode>> FindInputs(const std::string& inputOrAction);
        static std::string FindSimilarName(const std::string& inputOrAction, const std::vector<std::string>& actions);

        static std::vector<Ref<PromptSet>> GetPromptSets(InputCode::DeviceKind device);

        static void SetGamepadKind(std::optional<GamepadKind> kind);
        static GamepadKind GetGamepadKind();
    };
}
