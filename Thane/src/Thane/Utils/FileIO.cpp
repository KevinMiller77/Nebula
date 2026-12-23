#include "FileIO.h"

#include <algorithm>
#include <cstdio>
#include <fstream>

#include <Utils/GUID.h>
#include <Utils/Logging.h>

#if defined(_WIN32)
#include <io.h>
#else
#include <unistd.h>
#endif

namespace Thane {
    static constexpr char s_TemporaryExtension[] = ".tmp";

    static FILE* OpenForWriting(const std::filesystem::path& path) {
#if defined(_WIN32)
        return _wfopen(path.c_str(), L"wb");
#else
        return fopen(path.c_str(), "wb");
#endif
    }

    static bool FlushToDisk(FILE* file) {
        if (fflush(file) != 0)
            return false;

#if defined(_WIN32)
        return _commit(_fileno(file)) == 0;
#else
        return fsync(fileno(file)) == 0;
#endif
    }

    static bool WriteAll(const std::filesystem::path& path, const std::string& contents) {
        FILE* file = OpenForWriting(path);
        if (!file)
            return false;

        bool written = fwrite(contents.data(), 1, contents.size(), file) == contents.size();
        written = FlushToDisk(file) && written;

        return fclose(file) == 0 && written;
    }

    template<typename Contents>
    static bool ReadAll(const std::filesystem::path& path, Contents& contents) {
        std::ifstream file(path, std::ios::binary);
        std::error_code error;
        uintmax_t size = std::filesystem::file_size(path, error);

        if (!file || error) {
            LOG_ERR("[FileIO] Couldn't open %s\n", path.u8string().c_str());
            return false;
        }

        contents.resize((size_t)size);
        file.read((char*)contents.data(), (std::streamsize)size);

        return file.good();
    }

    bool LoadFile(const std::filesystem::path& path, std::string& contents) {
        return ReadAll(path, contents);
    }

    bool LoadFile(const std::filesystem::path& path, std::vector<uint8_t>& contents) {
        return ReadAll(path, contents);
    }

    std::vector<std::filesystem::path> ListVisibleFiles(const std::filesystem::path& folder) {
        std::vector<std::filesystem::path> files;

        std::error_code error;
        std::filesystem::recursive_directory_iterator file(folder, error), end;
        for (; !error && file != end; file.increment(error)) {
            bool isHidden = file->path().filename().u8string()[0] == '.';
            if (isHidden)
                file.disable_recursion_pending();
            else if (!file->is_directory(error))
                files.push_back(file->path());
        }

        if (error)
            LOG_ERR("[FileIO] Couldn't read all of %s: %s\n", folder.u8string().c_str(), error.message().c_str());

        std::sort(files.begin(), files.end());

        return files;
    }

    bool SaveFile(const std::filesystem::path& path, const std::string& contents) {
        std::error_code error;
        if (path.has_parent_path())
            std::filesystem::create_directories(path.parent_path(), error);

        // In the same folder, because a rename only replaces a file in one step within a disk
        std::filesystem::path temporary = path;
        temporary += "." + GUID::Generate().ToString() + s_TemporaryExtension;

        if (!WriteAll(temporary, contents)) {
            LOG_ERR("[FileIO] Couldn't write %s\n", path.u8string().c_str());
            std::filesystem::remove(temporary, error);
            return false;
        }

        std::filesystem::rename(temporary, path, error);
        if (error) {
            LOG_ERR("[FileIO] Couldn't replace %s: %s\n", path.u8string().c_str(), error.message().c_str());
            std::filesystem::remove(temporary, error);
            return false;
        }

        return true;
    }
}
