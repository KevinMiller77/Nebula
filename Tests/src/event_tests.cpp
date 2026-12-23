#include <doctest/doctest.h>

#include <Events/KeyEvent.h>
#include <Events/MouseEvent.h>
#include <Events/WindowEvent.h>

using namespace Thane;

TEST_SUITE("Events") {
    TEST_CASE("An event stays handled when a later handler ignores it") {
        KeyReleasedEvent event(65);
        EventDispatcher dispatcher(event);

        dispatcher.Dispatch<KeyReleasedEvent>([](KeyReleasedEvent&) { return false; });
        CHECK_FALSE(event.IsHandled());

        dispatcher.Dispatch<KeyReleasedEvent>([](KeyReleasedEvent&) { return true; });
        dispatcher.Dispatch<KeyReleasedEvent>([](KeyReleasedEvent&) { return false; });
        CHECK(event.IsHandled());
    }

    TEST_CASE("Losing focus isn't gaining it") {
        WindowLostFocusEvent lost;
        CHECK(lost.GetEventType() == EventType::WindowLostFocus);

        bool gained = false;
        EventDispatcher(lost).Dispatch<WindowFocusEvent>([&](WindowFocusEvent&) { return gained = true; });
        CHECK_FALSE(gained);
    }

    TEST_CASE("Key events can be printed") {
        CHECK(KeyPressedEvent(65, 2).ToString() == "KeyPressed 65, repeats: 2");
        CHECK(KeyReleasedEvent(65).ToString() == "KeyReleased 65");
        CHECK(KeyHeldEvent(65).ToString() == "KeyHeld 65");
    }

    TEST_CASE("Mouse buttons are in their own category") {
        CHECK(MouseButtonPressedEvent(MouseCode::ButtonLeft).IsInCategory(EventCategoryMouseButton));
        CHECK_FALSE(MouseMovedEvent(Vec2f(0.0f, 0.0f)).IsInCategory(EventCategoryMouseButton));
    }
}
