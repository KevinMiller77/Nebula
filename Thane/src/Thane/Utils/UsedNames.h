#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace Thane {
    class UsedNames {
    public:
        void Add(const std::string& name);
        void Remove(const std::string& name);

        std::string FindFree(const std::string& wanted, const std::string& fallback) const;

    private:
        using NumberRanges = std::map<uint32_t, uint32_t>;

        static uint32_t FindFreeNumber(const NumberRanges& used, uint32_t first);
        static void AddNumber(NumberRanges& used, uint32_t number);
        static void RemoveNumber(NumberRanges& used, uint32_t number);

        std::unordered_set<std::string> m_Names;
        std::unordered_map<std::string, NumberRanges> m_NumbersByBase;
    };

    template<typename T>
    std::string GetUniqueName(const std::string& wanted, const std::string& fallback, const std::vector<T>& others) {
        UsedNames used;
        for (const T& other : others)
            used.Add(other.Name);

        return used.FindFree(wanted, fallback);
    }
}
