#pragma once

#include <string>
#include <vector>

#include <Asset/Asset.h>
#include "ActionInput.h"
#include "ActionWhen.h"

namespace Thane {
    struct Action {
        Action(const std::string& name, const std::vector<ActionInput>& inputs = {}, const ActionWhen& when = {})
            : Name(name), Inputs(inputs), When(when) {}
        Action(const std::string& name, ActionKind kind, const std::vector<ActionInput>& inputs = {}, const ActionWhen& when = {})
            : Name(name), Kind(kind), Inputs(inputs), When(when) {}

        std::string Name;
        ActionKind Kind = ActionKind::Button;

        std::vector<ActionInput> Inputs;
        ActionWhen When;
    };

    enum class ActionBlocks { SameInputs, Everything, Nothing };

    class ActionSet : public Asset {
    public:
        static constexpr const char* TypeName = "ActionSet";
        const char* GetTypeName() const override { return TypeName; }

        void Add(const Action& action);
        const std::vector<Action>& GetActions() const { return m_Actions; }

        void SetBlocks(ActionBlocks blocks);
        ActionBlocks GetBlocks() const { return m_Blocks; }

        std::vector<std::string> FindProblems() const;

        void Serialize(YAML::Node& data) const override;
        bool Deserialize(const YAML::Node& data, uint32_t version) override;

    private:
        ActionBlocks m_Blocks = ActionBlocks::SameInputs;
        std::vector<Action> m_Actions;
    };
}
