#pragma once

#include <Core/PlatformInfo.h>
#include <entt/entt.hpp>
#include <string>
#include "Scene.h"

namespace Thane{
    struct TransformComponent;

	struct EntityClassComponent
	{
		entt::id_type Class;
	};

    class Entity
	{
	public:
		Entity() = default;
		Entity(entt::entity handle, Scene* scene);
		Entity(const Entity& other) = default;

		uint32_t GetID() const
		{
			return (uint32_t)EntityHandle;
		}

		bool IsValid() const;

		Scene* GetScene() const { return ParentScene; }

		// No two entities with the same parent have the same name. A taken one gets a number
		const std::string& GetName() const;
		void SetName(const std::string& name);
		bool HasDefaultName() const;

		// Whether it was made with CreateEntity<T>
		template<typename T>
		bool Is() const
		{
			return HasComponent<EntityClassComponent>() && GetComponent<EntityClassComponent>().Class == entt::type_info<T>::id();
		}

		template<typename T>
		T* GetScript() const;

		void SetParent(Entity parent);
		void ClearParent();
		Entity GetParent() const;

		// With every parent's transform applied
		TransformComponent GetWorldTransform() const;

		// Where it is drawn this frame: between the last two physics steps
		TransformComponent GetDrawnTransform() const;

		template<typename T, typename... Args>
		decltype(auto) AddComponent(Args&&... args)
		{
			return ParentScene->m_Registry.emplace<T>(EntityHandle, std::forward<Args>(args)...);
		}

		template<typename T>
		T& GetComponent() const
		{
			return ParentScene->m_Registry.get<T>(EntityHandle);
		}

		template<typename T>
		bool HasComponent() const
		{
			if (!IsValid())
			{
				return false;
			}
			return ParentScene->m_Registry.has<T>(EntityHandle);
		}

		template<typename T>
		void RemoveComponent()
		{
			ParentScene->m_Registry.remove<T>(EntityHandle);
		}
		

		operator bool() const { return EntityHandle != entt::null; }
		operator uint32_t() const { return (uint32_t)EntityHandle; }
		operator entt::entity() const { return EntityHandle; }

		bool operator==(const Entity& other) const
		{
			return EntityHandle == other.EntityHandle && ParentScene == other.ParentScene;
		}

		bool operator!=(const Entity& other) const
		{
			return !(*this == other);
		}
	private:
		UsedNames& GetSiblingNames() const;
		void TakeFreeName(const std::string& wanted);
		void LeaveSiblings();

		friend class Scene;

		entt::entity EntityHandle{ entt::null };
		Scene* ParentScene = nullptr;
	};

	template<typename T, typename... Args>
	T Scene::CreateEntity(const std::string& name, Args&&... args)
	{
		static_assert(std::is_base_of_v<Entity, T>, "T must derive from Entity");
		static_assert(sizeof(T) == sizeof(Entity), "Keep entity state in components; an Entity is only a handle");

		Entity entity = CreateEntity(name);
		entity.AddComponent<EntityClassComponent>(entt::type_info<T>::id());

		return T(entity, std::forward<Args>(args)...);
	}
}