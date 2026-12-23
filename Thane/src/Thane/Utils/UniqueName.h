#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace Thane {
    // Avoid every name in the same place, then Get one that is free: Tree, Tree1, Tree2
    class UniqueName {
    public:
        UniqueName(const std::string& wanted, const std::string& fallback);

        void Avoid(const std::string& name);

        std::string Get() const;

    private:
        std::string m_Wanted;
        std::string m_Base;
        uint32_t m_Number = 0;

        bool m_IsTaken = false;
        std::vector<uint32_t> m_TakenNumbers;
    };

    template<typename T>
    std::string GetUniqueName(const std::string& wanted, const std::string& fallback, const std::vector<T>& others) {
        UniqueName name(wanted, fallback);
        for (const T& other : others)
            name.Avoid(other.Name);

        return name.Get();
    }
}
