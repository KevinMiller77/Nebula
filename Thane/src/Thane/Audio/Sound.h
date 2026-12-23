#pragma once

#include <Asset/CopiedFileAsset.h>

namespace Thane {
    // A wav, mp3, flac or ogg file
    class Sound : public CopiedFileAsset {
    public:
        static constexpr const char* TypeName = "Sound";
        const char* GetTypeName() const override { return TypeName; }

        const std::vector<uint8_t>& GetEncoded() const { return GetFile(); }

    protected:
        bool CanUse(const std::vector<uint8_t>& file) const override;
        void OnFileChanged() override {}
    };
}
