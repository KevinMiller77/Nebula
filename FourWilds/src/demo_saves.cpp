#include <demo_saves.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <random>
#include <sstream>

#if defined(__APPLE__)
    #include <mach-o/dyld.h>
#endif

#include <Utils/FileIO.h>
#include <demo.h>
#include <demo_world.h>

using namespace Thane;

namespace Demo {
    static constexpr char DebugSaves[]    = "THANE_DEBUG_SAVES";
    static constexpr char GoesOnFrom[]    = "FOURWILDS_DEMO_FROM";
    static constexpr char KeptExtension[] = ".old";

    Str( Junk );

    static std::filesystem::path GetSavesFolder() {
        if (const char* folder = std::getenv(DebugSaves))
            return std::filesystem::u8path(folder);

#if defined(_WIN32)
        return std::filesystem::path(_wgetenv(L"APPDATA")) / PlayerFolder / "Saves";
#else
        return std::filesystem::path(std::getenv("HOME")) / "Library/Application Support" / PlayerFolder / "Saves";
#endif
    }

    std::filesystem::path GetSaveFile(const std::string& slot) {
        return GetSavesFolder() / (slot + ".save");
    }

    static std::filesystem::path GetKeptFile(const std::string& slot) {
        return GetSaveFile(slot) += KeptExtension;
    }

    static std::string ReadText(const std::filesystem::path& file) {
        std::string text;
        return std::filesystem::exists(file) && LoadFile(file, text) ? text : "";
    }

    std::string ReadSave(const std::string& slot) {
        return ReadText(GetSaveFile(slot));
    }

    std::string ReadKeptSave(const std::string& slot) {
        return ReadText(GetKeptFile(slot));
    }

    void OverwriteSave(const std::string& slot, const std::string& text) {
        SaveFile(GetSaveFile(slot), text);
    }

    void RemoveOldSaves() {
        for (const char* slot : { Str::Demo, Str::Again, Str::Old }) {
            std::error_code error;
            std::filesystem::remove(GetSaveFile(slot), error);
            std::filesystem::remove(GetKeptFile(slot), error);
        }
    }

    std::string Replace(std::string text, const std::string& from, const std::string& to) {
        const size_t place = text.find(from);
        if (place == std::string::npos)
            LOG_ERR("[Demo] The save has no \"%s\"\n", from.c_str());
        else
            text.replace(place, from.size(), to);

        return text;
    }

    std::string DamageRandomly(std::string text, uint32_t seed) {
        std::mt19937 random(seed);
        const size_t place = random() % text.size(), length = 1 + random() % 40;
        switch (random() % 4) {
            case 0: return text.substr(0, place);
            case 1: return text.erase(place, length);
            case 2: return text.insert(place, text.substr(random() % text.size(), length));
            default:
                for (int i = 0; i < 5; i++)
                    text[random() % text.size()] = (char)(random() % 256);
                return text;
        }
    }

    std::vector<Entity> FindKept() {
        Scene* scene = Scenes::GetCurrent();
        std::vector<Entity> things;
        for (entt::entity handle : scene->GetView<PersistentComponent>())
            things.push_back({ handle, scene });

        return things;
    }

    Entity AddKept(const std::string& name, const std::string& sprite, const Vec2f& place) {
        Entity thing = AddThing(*Scenes::GetCurrent(), name, sprite, place);
        thing.AddComponent<PersistentComponent>();

        return thing;
    }

    static std::string Describe(Entity entity) {
        const TransformComponent place = entity.GetWorldTransform();
        std::ostringstream text;
        text.precision(4);
        text << std::fixed << entity.GetName() << ' ' << GetIDText(entity) << " in " << (entity.GetParent() ? GetIDText(entity.GetParent()) : "-");
        text << " at " << place.Translation.X << ' ' << place.Translation.Y << " turned " << place.Rotation.Z << " size " << place.Scale.X << ' ' << place.Scale.Y;

        if (entity.HasComponent<Hits>())
            text << " hits " << entity.GetComponent<Hits>().Left;
        if (entity.HasComponent<SpriteRendererComponent>()) {
            const Ref<Sprite> sprite = entity.GetComponent<SpriteRendererComponent>().Sprite.Get();
            text << " looks like " << (sprite && !entity.HasComponent<SpriteAnimatorComponent>() ? sprite->GetCodeName() : "a person");
        }

        return text.str();
    }

    std::vector<std::string> DescribeKeptThings() {
        std::vector<std::string> things = { Scenes::GetCurrentName() };
        for (Entity thing : FindKept())
            things.push_back(Describe(thing));

        std::sort(things.begin() + 1, things.end());

        return things;
    }

    bool IsSame(const std::vector<std::string>& before, const std::vector<std::string>& after) {
        for (const std::string& thing : before) {
            if (std::find(after.begin(), after.end(), thing) == after.end())
                LOG_ERR("[Demo] Lost: %s\n", thing.c_str());
        }

        for (const std::string& thing : after) {
            if (std::find(before.begin(), before.end(), thing) == before.end())
                LOG_ERR("[Demo] New: %s\n", thing.c_str());
        }

        return before == after;
    }

    // Something that is put into another gets its own name as its kept name when it is loaded. That is the same game
    static std::string ReadWithoutKeptNames(const std::string& slot) {
        std::istringstream lines(ReadSave(slot));
        std::string text, line;
        bool isInPersistent = false;
        while (std::getline(lines, line)) {
            if (!isInPersistent || line.find(" Name: ") == std::string::npos)
                text += line + '\n';
            isInPersistent = line.ends_with(" Persistent:");
        }

        return text;
    }

