#pragma once

#include "Event.h"

namespace Thane{
	class KeyEvent : public Event
		{
		protected:
			KeyEvent(int keycode)
				: keyCode(keycode) {}

			int keyCode;
		public:
			inline int GetKeyCode() const { return keyCode; }

			std::string ToString() const override { return std::string(GetName()) + ' ' + std::to_string(keyCode); }

			EVENT_CLASS_CATEGORY(EventCategoryKeyboard | EventCategoryInput)
	};

	class KeyPressedEvent : public KeyEvent
	{
		static constexpr char s_RepeatsLabel[] = ", repeats: ";

		int repeatCount;
	public:
		KeyPressedEvent(int keycode, int repeatCount)
			: KeyEvent(keycode), repeatCount(repeatCount) {}

		inline int GetRepeatCount() const { return repeatCount; }

		std::string ToString() const override
		{
			return KeyEvent::ToString() + s_RepeatsLabel + std::to_string(repeatCount);
		}

		EVENT_CLASS_TYPE(KeyPressed);
	};

	class KeyReleasedEvent : public KeyEvent
	{
	public:
		KeyReleasedEvent(int keycode)
			: KeyEvent(keycode) {}

		EVENT_CLASS_TYPE(KeyReleased);
	};


	class KeyHeldEvent : public KeyEvent
	{
	public:
		KeyHeldEvent(int keycode)
			: KeyEvent(keycode) {}

		EVENT_CLASS_TYPE(KeyHeld);
	};

	class KeyTypedEvent : public KeyEvent
	{
	public:
		KeyTypedEvent(int keycode)
			: KeyEvent(keycode) {}

		EVENT_CLASS_TYPE(KeyTyped)
	};
}