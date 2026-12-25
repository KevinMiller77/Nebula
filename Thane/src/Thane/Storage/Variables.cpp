#include "Variables.h"

#include <optional>
#include <set>

#include <yaml-cpp/yaml.h>

#include <Core/ThaneCommon.h>
#include <Math/MathYAML.h>
#include <Utils/Logging.h>
#include <Utils/TextYAML.h>

namespace Thane {
    static constexpr char s_TextTag[]     = "tag:yaml.org,2002:str";
    static constexpr char s_QuotedTag[]   = "!";
    static constexpr char s_WholeNumber[] = "-0123456789";
    static constexpr char s_PointZero[]   = ".0";

    LogStr( TrueOrFalse,  "true or false" );
    LogStr( Whole,        "a whole number" );
    LogStr( Number,       "a number" );
    LogStr( Text,         "a text" );
    LogStr( TwoNumbers,   "a Vec2f" );
    LogStr( ThreeNumbers, "a Vec3f" );
    static constexpr const char* s_KindNames[] = { LogStr::TrueOrFalse, LogStr::Whole, LogStr::Number, LogStr::Text, LogStr::TwoNumbers, LogStr::ThreeNumbers };
    static_assert(std::size(s_KindNames) == std::variant_size_v<Variables::Value>);

    void Variables::Set(const std::string& name, const Value& value) {
        m_Values[name] = value;
    }

    void Variables::Remove(const std::string& name) {
        m_Values.erase(name);
    }

    const Variables::Value* Variables::Find(const std::string& name) const {
        auto value = m_Values.find(name);
        return value != m_Values.end() ? &value->second : nullptr;
    }

    void Variables::ReportWrongKind(const std::string& name, const Value& value, const Value& wanted) {
        static std::set<std::string> s_Reported;
        if (s_Reported.insert(name).second)
            LOG_ERR("[Storage] The value %s is %s, but was asked for as %s\n", name.c_str(), s_KindNames[value.index()], s_KindNames[wanted.index()]);
    }

    template<typename T>
    static std::optional<Variables::Value> ReadKind(const YAML::Node& saved) {
        T value;
        return YAML::convert<T>::decode(saved, value) ? std::optional<Variables::Value>(value) : std::nullopt;
    }

    static std::optional<Variables::Value> ParseVariable(const YAML::Node& saved) {
        if (saved.IsSequence())
            return saved.size() == 2 ? ReadKind<Vec2f>(saved) : ReadKind<Vec3f>(saved);
        if (!saved.IsScalar())
            return std::nullopt;

        if (saved.Tag() == s_TextTag || saved.Tag() == s_QuotedTag)
            return saved.Scalar();

        std::optional<Variables::Value> value = ReadKind<int>(saved);
        if (!value)
            value = ReadKind<float>(saved);
        if (!value)
            value = ReadKind<bool>(saved);

        return value ? value : saved.Scalar();
    }

    // 3.0 and not 3, or it would come back as a whole number
    static YAML::Node SaveNumber(float number) {
        std::string text = YAML::Node(TinyToZero(number)).Scalar();
        bool looksWhole = text.find_first_not_of(s_WholeNumber) == std::string::npos;

        return YAML::Node(looksWhole ? text + s_PointZero : text);
    }

    // A text like 12 or true is marked as one, or it would come back as something else
    static YAML::Node SaveString(const std::string& text) {
        YAML::Node saved(text);
        std::optional<Variables::Value> read = ParseVariable(saved);
        if (!std::holds_alternative<std::string>(*read))
            saved.SetTag(s_TextTag);

        return saved;
    }

    static YAML::Node SaveVariable(const Variables::Value& value) {
        return std::visit([](const auto& held) {
            using Kind = std::decay_t<decltype(held)>;
            if constexpr (std::is_same_v<Kind, float>)
                return SaveNumber(held);
            else if constexpr (std::is_same_v<Kind, std::string>)
                return SaveString(held);
            else
                return YAML::Node(held);
        }, value);
    }

    YAML::Node Variables::Save() const {
        YAML::Node saved(YAML::NodeType::Map);
        for (const auto& [name, value] : m_Values)
            saved[name] = SaveVariable(value);

        return saved;
    }

    Variables Variables::Load(const YAML::Node& saved) {
        Variables variables;
        if (!IsMissing(saved) && !saved.IsMap())
            LOG_ERR("[Storage] The saved values are broken, so none of them load\n");
        if (!saved || !saved.IsMap())
            return variables;

        for (const auto& entry : saved) {
            std::string name = entry.first.Scalar();
            try {
                std::optional<Value> value = ParseVariable(entry.second);
                if (value) {
                    variables.Set(name, *value);
                    continue;
                }
            } catch (const YAML::Exception&) {}

            LOG_ERR("[Storage] The value %s is broken, so it is left out\n", name.c_str());
        }

        return variables;
    }
}