    bool IsSameSave(const std::string& slot, const std::string& other) {
        const std::string text = ReadWithoutKeptNames(slot), otherText = ReadWithoutKeptNames(other);
        const auto [here, there] = std::mismatch(text.begin(), text.end(), otherText.begin(), otherText.end());
        if (here == text.end() && there == otherText.end())
            return !text.empty();

        const size_t place = here - text.begin(), start = place > 200 ? place - 200 : 0;
        LOG_ERR("[Demo] %s and %s differ:\n%s\n--- and ---\n%s\n", slot.c_str(), other.c_str(), text.substr(start, 400).c_str(), otherText.substr(start, 400).c_str());

        return false;
    }

    // All but the hero, who walks through the demo
    void WreckScene() {
        Scene* scene = Scenes::GetCurrent();
        const std::vector<Entity> things = FindKept();
        const Entity hero = FindPersistent(Str::Hero);
        for (size_t i = 0; i < things.size(); i++) {
            if (!things[i].IsValid() || things[i] == hero)
                continue;

            if (i % 2 == 0) {
                scene->RemoveEntity(things[i]);
                continue;
            }

            Entity thing = things[i];
            thing.ClearParent();
            Place(thing, { 2.0f + i % 16, 2.5f });
            thing.GetComponent<TransformComponent>().Rotation.Z = 2.0f;
            if (thing.HasComponent<Hits>())
                thing.GetComponent<Hits>().Left = 0;
        }

        for (int i = 0; i < 3; i++) {
            Entity junk = AddThing(*scene, Str::Junk, Str::Barrel, { 7.0f + 2.0f * i, 9.5f });
            junk.AddComponent<PersistentComponent>("", i == 0 ? Reach::EveryScene : Reach::ThisScene);
            if (i == 1)
                junk.SetParent(hero);
        }

        Place(hero, { 10.0f, 9.0f });
        Storage::Get(Lifetime::Playthrough).GetValues().Set(Str::Junk, true);
    }

    static const std::vector<std::pair<std::string, Variables::Value>>& GetOddValues() {
        static const std::vector<std::pair<std::string, Variables::Value>> values = {
            { "Quotes",       std::string("She said \"no\": it's # 1 - [really] {yes} & *") },
            { "Lines",        std::string("one\ntwo\n\n  three\t.") },
            { "Umlauts",      std::string("\xC3\xA4\xC3\xB6\xC3\xBC \xE6\x97\xA5\xE6\x9C\xAC") },
            { "Looks true",   std::string("true") },
            { "Looks whole",  std::string("12") },
            { "Looks half",   std::string("0.5") },
            { "Looks null",   std::string("~") },
            { "Nothing",      std::string() },
            { "Spaces",       std::string("  a  ") },
            { "Name: odd #1", true },
            { "Biggest",      std::numeric_limits<int>::max() },
            { "Smallest",     std::numeric_limits<int>::min() },
            { "Tenth",        0.1f },
            { "Whole float",  3.0f },
            { "Huge",         3.0e38f },
            { "Two",          Vec2f(0.1f, -2.0f) },
            { "Three",        Vec3f(1.0f, 0.3f, -7.25f) }
        };

        return values;
    }

    void SetOddValues(Variables& values) {
        for (const auto& [name, value] : GetOddValues())
            values.Set(name, value);
    }

    bool HasOddValues(const Variables& values) {
        bool hasAll = true;
        for (const auto& [name, value] : GetOddValues()) {
            const bool isSame = std::visit([&, &name = name](const auto& wanted) {
                using Kind = std::decay_t<decltype(wanted)>;
                const Kind found = values.Get(name, Kind());
                if constexpr (std::is_same_v<Kind, Vec2f>)
                    return values.Has(name) && found.X == wanted.X && found.Y == wanted.Y;
                else if constexpr (std::is_same_v<Kind, Vec3f>)
                    return values.Has(name) && found.X == wanted.X && found.Y == wanted.Y && found.Z == wanted.Z;
                else
                    return values.Has(name) && found == wanted;
            }, value);

            if (!isSame)
                LOG_ERR("[Demo] The value \"%s\" isn't the same\n", name.c_str());
            hasAll &= isSame;
        }

        return hasAll;
    }

    Progress GetProgress() {
        Progress progress;
        if (const char* text = std::getenv(GoesOnFrom))
            std::sscanf(text, "%zu:%zu:%zu", &progress.Step, &progress.Yes, &progress.No);

        return progress;
    }

    static void SetProgress(const Progress& progress) {
        const std::string text = std::to_string(progress.Step) + ":" + std::to_string(progress.Yes) + ":" + std::to_string(progress.No);
#if defined(_WIN32)
        _putenv_s(GoesOnFrom, text.c_str());
#else
        setenv(GoesOnFrom, text.c_str(), 1);
#endif
    }

    static void StartProgram() {
#if defined(_WIN32)
        const std::string command = "start \"\" \"" + std::string(__argv[0]) + "\"";
#else
        char path[4096];
        uint32_t size = sizeof(path);
        if (_NSGetExecutablePath(path, &size) != 0)
            return;

        const std::string command = "\"" + std::string(path) + "\" &";
#endif
        std::system(command.c_str());
    }

    // The next one starts when this one is all gone, and has written its last saves
    void CloseAndStartAgain(const Progress& progress) {
        SetProgress(progress);
        std::atexit(StartProgram);
        Application::Get()->RequestExit();
    }

    void CrashAndStartAgain(const Progress& progress) {
        SetProgress(progress);
        StartProgram();
        std::_Exit(1);
    }
}
