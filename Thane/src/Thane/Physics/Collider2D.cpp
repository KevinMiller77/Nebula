#include "Collider2D.h"

#include <yaml-cpp/yaml.h>

#include <Utils/UniqueName.h>

namespace Thane {
    namespace ColliderKeys {
        constexpr char Name[]    = "Name";
        constexpr char Tag[]     = "Tag";
        constexpr char Enabled[] = "Enabled";
    }

    std::string Collider2D::AddTo(std::vector<Collider2D>& colliders, Collider2D collider) {
        collider.Name = GetUniqueName(collider.Name, DefaultName, colliders);
        colliders.push_back(collider);

        return collider.Name;
    }
}

namespace YAML {
    using namespace Thane;

    Node convert<Collider2D>::encode(const Collider2D& collider) {
        Node node;
        node[ColliderKeys::Name] = collider.Name;
        node[ColliderKeys::Tag] = collider.Tag;
        if (!collider.Enabled)
            node[ColliderKeys::Enabled] = false;

        for (const auto& part : Node(collider.Shape))
            node[part.first] = part.second;

        return node;
    }

    bool convert<Collider2D>::decode(const Node& node, Collider2D& collider) {
        collider.Name = node[ColliderKeys::Name].as<std::string>("");
        collider.Tag = node[ColliderKeys::Tag].as<std::string>("");
        collider.Enabled = node[ColliderKeys::Enabled].as<bool>(true);

        return convert<CollisionShape2D>::decode(node, collider.Shape);
    }

    Node convert<std::vector<Collider2D>>::encode(const std::vector<Collider2D>& colliders) {
        Node node(NodeType::Sequence);
        for (const Collider2D& collider : colliders)
            node.push_back(collider);

        return node;
    }

    bool convert<std::vector<Collider2D>>::decode(const Node& node, std::vector<Collider2D>& colliders) {
        for (const Node& saved : node)
            Collider2D::AddTo(colliders, saved.as<Collider2D>());

        return true;
    }
}
