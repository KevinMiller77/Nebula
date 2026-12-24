#include "PromptSet.h"

#include <yaml-cpp/yaml.h>

#include <Asset/AssetRefYAML.h>
#include <Core/EngineAssets.h>
#include <Core/ThaneCommon.h>
#include <Utils/Logging.h>

namespace Thane {
    Str( EngineSource );
    Str( Texture      );

    Str( CellSize     );
    Str( Cells        );

    Ref<PromptSet> PromptSet::Create(const Ref<TextureAsset>& texture, int cellSize) {
        Ref<PromptSet> set = CreateRef<PromptSet>();
        set->m_Texture = texture;
        set->m_CellSize = cellSize;

        return set;
    }

    void PromptSet::SetCell(const InputCode& input, const PromptCell& cell) {
        m_Cells.insert_or_assign(input, cell);
        m_Pictures.erase(input);
        MarkDirty();
    }

    Image PromptSet::LoadSheet() const {
        if (!m_EngineSource.empty())
            return Image::Load(EngineAssets::Path(m_EngineSource));

        return m_Texture.Get() ? Image::Decode(m_Texture.Get()->GetFile()) : Image();
    }

    const Image& PromptSet::GetSheet() const {
        if (m_Sheet)
            return *m_Sheet;

        m_Sheet = LoadSheet();
        if (!m_Sheet->Loaded)
            LOG_ERR("[Prompts] %s has no picture to cut from\n", GetFilePath().u8string().c_str());

        return *m_Sheet;
    }

    // Cells are counted from the top left, and a region from the bottom left, like the rows of a texture.
    std::optional<Recti> PromptSet::GetRegion(const InputCode& input) const {
        auto found = m_Cells.find(input);
        if (found == m_Cells.end())
            return std::nullopt;

        const Image& sheet = GetSheet();
        const PromptCell& cell = found->second;
        Recti region { cell.Column * m_CellSize, (int)sheet.Height - (cell.Row + 1) * m_CellSize, cell.ColumnCount * m_CellSize, m_CellSize };

        bool isInSheet = m_CellSize > 0 && cell.Column >= 0 && cell.Row >= 0 && cell.ColumnCount > 0 && region.Left + region.Width <= (int)sheet.Width && region.Bottom >= 0;
        return sheet.Loaded && isInSheet ? std::optional<Recti>(region) : std::nullopt;
    }

    Ref<Texture2D> PromptSet::GetPicture(const InputCode& input) const {
        auto known = m_Pictures.find(input);
        if (known != m_Pictures.end())
            return known->second;

        Ref<Texture2D>& picture = m_Pictures[input];
        std::optional<Recti> region = GetRegion(input);
        if (!region) {
            if (m_Cells.count(input) > 0 && GetSheet().Loaded)
                LOG_ERR("[Prompts] %s: The cell of %s is outside the picture\n", GetFilePath().u8string().c_str(), input.GetName().c_str());

            return nullptr;
        }

        if (!m_SheetTexture) {
            m_SheetTexture = Texture2D::CreateWithMipMaps(GetSheet());
            m_Sheet->Pixels = {};
        }

        picture = m_SheetTexture->GetSubTexture(region->Left, region->Bottom, region->Width, region->Height);
        return picture;
    }

    static YAML::Node WriteCell(const PromptCell& cell) {
        YAML::Node saved;
        saved.SetStyle(YAML::EmitterStyle::Flow);

        saved.push_back(cell.Column);
        saved.push_back(cell.Row);
        if (cell.ColumnCount != 1)
            saved.push_back(cell.ColumnCount);

        return saved;
    }

    void PromptSet::Serialize(YAML::Node& data) const {
        if (m_EngineSource.empty())
            data[Str::Texture] = m_Texture;
        else
            data[Str::EngineSource] = m_EngineSource;

        data[Str::CellSize] = m_CellSize;
        for (const auto& [input, cell] : m_Cells)
            data[Str::Cells][input.GetName()] = WriteCell(cell);
    }

    // A column and a row, and for a wide key how many columns it covers: [4, 0] or [4, 0, 2].
    std::optional<PromptCell> PromptSet::ReadCell(const YAML::Node& saved) {
        if (!saved.IsSequence() || saved.size() < 2 || saved.size() > 3)
            return std::nullopt;

        try {
            int columnCount = saved.size() == 3 ? saved[2].as<int>() : 1;
            if (columnCount < 1)
                return std::nullopt;

            return PromptCell { saved[0].as<int>(), saved[1].as<int>(), columnCount };
        } catch (const YAML::Exception&) {
            return std::nullopt;
        }
    }

    bool PromptSet::Deserialize(const YAML::Node& data, uint32_t version) {
        std::string file = GetFilePath().u8string();

        m_CellSize = data[Str::CellSize].as<int>(0);
        if (m_CellSize <= 0) {
            LOG_ERR("[Prompts] %s: %s must be a whole number above zero\n", file.c_str(), Str::CellSize);
            return false;
        }

        for (const auto& saved : data[Str::Cells]) {
            std::string name = saved.first.as<std::string>();
            InputCode input = InputCode::FromName(name);
            if (!input.IsKnown())
                LOG_ERR("[Prompts] %s: %s isn't an input. Did you mean %s?\n", file.c_str(), name.c_str(), InputCode::FindSimilarName(name).c_str());

            std::optional<PromptCell> cell = ReadCell(saved.second);
            if (cell)
                m_Cells.insert_or_assign(input, *cell);
            else
                LOG_ERR("[Prompts] %s: %s needs a column and a row, like [4, 0], or [4, 0, 2] for a wide key\n", file.c_str(), name.c_str());
        }

        if (data[Str::EngineSource])
            m_EngineSource = data[Str::EngineSource].as<std::string>();
        else
            m_Texture = data[Str::Texture].as<AssetRef<TextureAsset>>();

        return true;
    }
}
