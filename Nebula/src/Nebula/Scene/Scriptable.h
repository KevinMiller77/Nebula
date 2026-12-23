#pragma once

#include "Entity.h"

namespace Nebula {

	class ScriptableEntity
	{
	public:
		virtual ~ScriptableEntity() {}

		template<typename T>
		T& GetComponent()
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
	private:
		Entity AttachedEntity;
		friend class Scene;
	};

}

