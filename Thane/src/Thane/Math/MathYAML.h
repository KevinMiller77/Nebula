#pragma once

#include <cmath>

#include <yaml-cpp/yaml.h>

#include <Math/Math.h>
#include <Math/Rect.h>

namespace Thane {
    template<typename T>
    T TinyToZero(T number) {
        return std::fpclassify(number) == FP_SUBNORMAL ? T(0) : number;
    }
}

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
            node.push_back(Thane::TinyToZero(value.X));
            node.push_back(Thane::TinyToZero(value.Y));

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
            node.push_back(Thane::TinyToZero(value.X));
            node.push_back(Thane::TinyToZero(value.Y));
            node.push_back(Thane::TinyToZero(value.Z));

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
    struct convert<Thane::Recti> {
        static Node encode(const Thane::Recti& value) {
            Node node;
            node.SetStyle(EmitterStyle::Flow);
            node.push_back(value.Left);
            node.push_back(value.Bottom);
            node.push_back(value.Width);
            node.push_back(value.Height);

            return node;
        }

        static bool decode(const Node& node, Thane::Recti& value) {
            if (!node.IsSequence() || node.size() != 4)
                return false;

            value.Left = node[0].as<int>();
            value.Bottom = node[1].as<int>();
            value.Width = node[2].as<int>();
            value.Height = node[3].as<int>();

            return true;
        }
    };

    template<>
    struct convert<Thane::Vec4f> {
        static Node encode(const Thane::Vec4f& value) {
            Node node;
            node.SetStyle(EmitterStyle::Flow);
            node.push_back(Thane::TinyToZero(value.X));
            node.push_back(Thane::TinyToZero(value.Y));
            node.push_back(Thane::TinyToZero(value.Z));
            node.push_back(Thane::TinyToZero(value.W));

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
