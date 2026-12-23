#include "Entity.h"
#include "Scene.h"
#include "Components.h"

#include <algorithm>

namespace Thane{
	Mat4f TransformComponent::GetChildSpace(const Mat4f& space, const TransformComponent& child) const
	{
		if (child.InheritScale)
			return space * GetTransformation();

		return space * Mat4f::translation(Translation) * Quat(Rotation).AsMat4f();
	}

	static Mat4f GetParentSpace(Entity entity)
	{
		Entity parent = entity.GetParent();
		if (!parent)
			return Mat4f(1.0f);

		return parent.GetComponent<TransformComponent>().GetChildSpace(GetParentSpace(parent), entity.GetComponent<TransformComponent>());
	}

    Entity::Entity(entt::entity handle, Thane::Scene* scene)
		: EntityHandle(handle), ParentScene(scene) {}


	bool Entity::IsValid() const
	{
		if (!ParentScene) return false;

		return ParentScene->m_Registry.valid(EntityHandle);
	}

	void Entity::SetParent(Entity parent)
	{
		ClearParent();

		if (HasComponent<RootEntityComponent>())
			RemoveComponent<RootEntityComponent>();

		auto& children = ParentScene->m_Registry.get_or_emplace<ParentEntityComponent>(parent).Children;
		children.push_back(*this);
	}

	void Entity::ClearParent()
	{
		Entity parent = GetParent();
		if (parent) {
			auto& children = parent.GetComponent<ParentEntityComponent>().Children;
			children.erase(std::remove(children.begin(), children.end(), *this), children.end());
		}

		if (!HasComponent<RootEntityComponent>())
			AddComponent<RootEntityComponent>();
	}

	TransformComponent Entity::GetWorldTransform() const
	{
		TransformComponent world = GetComponent<TransformComponent>();
		if (!HasComponent<RootEntityComponent>())
			world.SetTransformation(GetParentSpace(*this) * world.GetTransformation());

		return world;
	}

	Entity Entity::GetParent() const
	{
		if (HasComponent<RootEntityComponent>())
			return {};

		auto parents = ParentScene->m_Registry.view<ParentEntityComponent>();
		for (auto handle : parents) {
			const auto& children = parents.get<ParentEntityComponent>(handle).Children;
			if (std::find(children.begin(), children.end(), *this) != children.end())
				return { handle, ParentScene };
		}

		return {};
	}

}