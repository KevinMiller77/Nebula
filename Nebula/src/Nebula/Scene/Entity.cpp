#include "Entity.h"
#include "Scene.h"
#include "Components.h"

#include <algorithm>

namespace Nebula{
    Entity::Entity(entt::entity handle, Nebula::Scene* scene)
		: EntityHandle(handle), ParentScene(scene) {}


	bool Entity::IsValid()
	{
		if (!ParentScene) return false;

		return ParentScene->Registry.valid(EntityHandle);
	}

	void Entity::SetParent(Entity parent)
	{
		ClearParent();

		if (HasComponent<RootEntityComponent>())
			RemoveComponent<RootEntityComponent>();

		auto& children = ParentScene->Registry.get_or_emplace<ParentEntityComponent>(parent).children;
		children.push_back(*this);
	}

	void Entity::ClearParent()
	{
		Entity parent = GetParent();
		if (parent) {
			auto& children = parent.GetComponent<ParentEntityComponent>().children;
			children.erase(std::remove(children.begin(), children.end(), *this), children.end());
		}

		if (!HasComponent<RootEntityComponent>())
			AddComponent<RootEntityComponent>();
	}

	// Children don't store their parent, so this searches every parent
	Entity Entity::GetParent()
	{
		auto parents = ParentScene->Registry.view<ParentEntityComponent>();
		for (auto handle : parents) {
			const auto& children = parents.get<ParentEntityComponent>(handle).children;
			if (std::find(children.begin(), children.end(), *this) != children.end())
				return { handle, ParentScene };
		}

		return {};
	}

}