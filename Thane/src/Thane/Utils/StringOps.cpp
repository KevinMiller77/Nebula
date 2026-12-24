#include "StringOps.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <numeric>

namespace Thane{
    std::string ToLowercase(std::string text) {
        std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return (char)std::tolower(c); });
        return text;
    }

    bool EndsWith(std::string str1, std::string str2)
    {
        size_t sizeStr1 = str1.size();
        size_t sizeStr2 = str2.size();
        
        if (sizeStr1 == sizeStr2)
        {
            return str1 == str2;
        }
        else if (sizeStr2 > sizeStr1)
        {
            return false;
        }

        std::string cutoff = str1.substr(sizeStr1 - sizeStr2);

        if (cutoff == str2)
        {
            return true;
        }
        return false;
    }

    static size_t EditDistance(const std::string& from, const std::string& to) {
        std::vector<size_t> row(to.size() + 1);
        std::iota(row.begin(), row.end(), 0);

        for (size_t i = 0; i < from.size(); i++) {
            size_t diagonal = row[0];
            row[0] = i + 1;

            for (size_t j = 0; j < to.size(); j++) {
                size_t changed = diagonal + (from[i] != to[j]);
                diagonal = row[j + 1];
                row[j + 1] = std::min({ changed, row[j] + 1, diagonal + 1 });
            }
        }

        return row.back();
    }

    std::string FindClosest(const std::string& name, const std::vector<std::string>& names) {
        std::string closest;
        size_t closestDistance = SIZE_MAX;

        for (const std::string& candidate : names) {
            size_t distance = EditDistance(name, candidate);
            if (distance < closestDistance) {
                closest = candidate;
                closestDistance = distance;
            }
        }

        return closest;
    }
}
