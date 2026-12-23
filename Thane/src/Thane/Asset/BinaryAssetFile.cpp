#include "BinaryAssetFile.h"

#include <cstring>

namespace Thane {
    template<typename T>
    static void AppendStruct(std::string& contents, const T& data) {
        contents.append(reinterpret_cast<const char*>(&data), sizeof(T));
    }

    template<typename T>
    static bool ReadStruct(std::istream& file, T& data) {
        return static_cast<bool>(file.read(reinterpret_cast<char*>(&data), sizeof(T)));
    }

    // Text or bytes, with the size in front
    template<typename T>
    static void AppendSized(std::string& contents, const T& data) {
        AppendStruct(contents, static_cast<uint64_t>(data.size()));
        contents.append(data.begin(), data.end());
    }

    template<typename T>
    static bool ReadSized(std::istream& file, uint64_t fileSize, T& data) {
        uint64_t size = 0;
        if (!ReadStruct(file, size) || size > fileSize)
            return false;

        data.resize(size);
        return static_cast<bool>(file.read(reinterpret_cast<char*>(data.data()), size));
    }

    static uint64_t GetFileSize(std::istream& file) {
        file.seekg(0, std::ios::end);
        uint64_t size = static_cast<uint64_t>(file.tellg());
        file.seekg(0);

        return size;
    }

    bool BinaryAssetFile::IsBinary(std::istream& file) {
        BinaryAssetHeader expected, header;
        bool binary = ReadStruct(file, header) && std::memcmp(header.Magic, expected.Magic, sizeof(header.Magic)) == 0;

        file.clear();
        file.seekg(0);

        return binary;
    }

    std::string BinaryAssetFile::Write(const std::string& yaml, const std::vector<BinaryAssetChunk>& chunks) {
        BinaryAssetHeader header;
        header.ChunkCount = chunks.size();

        std::string contents;
        AppendStruct(contents, header);
        AppendSized(contents, yaml);

        for (const BinaryAssetChunk& chunk : chunks) {
            AppendSized(contents, chunk.Name);
            AppendSized(contents, chunk.Data);
        }

        return contents;
    }

    bool BinaryAssetFile::Read(std::istream& file, std::string& yaml, std::vector<BinaryAssetChunk>* chunks) {
        const uint64_t fileSize = GetFileSize(file);

        BinaryAssetHeader header;
        if (!ReadStruct(file, header) || header.Version > BinaryAssetHeader().Version || !ReadSized(file, fileSize, yaml))
            return false;

        if (!chunks)
            return true;

        for (uint64_t i = 0; i < header.ChunkCount; i++) {
            BinaryAssetChunk chunk;
            if (!ReadSized(file, fileSize, chunk.Name) || !ReadSized(file, fileSize, chunk.Data))
                return false;

            chunks->push_back(std::move(chunk));
        }

        return true;
    }
}
