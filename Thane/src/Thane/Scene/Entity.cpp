#include "Entity.h"
#include "Scene.h"
#include "Components.h"

#include <Physics/PhysicsWorld2D.h>
#include <Utils/UsedNames.h>

#include <algorithm>

namespace Thane{
	static constexpr char s_DefaultName[] = "Entity";
	static constexpr char s_Digits[]      = "0123456789";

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

	UsedNames& Entity::GetSiblingNames() const
	{
		Entity parent = GetParent();
		return parent ? parent.GetComponent<ChildrenComponent>().Names : ParentScene->m_RootNames;
	}

	void Entity::TakeFreeName(const std::string& wanted)
	{
		UsedNames& names = GetSiblingNames();
		std::string free = names.FindFree(wanted, s_DefaultName);

		names.Add(free);
		GetComponent<IdentityComponent>().Name = free;
	}

	void Entity::SetName(const std::string& name)
	{
		GetSiblingNames().Remove(GetName());
		TakeFreeName(name);

		GetComponent<IdentityComponent>().WantedName = name.empty() ? s_DefaultName : name;
	}

	// Also with a number behind it
	bool Entity::HasDefaultName() const
	{
		const std::string& name = GetName();
		return name.substr(0, name.find_last_not_of(s_Digits) + 1) == s_DefaultName;
	}

	void Entity::SetParent(Entity parent)
	{
		LeaveSiblings();

		if (HasComponent<RootEntityComponent>())
			RemoveComponent<RootEntityComponent>();

		auto& children = ParentScene->m_Registry.get_or_emplace<ChildrenComponent>(parent).Children;
		children.push_back(*this);
		AddComponent<ParentComponent>(parent);

		TakeFreeName(GetName());
	}

	void Entity::ClearParent()
	{
		LeaveSiblings();

		if (!HasComponent<RootEntityComponent>())
			AddComponent<RootEntityComponent>();

		TakeFreeName(GetName());
	}

	void Entity::LeaveSiblings()
	{
		GetSiblingNames().Remove(GetName());

		if (Entity parent = GetParent()) {
			auto& children = parent.GetComponent<ChildrenComponent>().Children;
			auto place = std::find(children.begin(), children.end(), *this);
			if (place != children.end())
				children.erase(place);
		}

		if (HasComponent<ParentComponent>())
			RemoveComponent<ParentComponent>();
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
		if (!HasComponent<ParentComponent>())
			return {};

		Entity parent = GetComponent<ParentComponent>().Parent;
		return parent.IsValid() ? parent : Entity();
	}

}