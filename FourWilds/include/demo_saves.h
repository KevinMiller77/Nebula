#pragma once

#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include <fourwilds_common.h>

namespace Demo {
    Str( Demo  );
    Str( Again );
    Str( Old   );

    struct Progress {
        size_t Step = 0;
        size_t Yes = 0;
        size_t No = 0;
    };

    std::filesystem::path GetSaveFile(const std::string& slot);
    std::string ReadSave(const std::string& slot);
    std::string ReadKeptSave(const std::string& slot);
    void OverwriteSave(const std::string& slot, const std::string& text);
    void RemoveOldSaves();

    std::string Replace(std::string text, const std::string& from, const std::string& to);
    std::string DamageRandomly(std::string text, uint32_t seed);

    std::vector<std::string> DescribeKeptThings();
    bool IsSame(const std::vector<std::string>& before, const std::vector<std::string>& after);
    bool IsSameSave(const std::string& slot, const std::string& other);
    void WreckScene();

    std::vector<Thane::Entity> FindKept();
    Thane::Entity AddKept(const std::string& name, const std::string& sprite, const Thane::Vec2f& place);

    void SetOddValues(Thane::Variables& values);
    bool HasOddValues(const Thane::Variables& values);

    Progress GetProgress();
    void CloseAndStartAgain(const Progress& progress);
    void CrashAndStartAgain(const Progress& progress);
}
