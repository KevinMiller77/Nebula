#pragma once

#include <cstdio>
#include <filesystem>
#include <string>

#include <Utils/Logging.h>

namespace Thane{
    std::string ReplaceAll(std::string str, const std::string& from, const std::string& to);
    class VFS
    {
    public:
        static void Init();


        static bool Mount(const std::string root);
        static void Unmount();

        static bool IsMounted();
        static std::string GetRoot();
        static std::string AbsolutePath(std::string path);
        static std::string Path(std::string path);

        static bool Exists(std::string path, bool absolutePath = false);
        static bool IsDir(std::string path, bool absolutePath = false);
        static bool IsFile(std::string path, bool absolutePath = false);


        static void freopen(std::string file, const char* mode, FILE* stream);

    private:
        static bool Mounted;
        static std::string AbsoluteRoot;
    };
}