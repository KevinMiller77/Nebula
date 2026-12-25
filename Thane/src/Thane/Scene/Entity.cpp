#include "Entity.h"
#include "Scene.h"
#include "Components.h"

#include <Physics/PhysicsWorld2D.h>
#include <Utils/UniqueName.h>

#include <algorithm>

namespace Thane{
	static constexpr char s_DefaultName[] = "Entity";

	Mat4f TransformComponent::GetChildSpace(const Mat4f& space, const TransformComponent& child) const
	{
		if (child.InheritScale)
			return space * GetTransformation();

		return space * Mat4f::translation(Translation) * Quat(Rotation).AsMat4f();
	}

	using GetLocal = TransformComponent (*)(Entity);

	static TransformComponent GetTransform(Entity entity)
	{
		return entity.GetComponent<TransformComponent>();
	}

	static TransformComponent GetDrawn(Entity entity)
	{
		return entity.GetScene()->GetPhysics().GetDrawnLocal(entity);
	}

	static Mat4f GetParentSpace(Entity entity, GetLocal getLocal)
	{
		Entity parent = entity.GetParent();
		if (!parent)
			return Mat4f(1.0f);

		return getLocal(parent).GetChildSpace(GetParentSpace(parent, getLocal), entity.GetComponent<TransformComponent>());
	}

	static TransformComponent GetInWorld(Entity entity, GetLocal getLocal)
	{
		TransformComponent world = getLocal(entity);
		if (!entity.HasComponent<RootEntityComponent>())
			world.SetTransformation(GetParentSpace(entity, getLocal) * world.GetTransformation());

		return world;
	}

    Entity::Entity(entt::entity handle, Thane::Scene* scene)
		: EntityHandle(handle), ParentScene(scene) {}


	bool Entity::IsValid() const
	{
		if (!ParentScene) return false;

		return ParentScene->m_Registry.valid(EntityHandle);
	}

	const std::string& Entity::GetName() const
	{
		return GetComponent<IdentityComponent>().Name;
	}

	void Entity::SetName(const std::string& name)
	{
		UniqueName unique(name, s_DefaultName);
		auto avoid = [&](Entity sibling) {
			if (sibling != *this && sibling.IsValid())
				unique.Avoid(sibling.GetName());
		};

		if (Entity parent = GetParent()) {
			for (Entity child : parent.GetComponent<ParentEntityComponent>().Children)
				avoid(child);
		} else {
			for (entt::entity root : ParentScene->GetView<RootEntityComponent>())
				avoid({ root, ParentScene });
		}

		GetComponent<IdentityComponent>().Name = unique.Get();
	}

	void Entity::SetParent(Entity parent)
	{
		LeaveParent();

		if (HasComponent<RootEntityComponent>())
			RemoveComponent<RootEntityComponent>();

		auto& children = ParentScene->m_Registry.get_or_emplace<ParentEntityComponent>(parent).Children;
		children.push_back(*this);

		SetName(GetName());
	}

	void Entity::ClearParent()
	{
		LeaveParent();
		SetName(GetName());
	}

	void Entity::LeaveParent()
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
		return GetInWorld(*this, &GetTransform);
	}

	TransformComponent Entity::GetDrawnTransform() const
	{
		return GetInWorld(*this, &GetDrawn);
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