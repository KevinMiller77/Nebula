#pragma once

#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <Storage/FieldsYAML.h>
#include <Storage/SavedNames.h>

#include "Entity.h"

namespace Thane {
    struct ComponentType {
        using SaveComponent = void (*)(Entity entity, YAML::Node& data);
        using LoadComponent = void (*)(Entity entity, const YAML::Node& data);

        std::string Name;
        entt::id_type ID;

        bool (*Has)(Entity entity);
        void (*Add)(Entity entity);
        void (*Reset)(Entity entity);
        void (*Remove)(Entity entity);

        SaveComponent Save;
        LoadComponent Load;
    };

    class ComponentTypes {
    public:
        template<typename T>
        static void Register(const std::string& name) {
            SavedNames::Add<T>();
            Register<T>(name, &SaveFields<T>, &LoadFields<T>);
        }

        template<typename T>
        static void Register(const std::string& name, ComponentType::SaveComponent save, ComponentType::LoadComponent load) {
            Register({ name, entt::type_info<T>::id(), &Has<T>, &Add<T>, &Reset<T>, &Remove<T>, save, load });
        }

        static void RegisterEngineTypes();

        static const std::vector<ComponentType>& GetAll();
        static const ComponentType* Find(const std::string& name);
        static const ComponentType* Find(entt::id_type id);

    private:
        static void Register(const ComponentType& type);

        template<typename T>
        static void SaveFields(Entity entity, YAML::Node& data) {
            if constexpr (!std::is_empty_v<T>)
                data = SaveValue(entity.GetComponent<T>());
        }

        template<typename T>
        static void LoadFields(Entity entity, const YAML::Node& data) {
            if constexpr (!std::is_empty_v<T>) {
                if (data.IsNull())
                    return;

                T loaded = entity.GetComponent<T>();
                LoadValue(data, loaded);
                entity.GetComponent<T>() = std::move(loaded);
            }
        }

        template<typename T>
        static bool Has(Entity entity) { return entity.HasComponent<T>(); }

        template<typename T>
        static void Add(Entity entity) {
            if (!entity.HasComponent<T>())
                entity.AddComponent<T>();
        }

        template<typename T>
        static void Reset(Entity entity) {
            Remove<T>(entity);
            entity.AddComponent<T>();
        }

        template<typename T>
        static void Remove(Entity entity) {
            if (entity.HasComponent<T>())
                entity.RemoveComponent<T>();
        }
    };
}
