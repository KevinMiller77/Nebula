#include "Asset.h"

namespace Thane {
    void Asset::SetCodeName(const std::string& name) {
        if (name == m_CodeName)
            return;

        m_CodeName = name;
        MarkDirty();
    }

    std::string Asset::GetCodeNameOrID() const {
        return m_CodeName.empty() ? m_ID.ToString() : m_CodeName;
    }
}
