#include <doctest/doctest.h>

#include <yaml-cpp/yaml.h>

#include <Asset/AssetFile.h>
#include <Asset/AssetTypes.h>
#include <Graphics/Mesh.h>
#include <Utils/FileIO.h>

#include "temp_folder.h"

using namespace Thane;

namespace {
    const std::string s_Red      = "P6 1 1 255\n" + std::string("\xff\0\0", 3);
    const std::string s_Corners  = "v 0 0 0\nv 2 0 0\nv 2 3 0\nv 0 3 -1\nvt 0 0\nvt 1 1\nvn 0 0 1\n";
    const std::string s_Material = "newmtl leaf\r\nKd 0.25 0.5 1\r\nnewmtl bark\r\nmap_Kd red.ppm\r\n";
    const std::string s_Tree     = "mtllib tree.mtl\n" + s_Corners
        + "o Top\nusemtl leaf\nf 1/1/1 2/2/1 3/2/1 4/1/1\n"
        + "o Trunk\nusemtl bark\nf 1/1/1 2/2/1 3/2/1\n";

    struct Model {
        TempFolder Folder;

        Model() {
            AssetTypes::Register<Mesh>();
            Write("red.ppm", s_Red);
            Write("tree.mtl", s_Material);
            Write("tree.obj", s_Tree);
        }

        void Write(const std::string& name, const std::string& text) { REQUIRE(SaveFile(Folder / name, text)); }
    };

    std::vector<BinaryAssetChunk> Chunks(const Mesh& mesh) {
        std::vector<BinaryAssetChunk> chunks;
        mesh.SerializeChunks(chunks);

        return chunks;
    }
}

TEST_SUITE("Mesh") {
    TEST_CASE("An imported mesh no longer needs its files") {
        Model model;
        Mesh mesh;
        REQUIRE(mesh.Import(model.Folder / "tree.obj"));
        REQUIRE(AssetFile::Save(mesh, model.Folder / "Tree.thebble"));
        for (const char* name : { "tree.obj", "tree.mtl", "red.ppm" })
            std::filesystem::remove(model.Folder / name);

        Ref<Mesh> loaded = AssetFile::Load<Mesh>(model.Folder / "Tree.thebble");
        REQUIRE(loaded);
        REQUIRE(loaded->GetSubmeshes().size() == 2);

        const Submesh& top = loaded->GetSubmeshes()[0];
        CHECK(top.MeshName == "Top");
        CHECK(top.IndexCount == 6);
        CHECK(top.BoundingBox.Min.Z == -1.0f);
        CHECK(top.BoundingBox.Max.Y == 3.0f);

        const Submesh& trunk = loaded->GetSubmeshes()[1];
        CHECK(trunk.BaseVertex == 6);
        CHECK(trunk.MaterialIndex == 1);

        std::vector<BinaryAssetChunk> chunks = Chunks(*loaded);
        REQUIRE(chunks.size() == 3);
        CHECK(chunks[0].Data == Chunks(mesh)[0].Data);
        CHECK(chunks[2].Name == "red.ppm");
        CHECK(chunks[2].Data == std::vector<uint8_t>(s_Red.begin(), s_Red.end()));
    }

    TEST_CASE("Importing the same files again changes nothing") {
        Model model;
        Mesh mesh;
        REQUIRE(mesh.Import(model.Folder / "tree.obj"));
        REQUIRE(AssetFile::Save(mesh, model.Folder / "Tree.thebble"));

        REQUIRE(mesh.Import(model.Folder / "tree.obj"));
        CHECK_FALSE(mesh.IsDirty());

        model.Write("tree.mtl", "newmtl leaf\nKd 1 0 0\nnewmtl bark\n");
        REQUIRE(mesh.Import(model.Folder / "tree.obj"));
        CHECK(mesh.IsDirty());
    }

    TEST_CASE("A broken file keeps the old mesh") {
        Model model;
        Mesh mesh;
        REQUIRE(mesh.Import(model.Folder / "tree.obj"));

        SUBCASE("Half a line") { model.Write("tree.obj", "v 1 2"); }
        SUBCASE("Not a number") { model.Write("tree.obj", "v a b c\nf 1 1 1\n"); }
        SUBCASE("Missing corner") { model.Write("tree.obj", s_Corners + "f 1 2 9\n"); }
        SUBCASE("Uneven corners") { model.Write("tree.obj", s_Corners + "f 1/1/1 2 3\n"); }
        SUBCASE("No faces") { model.Write("tree.obj", s_Corners); }
        SUBCASE("Empty object") { model.Write("tree.obj", s_Corners + "o Top\n"); }
        SUBCASE("Empty file") { model.Write("tree.obj", ""); }

        CHECK_FALSE(mesh.Import(model.Folder / "tree.obj"));
        CHECK(mesh.GetSubmeshes().size() == 2);
    }

    TEST_CASE("A saved mesh with indices past its vertices is refused") {
        Model model;
        Mesh mesh;
        REQUIRE(mesh.Import(model.Folder / "tree.obj"));

        YAML::Node data;
        mesh.Serialize(data);
        std::vector<BinaryAssetChunk> chunks = Chunks(mesh);

        SUBCASE("Vertices") { chunks[0].Data.resize(sizeof(Vertex) * 4); }
        SUBCASE("Indices") { chunks[1].Data.resize(sizeof(Index)); }
        SUBCASE("Picture") { chunks.pop_back(); }

        Mesh loaded;
        REQUIRE(loaded.Deserialize(data, 1));
        CHECK_FALSE(loaded.DeserializeChunks(chunks, 1));
    }

    TEST_CASE("Every part of a mesh has a name of its own") {
        Model model;
        model.Write("tree.obj", s_Corners + "f 1/1/1 2/2/1 3/2/1\no Leaf\nf 1/1/1 2/2/1 3/2/1\no Leaf\nf 1/1/1 2/2/1 3/2/1\n");
        Mesh mesh;
        REQUIRE(mesh.Import(model.Folder / "tree.obj"));

        REQUIRE(mesh.GetSubmeshes().size() == 3);
        CHECK(mesh.GetSubmeshes()[0].NodeName == "Node");
        CHECK(mesh.GetSubmeshes()[1].NodeName == "Leaf");
        CHECK(mesh.GetSubmeshes()[2].NodeName == "Leaf1");
    }
}
