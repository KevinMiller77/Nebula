#include "PersistentComponent.h"

#include <algorithm>

#include <yaml-cpp/yaml.h>

#include <Core/ThaneCommon.h>
#include <Scene/ComponentTypes.h>
#include <Storage/FieldsYAML.h>
#include <Utils/Logging.h>
#include <Utils/TextYAML.h>

namespace Thane {
    Str( Name        );
    Str( Reach       );
    Str( Lifetime    );
    Str( BuiltIn     );

    Str( Keep        );
    Str( Forget      );
    Str( Values      );

    LogStr( NoNameList, "expected a list of component names" );

    template<typename T>
    static void LoadField(const YAML::Node& data, const char* name, const std::string& entity, T& value) {
        LoadedFieldScope place(entity, name);
        if (data[name])
            LoadValue(data[name], value);
    }

    static std::vector<std::string> ReadComponents(const YAML::Node& saved) {
        std::vector<std::string> names;
        for (const YAML::Node& component : saved)
            names.push_back(ReadText(component));

        if (!saved.IsSequence() || std::count(names.begin(), names.end(), "") > 0)
            throw YAML::RepresentationException(saved.Mark(), LogStr::NoNameList);

        return names;
    }

    bool PersistentComponent::Keeps(const std::string& component) const {
        bool isChosen = m_Chosen.count(component) > 0;
        return m_Choice == Choice::Keep ? isChosen : m_Choice != Choice::Nothing && !isChosen;
    }

    bool PersistentComponent::CanChoose(Choice choice, const std::string& entity) const {
        if (m_Choice == Choice::Everything || m_Choice == choice)
            return true;

        LOG_ERR("[Storage] %s has more than one of Keep, Forget and ForgetComponents, so only the first one counts\n", entity.c_str());
        return false;
    }

    void PersistentComponent::Choose(Choice choice, const std::vector<ChosenType>& types) {
        if (!CanChoose(choice, Name))
            return;

        m_Choice = choice;
        for (const ChosenType& chosen : types) {
            if (const ComponentType* type = ComponentTypes::Find(chosen.ID))
                m_Chosen.insert(type->Name);
            else if (choice == Choice::Forget)
                m_ForgottenUnregistered.insert(chosen.ID);
            else
                LOG_ERR("[Storage] %s can't keep the component %s, because it isn't registered\n", Name.c_str(), chosen.TypeName.c_str());
        }
    }

    void PersistentComponent::Save(YAML::Node& data) const {
        if (!Name.empty())
            data[Str::Name] = Name;
        data[Str::Reach] = SaveValue(Reach);
        data[Str::Lifetime] = SaveValue(Lifetime);
        if (m_BuiltIn)
            data[Str::BuiltIn] = *m_BuiltIn;

        if (m_Choice != Choice::Everything)
            data[m_Choice == Choice::Forget ? Str::Forget : Str::Keep] = std::vector<std::string>(m_Chosen.begin(), m_Chosen.end());

        if (!m_Values.IsEmpty())
            data[Str::Values] = m_Values.Save();
    }

    void PersistentComponent::Load(const YAML::Node& data, const std::string& entity) {
        *this = PersistentComponent();
        Name = ReadText(data[Str::Name]);

        LoadField(data, Str::Reach, entity, Reach);
        LoadField(data, Str::Lifetime, entity, Lifetime);
        if (data[Str::BuiltIn])
            m_BuiltIn = ReadText(data[Str::BuiltIn]);

        m_Values = Variables::Load(data[Str::Values]);

        for (Choice choice : { Choice::Keep, Choice::Forget }) {
            const YAML::Node chosen = data[choice == Choice::Keep ? Str::Keep : Str::Forget];
            if (!chosen || !CanChoose(choice, entity))
                continue;

            std::vector<std::string> names = ReadComponents(chosen);
            m_Choice = choice;
            m_Chosen.insert(names.begin(), names.end());
        }
    }
}
