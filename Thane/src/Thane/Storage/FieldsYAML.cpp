#include "FieldsYAML.h"

#include <Core/ThaneCommon.h>

namespace Thane {
    LogStr( Line, " (line " );

    // Data from a save is a copy, which has no line numbers
    void WarnAboutUnknownValue(const YAML::Node& saved, std::string_view type) {
        std::string place = s_LoadedField.empty() ? "" : s_LoadedField + ": ";
        std::string line = saved.Mark().pos > 0 ? LogStr::Line + std::to_string(saved.Mark().line + 1) + ")" : "";

        LOG_WRN("[Storage] %s%s has no value \"%s\", so it is left out%s\n", place.c_str(), std::string(type).c_str(), saved.Scalar().c_str(), line.c_str());
    }
}
