#include "Storage.h"

#include <Core/ThaneCommon.h>
#include <Utils/Logging.h>

namespace Thane {
    Str( Values );
    Str( Parts  );

    struct LifetimeStorages {
        Storage& GetScene(const std::string& name) {
            Scope<Storage>& scene = Scenes[name];
            if (!scene)
                scene = Scope<Storage>(new Storage());

            return *scene;
        }

        Storage EveryScene;
        std::map<std::string, Scope<Storage>> Scenes;
    };

    static std::map<Lifetime, LifetimeStorages> s_Storages;

    static bool IsMapOrNothing(const YAML::Node& node) {
        return !node || node.IsNull() || node.IsMap();
    }

    Storage& Storage::Get(Lifetime lifetime) {
        return s_Storages[lifetime].EveryScene;
    }

    Storage& Storage::GetForScene(const std::string& scene, Lifetime lifetime) {
        return s_Storages[lifetime].GetScene(scene);
    }

    void Storage::Reset(Lifetime lifetime) {
        LifetimeStorages& storages = s_Storages[lifetime];
        storages.EveryScene.Reset();
        for (auto& [name, scene] : storages.Scenes)
            scene->Reset();
    }

    void Storage::Shutdown() {
        s_Storages.clear();
    }

    // A loaded part waits as data until the game asks for it
    void Storage::LoadUnclaimedData(Part& part) {
        auto data = m_UnclaimedData.find(part.Name);
        if (data == m_UnclaimedData.end())
            return;

        try {
            part.Load(part.Object.get(), data->second);
        } catch (const YAML::Exception& error) {
            LOG_ERR("[Storage] The part %s is broken, so it starts empty: %s\n", part.Name.c_str(), error.what());
        }

        m_UnclaimedData.erase(data);
    }

    // Scripts may hold a part, so each one stays where it is
    void Storage::Reset() {
        m_Values = {};
        m_UnclaimedData.clear();
        for (auto& [type, part] : m_Parts)
            part.Reset(part.Object.get());
    }

    YAML::Node Storage::Save() const {
        YAML::Node saved(YAML::NodeType::Map);
        if (!m_Values.IsEmpty())
            saved[Str::Values] = m_Values.Save();

        std::map<std::string, YAML::Node> dataByName = m_UnclaimedData;
        for (const auto& [type, part] : m_Parts)
            dataByName[part.Name] = part.Save(part.Object.get());

        for (const auto& [name, data] : dataByName)
            saved[Str::Parts][name] = YAML::Clone(data);

        return saved;
    }

    // False if it is broken. Then nothing changes
    bool Storage::Load(const YAML::Node& saved) {
        const YAML::Node values = saved.IsMap() ? saved[Str::Values] : YAML::Node();
        const YAML::Node parts = saved.IsMap() ? saved[Str::Parts] : YAML::Node();
        if (!saved.IsMap() || !IsMapOrNothing(values) || !IsMapOrNothing(parts)) {
            LOG_ERR("[Storage] The saved data is broken, so it isn't loaded\n");
            return false;
        }

        Reset();
        if (values)
            m_Values = Variables::Load(values);

        for (const auto& part : parts)
            m_UnclaimedData[part.first.Scalar()] = YAML::Clone(part.second);

        for (auto& [type, part] : m_Parts)
            LoadUnclaimedData(part);

        return true;
    }
}
