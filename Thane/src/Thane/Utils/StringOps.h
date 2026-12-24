#pragma once
#include <string>
#include <vector>

namespace Thane{
    bool EndsWith(std::string str1, std::string str2);
    std::string ToLowercase(std::string text);

    std::string FindClosest(const std::string& name, const std::vector<std::string>& names);
}