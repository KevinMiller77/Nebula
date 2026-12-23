#pragma once

#include <Physics/Contact2D.h>

#include "Entity.h"

namespace Thane {

	class ScriptableEntity
	{
	public:
		virtual ~ScriptableEntity() {}

		Entity GetEntity() const { return AttachedEntity; }
		Scene* GetScene() const { return AttachedEntity.GetScene(); }

		template<typename T>
		T& GetComponent() const
		{
			return AttachedEntity.GetComponent<T>();
		}

		// Defined in Components.h, after NativeScriptComponent
		template<typename T>
		T* GetScript();
	protected:
		virtual void OnCreate() {}
		virtual void OnDestroy() {}
		virtual void OnFixedUpdate(float dt) {}
		virtual void OnUpdate(float ts) {}

		virtual void OnContactBegin(const Contact2D& contact) {}
		virtual void OnContactEnd(const Contact2D& contact) {}

		virtual void OnOverlapBegin(const Contact2D& contact) {}
		virtual void OnOverlapEnd(const Contact2D& contact) {}
	private:
		Entity AttachedEntity;
		friend class PhysicsWorld2D;
		friend class Scene;
	};

}

