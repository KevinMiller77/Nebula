#include "Saves.h"

#include <algorithm>
#include <deque>
#include <optional>
#include <set>
#include <utility>

#include <yaml-cpp/yaml.h>

#include <Core/ThaneCommon.h>
#include <Events/Events.h>
#include <Scene/Scenes.h>
#include <Storage/StorageSnapshot.h>
#include <Storage/StoredScene.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>

namespace Thane {
    Str( Save );

    LogStr( NoSave,        "it isn't a save" );
    LogStr( NewerEngine,   "it was saved by a newer version of Thane" );
    LogStr( NoPlaythrough, "it isn't the save of a playthrough" );
    LogStr( NoScene,       "its scene can't be loaded: " );

    static constexpr uint32_t s_FormatVersion = 1;
    static constexpr char s_Extension[]       = ".save";
    static constexpr char s_KeptExtension[]   = ".old";

    enum class SaveRequestKind { Write, Load, Remove };

    struct SaveRequest {
        SaveRequestKind Kind;
        std::string Slot;
        bool IsBeforeSwitch = false;

        std::optional<StorageSnapshot> Snapshot;
        Ref<SceneTransition> Transition;
    };

    struct SavesState {
        std::filesystem::path Folder;
        std::deque<SaveRequest> Requests;
        std::set<std::string> RefusedSlots;
    };

    static SavesState s_Saves;

    static std::filesystem::path GetSaveFile(const std::string& slot) {
        return s_Saves.Folder / std::filesystem::u8path(slot + s_Extension);
    }

    static bool CanUseSlot(const std::string& slot) {
        if (s_Saves.Folder.empty())
            LOG_ERR("[Saves] There is no folder for saves, so %s can't be used. The project's PlayerFolder needs a name that a folder can have\n", slot.c_str());
        else if (!IsPortableFileName(slot))
            LOG_ERR("[Saves] A save can't be called \"%s\", because a file can't\n", slot.c_str());
        else
            return true;

        return false;
    }

    static const SaveRequest* FindLastChange(const std::string& slot) {
        auto change = std::find_if(s_Saves.Requests.rbegin(), s_Saves.Requests.rend(), [&](const SaveRequest& request) { return request.Slot == slot && request.Kind != SaveRequestKind::Load; });
        return change != s_Saves.Requests.rend() ? &*change : nullptr;
    }

    static bool IsLoadAsked() {
        return std::any_of(s_Saves.Requests.begin(), s_Saves.Requests.end(), [](const SaveRequest& request) { return request.Kind == SaveRequestKind::Load; });
    }

    // A write or a removal that was asked for before a switch still belongs to the scene that is left
    static void AddRequest(SaveRequest request) {
        request.IsBeforeSwitch = request.Kind != SaveRequestKind::Load && !Scenes::IsSwitching() && !IsLoadAsked();

        std::deque<SaveRequest>& requests = s_Saves.Requests;
        bool isAskedTwice = !requests.empty() && request.Kind == SaveRequestKind::Write && requests.back().Kind == request.Kind &&
                            requests.back().Slot == request.Slot && requests.back().IsBeforeSwitch == request.IsBeforeSwitch;
        if (!isAskedTwice)
            requests.push_back(std::move(request));
    }

    static bool CanApply(const SaveRequest& request) {
        return request.IsBeforeSwitch || !Scenes::IsSwitching();
    }

    static std::string FindVersionProblem(const YAML::Node& saved) {
        uint32_t version = saved.IsMap() ? saved[Str::Save].as<uint32_t>(0) : 0;
        if (version == 0)
            return LogStr::NoSave;

        return version > s_FormatVersion ? LogStr::NewerEngine : "";
    }

    std::string Saves::FindSnapshotProblem(const StorageSnapshot& snapshot) {
        if (snapshot.GetLifetime() != Lifetime::Playthrough)
            return LogStr::NoPlaythrough;

        std::optional<StoredScene> scene = snapshot.GetScene();
        return scene && !Scenes::CanLoad(scene->Name) ? LogStr::NoScene + scene->Name : "";
    }

    std::optional<StorageSnapshot> Saves::ReadSnapshot(const std::string& slot) {
        std::string text;
        if (!LoadFile(GetSaveFile(slot), text))
            return std::nullopt;

        std::string problem;
        try {
            const YAML::Node saved = YAML::Load(text);
            problem = FindVersionProblem(saved);

            std::optional<StorageSnapshot> snapshot = problem.empty() ? StorageSnapshot::Load(saved) : std::nullopt;
            if (snapshot)
                problem = FindSnapshotProblem(*snapshot);
            if (problem.empty())
                return snapshot;
        } catch (const YAML::Exception& error) {
            problem = error.what();
        }

        LOG_ERR("[Saves] %s isn't loaded: %s\n", slot.c_str(), problem.c_str());

        return std::nullopt;
    }

    std::optional<StorageSnapshot> Saves::ReadSave(const std::string& slot) {
        std::optional<StorageSnapshot> snapshot = ReadSnapshot(slot);
        if (snapshot)
            s_Saves.RefusedSlots.erase(slot);
        else
            s_Saves.RefusedSlots.insert(slot);

        return snapshot;
    }

