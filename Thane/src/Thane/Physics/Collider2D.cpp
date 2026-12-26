#include "Collider2D.h"

#include <yaml-cpp/yaml.h>

#include <Core/ThaneCommon.h>
#include <Utils/Logging.h>
#include <Utils/TextYAML.h>
#include <Utils/UsedNames.h>

namespace Thane {
    Str( Name    );
    Str( Tag     );
    Str( Enabled );

    std::string Collider2D::AddTo(std::vector<Collider2D>& colliders, Collider2D collider, const std::string& owner) {
        collider.Name = GetUniqueName(collider.Name, DefaultName, colliders);
        if (!IsShapeValidOrReport(collider.Shape, owner.empty() ? collider.Name : owner + ", " + collider.Name))
            return {};

        colliders.push_back(collider);

        return collider.Name;
    }

    bool Collider2D::IsShapeValidOrReport(const CollisionShape2D& shape, const std::string& name) {
        if (!shape.IsValid())
            LOG_ERR("[Physics] The shape of %s has too few points or no size, so it isn't used\n", name.c_str());

        return shape.IsValid();
    }
}

namespace YAML {
    using namespace Thane;

    Node convert<Collider2D>::encode(const Collider2D& collider) {
        Node node;
        node[Str::Name] = collider.Name;
        node[Str::Tag] = collider.Tag;
        if (!collider.Enabled)
            node[Str::Enabled] = false;

        for (const auto& part : Node(collider.Shape))
            node[part.first] = part.second;

        return node;
    }

    bool convert<Collider2D>::decode(const Node& node, Collider2D& collider) {
        collider.Name = ReadText(node[Str::Name]);
        collider.Tag = ReadText(node[Str::Tag]);
        collider.Enabled = node[Str::Enabled].as<bool>(true);

        return convert<CollisionShape2D>::decode(node, collider.Shape);
    }

    Node convert<std::vector<Collider2D>>::encode(const std::vector<Collider2D>& colliders) {
        Node node(NodeType::Sequence);
        for (const Collider2D& collider : colliders)
            node.push_back(collider);

        return node;
    }

    bool convert<std::vector<Collider2D>>::decode(const Node& node, std::vector<Collider2D>& colliders) {
        if (!node.IsSequence())
            return node.IsNull();

        for (const Node& saved : node)
            Collider2D::AddTo(colliders, saved.as<Collider2D>());

        return true;
    }
}
