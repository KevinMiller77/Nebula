#pragma once
#include <string>
#include <Core/Input.h>
#include <Events/Event.h>

namespace Thane {

	class Layer
	{
	public:
		Layer(const std::string& name = "Layer") { this->name = name; }
		virtual ~Layer() = default;

		virtual void OnAttach() {}
		virtual void OnDetach() {}
		virtual void OnFixedUpdate(float dt) {}
		virtual void OnUpdate(float ts) {}
		virtual void OnImGuiRender() {}
		virtual void OnPlatformEvent(Event& event) {}

		const std::string& GetName() const { return name; }
		void SetName(const std::string& newName) { name = newName; }
	protected:
		std::string name;
	};

}