#include <doctest/doctest.h>

#include <Core/LayerStack.h>

using namespace Thane;

namespace {
    class NamedLayer : public Layer {
    public:
        NamedLayer(const std::string& name, std::string& detached) : Layer(name), m_Detached(detached) {}
        void OnDetach() override { m_Detached += GetName(); }

    private:
        std::string& m_Detached;
    };
}

TEST_SUITE("LayerStack") {
    TEST_CASE("Every layer is detached once, overlays last") {
        std::string detached;
        {
            LayerStack stack;
            stack.PushOverlay(CreateRef<NamedLayer>("X", detached));
            stack.PushLayer(CreateRef<NamedLayer>("A", detached));
            stack.PushLayer(CreateRef<NamedLayer>("B", detached));
            stack.PushOverlay(CreateRef<NamedLayer>("Y", detached));

            stack.Clear();
            CHECK(stack.GetSize() == 0);
        }

        CHECK(detached == "BAYX");
    }

    TEST_CASE("Layers and overlays share one set of names") {
        LayerStack stack;
        stack.PushLayer(CreateRef<Layer>("Game"));
        stack.PushOverlay(CreateRef<Layer>("Game"));
        stack.PushLayer(CreateRef<Layer>(""));

        CHECK(stack[0]->GetName() == "Game");
        CHECK(stack[1]->GetName() == "Layer");
        CHECK(stack[2]->GetName() == "Game1");
    }
}
