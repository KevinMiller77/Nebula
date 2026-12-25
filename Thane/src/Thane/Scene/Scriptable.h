#pragma once

#include <functional>
#include <string>
#include <vector>

#include <Actions/Actions.h>
#include <Events/Events.h>
#include <Physics/Contact2D.h>
#include <Utils/MethodTraits.h>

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

		virtual void OnNotify(const std::string& name) {}

		// Events are still heard. In OnCreate, not even the first update comes
		void StopUpdates() { SetUpdating(false); }
		void StartUpdates() { SetUpdating(true); }

		// Stops when the script is removed. Keep the result only to stop earlier
		template<typename Event, typename Function>
		Listener Listen(Function function)
		{
			return KeepListener(Events::Listen<Event>([this, function](const Event& event) mutable
			{
				RunSafely([&] { Call(function, event); });
			}));
		}

		template<typename Function>
		Listener Listen(Function function)
		{
			using Event = typename MethodTraits<decltype(GetMethod(function))>::FirstArg;
			static_assert(!std::is_void_v<Event>, "Say which event it hears: Listen<MonsterKilled>(...)");

			return Listen<Event>(function);
		}

		template<typename Function>
		Listener Listen(const std::string& action, ActionMoment moment, Function function)
		{
			return KeepListener(Actions::Listen({ action }, moment, [this, function](const ActionEvent& event) mutable
			{
				RunSafely([&] { Call(function, event); });
			}));
		}
	private:
		template<typename Function>
		static auto GetMethod(Function function)
		{
			if constexpr (std::is_member_function_pointer_v<Function>)
				return function;
			else
				return &Function::operator();
		}

		template<typename Function, typename Event>
		void Call(Function& function, const Event& event)
		{
			if constexpr (std::is_member_function_pointer_v<Function>)
			{
				auto* script = static_cast<typename MethodTraits<Function>::Class*>(this);
				if constexpr (std::is_invocable_v<Function, decltype(script), const Event&>)
					(script->*function)(event);
				else
					(script->*function)();
			}
			else if constexpr (std::is_invocable_v<Function, const Event&>)
				function(event);
			else
				function();
		}

		void SetUpdating(bool updating);

		Listener KeepListener(Listener listener);
		void RunSafely(const std::function<void()>& run);

		Entity AttachedEntity;
		std::vector<Listener> m_Listeners;
		bool m_IsCreated = false;
		bool m_IsRemoved = false;

		uint64_t m_StartOrder = 0;
		bool m_HasUpdate = true;
		bool m_HasFixedUpdate = true;
		bool m_IsUpdating = true;

		friend class LifelongListener;
		friend class PhysicsWorld2D;
		friend class Scene;
		friend class ScriptTypes;
	};

}

