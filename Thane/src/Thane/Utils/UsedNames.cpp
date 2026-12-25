#include "UsedNames.h"

#include <algorithm>
#include <iterator>

namespace Thane {
    static constexpr size_t s_MaxDigits = 9;

    struct NumberedName {
        std::string Base;
        uint32_t Number = 0;
    };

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

    static NumberedName SplitNumber(const std::string& name) {
        size_t start = FindNumber(name);

        uint32_t number = 0;
        for (size_t i = start; i < name.size(); i++)
            number = number * 10 + (uint32_t)(name[i] - '0');

        return { name.substr(0, start), number };
    }

    uint32_t UsedNames::FindFreeNumber(const NumberRanges& used, uint32_t first) {
        auto after = used.upper_bound(first);
        return after == used.begin() ? first : std::max(first, std::prev(after)->second);
    }

    // Ranges that meet become one, so the end of a range is always free
    void UsedNames::AddNumber(NumberRanges& used, uint32_t number) {
        uint32_t end = number + 1;
        auto next = used.find(end);
        if (next != used.end()) {
            end = next->second;
            used.erase(next);
        }

        auto after = used.upper_bound(number);
        if (after != used.begin() && std::prev(after)->second == number)
            std::prev(after)->second = end;
        else
            used[number] = end;
    }

    void UsedNames::RemoveNumber(NumberRanges& used, uint32_t number) {
        auto range = std::prev(used.upper_bound(number));
        uint32_t start = range->first, end = range->second;
        used.erase(range);

        if (start < number)
            used[start] = number;
        if (number + 1 < end)
            used[number + 1] = end;
    }

    void UsedNames::Add(const std::string& name) {
        if (!m_Names.insert(name).second)
            return;

        NumberedName numbered = SplitNumber(name);
        if (numbered.Number > 0)
            AddNumber(m_NumbersByBase[numbered.Base], numbered.Number);
    }

    void UsedNames::Remove(const std::string& name) {
        if (m_Names.erase(name) == 0)
            return;

        NumberedName numbered = SplitNumber(name);
        if (numbered.Number == 0)
            return;

        auto numbers = m_NumbersByBase.find(numbered.Base);
        RemoveNumber(numbers->second, numbered.Number);
        if (numbers->second.empty())
            m_NumbersByBase.erase(numbers);
    }

    // Tree, Tree1, Tree2: the wanted name, or the same one with the next free number
    std::string UsedNames::FindFree(const std::string& wanted, const std::string& fallback) const {
        const std::string& name = wanted.empty() ? fallback : wanted;
        if (m_Names.count(name) == 0)
            return name;

        NumberedName numbered = SplitNumber(name);
        uint32_t number = numbered.Number + 1;

        auto numbers = m_NumbersByBase.find(numbered.Base);
        if (numbers != m_NumbersByBase.end())
            number = FindFreeNumber(numbers->second, number);

        while (m_Names.count(numbered.Base + std::to_string(number)) > 0)
            number++;

        return numbered.Base + std::to_string(number);
    }
}
