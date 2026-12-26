#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include <Asset/BinaryAssetChunk.h>
#include <Utils/GUID.h>

namespace YAML {
    class Node;
}

namespace Thane {
    namespace AssetExtensions {
        inline constexpr char Thebble[] = ".thebble";
        inline constexpr char Thicket[] = ".thicket";
    }

    class Asset {
    public:
        Asset() = default;
        virtual ~Asset() = default;

        Asset(const Asset&) = delete;
        Asset& operator=(const Asset&) = delete;

        virtual const char* GetTypeName() const = 0;
        virtual uint32_t GetTypeVersion() const { return 1; }
        virtual const char* GetExtension() const { return AssetExtensions::Thebble; }

        virtual void Serialize(YAML::Node& data) const = 0;
        virtual bool Deserialize(const YAML::Node& data, uint32_t version) = 0;

        virtual void SerializeChunks(std::vector<BinaryAssetChunk>& chunks) const {}
        virtual bool DeserializeChunks(std::vector<BinaryAssetChunk> chunks, uint32_t version) { return true; }

        const GUID& GetID() const { return m_ID; }

        const std::string& GetCodeName() const { return m_CodeName; }
        void SetCodeName(const std::string& name);
        std::string GetCodeNameOrID() const;

        const std::filesystem::path& GetFilePath() const { return m_FilePath; }

        bool IsDirty() const { return m_Dirty; }
        void MarkDirty() { m_Dirty = true; }

    private:
        GUID m_ID = GUID::Generate();
        std::string m_CodeName;
        std::filesystem::path m_FilePath;
        bool m_Dirty = true;

        friend class AssetFile;
    };
}
