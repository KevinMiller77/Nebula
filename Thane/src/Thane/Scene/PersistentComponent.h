#pragma once

#include <optional>
#include <set>
#include <string>
#include <vector>

#include <entt/entt.hpp>

#include <Storage/Storage.h>
#include <Storage/Variables.h>

namespace YAML {
    class Node;
}

namespace Thane {
    class PersistentComponent {
    public:
        PersistentComponent() = default;
        explicit PersistentComponent(const std::string& name, Thane::Reach reach = Thane::Reach::ThisScene, Thane::Lifetime lifetime = Thane::Lifetime::Playthrough)
            : Name(name), Reach(reach), Lifetime(lifetime) {}

        template<typename... T>
        PersistentComponent& Keep() {
            Choose(Choice::Keep, { { entt::type_info<T>::id(), std::string(entt::type_info<T>::name()) }... });
            return *this;
        }

        template<typename... T>
        PersistentComponent& Forget() {
            Choose(Choice::Forget, { { entt::type_info<T>::id(), std::string(entt::type_info<T>::name()) }... });
            return *this;
        }

        PersistentComponent& ForgetComponents() {
            Choose(Choice::Nothing, {});
            return *this;
        }

        bool Keeps(const std::string& component) const;
        bool ForgetsUnregistered(entt::id_type component) const { return m_ForgottenUnregistered.count(component) > 0; }
        bool KeepsUnlisted() const { return m_Choice == Choice::Everything || m_Choice == Choice::Forget; }

        Variables& GetValues() { return m_Values; }

        void Save(YAML::Node& data) const;
        void Load(const YAML::Node& data, const std::string& entity);

        StorageHome GetHome() const { return { Reach, Lifetime }; }

        std::string Name;
        Thane::Reach Reach = Thane::Reach::ThisScene;
        Thane::Lifetime Lifetime = Thane::Lifetime::Playthrough;

    private:
        enum class Choice { Everything, Nothing, Keep, Forget };

        struct ChosenType {
            entt::id_type ID;
            std::string TypeName;
        };

        void Choose(Choice choice, const std::vector<ChosenType>& types);
        bool CanChoose(Choice choice, const std::string& entity) const;

        Choice m_Choice = Choice::Everything;
        std::set<std::string> m_Chosen;
        std::set<entt::id_type> m_ForgottenUnregistered;

        Variables m_Values;

        std::optional<std::string> m_BuiltIn;

        friend class RememberedEntities;
    };
}
