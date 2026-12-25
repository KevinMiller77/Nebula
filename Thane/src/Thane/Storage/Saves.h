#pragma once

#include <filesystem>
#include <optional>
#include <string>

#include <Core/Ref.h>

namespace Thane {
    class SceneTransition;
    class StorageSnapshot;
    struct SaveRequest;

    struct SaveFinished {
        const std::string& Slot;
        bool Worked;
    };

    class Saves {
    public:
        static void Use(const std::filesystem::path& folder);

        static bool Write(const std::string& slot);
        static bool Load(const std::string& slot, const Ref<SceneTransition>& transition = nullptr);
        static bool Remove(const std::string& slot);
        static bool Exists(const std::string& slot);

        static void Start(const std::string& slot);
        static void ApplyRequests();
        static void Shutdown();

    private:
        static std::string FindSnapshotProblem(const StorageSnapshot& snapshot);
        static std::optional<StorageSnapshot> ReadSnapshot(const std::string& slot);
        static std::optional<StorageSnapshot> ReadSave(const std::string& slot);
        static void LoadSave(const SaveRequest& request);
    };
}
