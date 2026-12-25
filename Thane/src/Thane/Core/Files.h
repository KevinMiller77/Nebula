#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include <Core/Ref.h>

namespace Thane {

    enum class FileType {
        None,
        Sound,
        Image,
        Mesh,
        Text,
        Binary
    };

    const std::unordered_map<FileType, std::vector<std::string>> iFileExtensions = { { FileType::Sound, {"wav", "mp3", "flac", "ogg"} } , { FileType::Image, {"bmp", "png", "jpg"} }, { FileType::Mesh, {"fbx", "obj"} }, { FileType::Text, {"txt"} }, { FileType::Binary, {"bin"} } }; 

    FileType GetFileTypeByName(std::string name);

    class ThaneFile {
    public:
        FileType type;
        std::string filepath;

    };

    struct iMeshScene;
    class MeshFile : public ThaneFile {
    public:
        Ref<iMeshScene> meshScene;        
    };

}