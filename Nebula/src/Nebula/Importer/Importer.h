#pragma once

#include <Core/Files.h>
#include "MeshImporter.h"

namespace Thane {
    namespace Importer {
        Ref<ThaneFile> ImportFile(const std::string& filepath);
    }
}