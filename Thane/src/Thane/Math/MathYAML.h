#pragma once

#include <yaml-cpp/yaml.h>

#include <Math/Math.h>

namespace YAML {
    template<>
    struct convert<Thane::Vec2i> {
        static Node encode(const Thane::Vec2i& value) {
            Node node;
            node.SetStyle(EmitterStyle::Flow);
            node.push_back(value.X);
            node.push_back(value.Y);

            return node;
        }

        static bool decode(const Node& node, Thane::Vec2i& value) {
            if (!node.IsSequence() || node.size() != 2)
                return false;

            value.X = node[0].as<int>();
            value.Y = node[1].as<int>();

            return true;
        }
    };

    template<>
    struct convert<Thane::Vec2f> {
        static Node encode(const Thane::Vec2f& value) {
            Node node;
            node.SetStyle(EmitterStyle::Flow);
            node.push_back(value.X);
            node.push_back(value.Y);

            return node;
        }

        static bool decode(const Node& node, Thane::Vec2f& value) {
            if (!node.IsSequence() || node.size() != 2)
                return false;

            value.X = node[0].as<float>();
            value.Y = node[1].as<float>();

            return true;
        }
    };

    template<>
    struct convert<Thane::Vec3f> {
        static Node encode(const Thane::Vec3f& value) {
            Node node;
            node.SetStyle(EmitterStyle::Flow);
            node.push_back(value.X);
            node.push_back(value.Y);
            node.push_back(value.Z);

            return node;
        }

        static bool decode(const Node& node, Thane::Vec3f& value) {
            if (!node.IsSequence() || node.size() != 3)
                return false;

            value.X = node[0].as<float>();
            value.Y = node[1].as<float>();
            value.Z = node[2].as<float>();

            return true;
        }
    };

    template<>
    struct convert<Thane::Vec4f> {
        static Node encode(const Thane::Vec4f& value) {
            Node node;
            node.SetStyle(EmitterStyle::Flow);
            node.push_back(value.X);
            node.push_back(value.Y);
            node.push_back(value.Z);
            node.push_back(value.W);

            return node;
        }

        static bool decode(const Node& node, Thane::Vec4f& value) {
            if (!node.IsSequence() || node.size() != 4)
                return false;

            value.X = node[0].as<float>();
            value.Y = node[1].as<float>();
            value.Z = node[2].as<float>();
            value.W = node[3].as<float>();

            return true;
        }
    };
}
