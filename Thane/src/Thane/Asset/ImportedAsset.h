#pragma once

#include <filesystem>
#include <string>

#include <Asset/Asset.h>

namespace Thane {
    class ImportedAsset : public Asset {
    public:
        virtual bool Import(const std::filesystem::path& source) = 0;
        virtual bool ImportsOnlyEdits() const { return false; }

        static std::string SourcePath(const std::string& source) { return source; }
    };
}
