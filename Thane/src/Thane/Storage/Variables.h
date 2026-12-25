#pragma once

#include <initializer_list>
#include <map>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>

#include <Math/Math.h>

namespace YAML {
    class Node;
}

namespace Thane {
    class Variables {
    public:
        using Value = std::variant<bool, int, float, std::string, Vec2f, Vec3f>;

        Variables() = default;
        Variables(std::initializer_list<std::pair<const std::string, Value>> values)
            : m_Values(values) {}

        void Set(const std::string& name, const Value& value);
        void Remove(const std::string& name);

        template<typename T>
        T Get(const std::string& name, const T& fallback) const {
            const Value* value = Find(name);
            if (!value)
                return fallback;

            if (const T* found = std::get_if<T>(value))
                return *found;

            if constexpr (std::is_same_v<T, float>) {
                if (const int* whole = std::get_if<int>(value))
                    return (float)*whole;
            }

            ReportWrongKind(name, *value, fallback);

            return fallback;
        }

        std::string Get(const std::string& name, const char* fallback) const { return Get(name, std::string(fallback)); }

        bool Has(const std::string& name) const { return Find(name) != nullptr; }
        bool IsEmpty() const { return m_Values.empty(); }

        YAML::Node Save() const;
        static Variables Load(const YAML::Node& saved);

    private:
        const Value* Find(const std::string& name) const;
        static void ReportWrongKind(const std::string& name, const Value& value, const Value& wanted);

        std::map<std::string, Value> m_Values;
    };
}
