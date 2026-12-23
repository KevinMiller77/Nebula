#include "UniqueName.h"

#include <algorithm>

namespace Thane {
    static constexpr size_t s_MaxDigits = 9;

    static bool IsDigit(char letter) {
        return letter >= '0' && letter <= '9';
    }

    static size_t FindNumber(const std::string& name) {
        size_t start = name.size();
        while (start > 0 && name.size() - start < s_MaxDigits && IsDigit(name[start - 1]))
            start--;
        while (start < name.size() && name[start] == '0')
            start++;

        return start > 0 ? start : name.size();
    }

    static uint32_t ReadNumber(const std::string& name, size_t start) {
        uint32_t number = 0;
        for (size_t i = start; i < name.size(); i++)
            number = number * 10 + (uint32_t)(name[i] - '0');

        return number;
    }

    UniqueName::UniqueName(const std::string& wanted, const std::string& fallback)
        : m_Wanted(wanted.empty() ? fallback : wanted) {
        size_t number = FindNumber(m_Wanted);
        m_Base = m_Wanted.substr(0, number);
        m_Number = ReadNumber(m_Wanted, number);
    }

    void UniqueName::Avoid(const std::string& name) {
        m_IsTaken = m_IsTaken || name == m_Wanted;

        if (name.size() > m_Base.size() && name.compare(0, m_Base.size(), m_Base) == 0 && FindNumber(name) == m_Base.size())
            m_TakenNumbers.push_back(ReadNumber(name, m_Base.size()));
    }

    std::string UniqueName::Get() const {
        if (!m_IsTaken)
            return m_Wanted;

        uint32_t first = m_Number + 1;
        std::vector<bool> isTaken(m_TakenNumbers.size() + 1);
        for (uint32_t number : m_TakenNumbers) {
            if (number >= first && number - first < isTaken.size())
                isTaken[number - first] = true;
        }

        auto free = std::find(isTaken.begin(), isTaken.end(), false);
        return m_Base + std::to_string(first + (uint32_t)(free - isTaken.begin()));
    }
}