    // Another version of the game may still be able to load it
    static bool KeepRefusedSave(const std::string& slot) {
        if (!s_Saves.RefusedSlots.contains(slot))
            return true;

        const std::filesystem::path file = GetSaveFile(slot);
        std::filesystem::path kept = file;
        kept += s_KeptExtension;

        std::error_code error;
        if (std::filesystem::exists(file, error))
            std::filesystem::rename(file, kept, error);
        if (error) {
            LOG_ERR("[Saves] %s isn't written, because the save that couldn't be loaded can't be kept: %s\n", slot.c_str(), error.message().c_str());
            return false;
        }

        s_Saves.RefusedSlots.erase(slot);

        return true;
    }

    static bool WriteSave(const std::string& slot) {
        YAML::Node saved;
        saved[Str::Save] = s_FormatVersion;

        const YAML::Node playthrough = Storage::TakeSnapshot(Lifetime::Playthrough).Save();
        for (const auto& entry : playthrough)
            saved[entry.first.Scalar()] = entry.second;

        YAML::Emitter out;
        out << saved;

        if (!out.good()) {
            LOG_ERR("[Saves] %s isn't written: %s\n", slot.c_str(), out.GetLastError().c_str());
            return false;
        }

        return KeepRefusedSave(slot) && SaveFile(GetSaveFile(slot), std::string(out.c_str()) + '\n');
    }

    void Saves::LoadSave(const SaveRequest& request) {
        std::optional<StorageSnapshot> snapshot = request.Snapshot ? request.Snapshot : ReadSave(request.Slot);
        if (!snapshot)
            return;

        if (snapshot->GetScene())
            Scenes::SwitchToSnapshot(*snapshot, request.Transition);
        else if (Scenes::GetCurrent())
            Scenes::ReloadWithSnapshot(*snapshot, request.Transition);
        else
            Storage::Restore(*snapshot);
    }

    static void RemoveSave(const std::string& slot) {
        std::error_code error;
        std::filesystem::remove(GetSaveFile(slot), error);
        if (error)
            LOG_ERR("[Saves] Couldn't remove %s: %s\n", slot.c_str(), error.message().c_str());
        else
            s_Saves.RefusedSlots.erase(slot);
    }

    static SaveRequest TakeRequest() {
        SaveRequest request = std::move(s_Saves.Requests.front());
        s_Saves.Requests.pop_front();

        return request;
    }

    void Saves::Use(const std::filesystem::path& folder) {
        s_Saves = { folder };
    }

    bool Saves::Write(const std::string& slot) {
        if (!CanUseSlot(slot))
            return false;

        AddRequest({ SaveRequestKind::Write, slot });

        return true;
    }

    // Counts at the end of the frame. False if the save can't be loaded
    bool Saves::Load(const std::string& slot, const Ref<SceneTransition>& transition) {
        if (!CanUseSlot(slot))
            return false;

        const SaveRequest* change = FindLastChange(slot);
        bool isWritten = change && change->Kind == SaveRequestKind::Write;
        if (change && !isWritten)
            LOG_ERR("[Saves] %s isn't loaded, because it is being removed\n", slot.c_str());

        std::optional<StorageSnapshot> snapshot = change ? std::nullopt : ReadSave(slot);
        if (!isWritten && !snapshot)
            return false;

        AddRequest({ .Kind = SaveRequestKind::Load, .Slot = slot, .Snapshot = snapshot, .Transition = transition });

        return true;
    }

    bool Saves::Remove(const std::string& slot) {
        if (!CanUseSlot(slot))
            return false;

        AddRequest({ SaveRequestKind::Remove, slot });

        return true;
    }

    bool Saves::Exists(const std::string& slot) {
        if (const SaveRequest* change = FindLastChange(slot))
            return change->Kind == SaveRequestKind::Write;

        std::error_code error;
        return !s_Saves.Folder.empty() && IsPortableFileName(slot) && std::filesystem::exists(GetSaveFile(slot), error);
    }

    // A scene or a save that the game already asked for comes first
    void Saves::Start(const std::string& slot) {
        bool isUsable = !slot.empty() && CanUseSlot(slot);
        if (isUsable && !Scenes::IsSwitching() && !IsLoadAsked() && Exists(slot))
            Load(slot);

        ApplyRequests();
    }

    // Who hears SaveFinished may ask for the next save, so only those that waited before count
    void Saves::ApplyRequests() {
        for (size_t left = s_Saves.Requests.size(); left > 0 && CanApply(s_Saves.Requests.front()); left--) {
            SaveRequest request = TakeRequest();
            if (request.Kind == SaveRequestKind::Write)
                Events::Send(SaveFinished { request.Slot, WriteSave(request.Slot) });
            else if (request.Kind == SaveRequestKind::Load)
                LoadSave(request);
            else
                RemoveSave(request.Slot);
        }
    }

    // The app closes. Nothing is written once a load is on its way, or the game that was left would replace the loaded one
    void Saves::Shutdown() {
        bool isLoading = Scenes::IsWaitingForSnapshot();
        for (size_t left = s_Saves.Requests.size(); left > 0; left--) {
            SaveRequest request = TakeRequest();
            if (request.Kind == SaveRequestKind::Write)
                Events::Send(SaveFinished { request.Slot, !isLoading && WriteSave(request.Slot) });
            else if (request.Kind == SaveRequestKind::Remove)
                RemoveSave(request.Slot);
            else
                isLoading = true;
        }

        s_Saves = {};
    }
}
