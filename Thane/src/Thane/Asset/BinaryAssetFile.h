#pragma once

#include <cstdint>
#include <istream>
#include <string>
#include <vector>

#include <Asset/BinaryAssetChunk.h>

namespace Thane {
    // A binary thebble is this, the YAML, then each chunk's name and data.
    // The YAML, names and data each have their size (u64) in front
    struct BinaryAssetHeader {
        char Magic[7] = { 'T', 'H', 'E', 'B', 'B', 'L', 'E' };
        uint8_t Version = 1;

        uint64_t ChunkCount = 0;
    };

    class BinaryAssetFile {
    public:
        // Leaves the file at its start
        static bool IsBinary(std::istream& file);

        static std::string Write(const std::string& yaml, const std::vector<BinaryAssetChunk>& chunks);
        // Without chunks, reads only the YAML
        static bool Read(std::istream& file, std::string& yaml, std::vector<BinaryAssetChunk>* chunks);
    };
}
