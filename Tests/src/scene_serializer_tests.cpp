#include <doctest/doctest.h>

#include <Thane.h>

#include "temp_folder.h"

using namespace Thane;

TEST_SUITE("SceneSerializer") {
    TEST_CASE("A line keeps both of its points") {
        TempFolder folder;
        std::string path = (folder / "Line.scene").string();

        Ref<Scene> saved = CreateRef<Scene>(RenderPassSpecification());
        auto& line = saved->CreateEntity("Line").GetComponent<TransformComponent>();
        line.LineCoords[0] = { 1.0f, 2.0f, 3.0f };
        line.LineCoords[1] = { 4.0f, 5.0f, 6.0f };
        SceneSerializer(saved).SerializeTxt(path);

        Ref<Scene> loaded = CreateRef<Scene>(RenderPassSpecification());
        REQUIRE(SceneSerializer(loaded).DeserializeTxt(path));

        auto entities = loaded->GetView<TransformComponent>();
        REQUIRE(entities.size() == 1);
        auto& transform = entities.get<TransformComponent>(*entities.begin());
        CHECK(transform.LineCoords[0].X == 1.0f);
        CHECK(transform.LineCoords[1].X == 4.0f);
        CHECK(transform.LineCoords[1].Z == 6.0f);
    }

    TEST_CASE("A sound is saved as a link") {
        TempFolder folder;
        std::string path = (folder / "Birds.scene").string();
        Ref<Sound> birds = CreateRef<Sound>();

        Ref<Scene> saved = CreateRef<Scene>(RenderPassSpecification());
        saved->CreateEntity("Birds").AddComponent<AudioSourceComponent>().Source = AudioSource::Create(birds, false, true, 0.5f);
        SceneSerializer(saved).SerializeTxt(path);

        Ref<Scene> loaded = CreateRef<Scene>(RenderPassSpecification());
        REQUIRE(SceneSerializer(loaded).DeserializeTxt(path));

        auto entities = loaded->GetView<AudioSourceComponent>();
        REQUIRE(entities.size() == 1);
        const Ref<AudioSource>& source = entities.get<AudioSourceComponent>(*entities.begin()).Source;
        CHECK(source->GetSound().GetID() == birds->GetID());
        CHECK(source->GetLoop());
        CHECK(source->GetGain() == 0.5f);
    }

    TEST_CASE("A mesh is saved as a link") {
        TempFolder folder;
        std::string path = (folder / "Tree.scene").string();
        Ref<Mesh> tree = CreateRef<Mesh>();

        Ref<Scene> saved = CreateRef<Scene>(RenderPassSpecification());
        saved->CreateEntity("Tree").AddComponent<MeshComponent>().m_Mesh = tree;
        SceneSerializer(saved).SerializeTxt(path);

        Ref<Scene> loaded = CreateRef<Scene>(RenderPassSpecification());
        REQUIRE(SceneSerializer(loaded).DeserializeTxt(path));

        auto entities = loaded->GetView<MeshComponent>();
        REQUIRE(entities.size() == 1);
        CHECK(entities.get<MeshComponent>(*entities.begin()).m_Mesh.GetID() == tree->GetID());
    }
}
