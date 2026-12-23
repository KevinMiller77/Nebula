workspace "Thane"
    startproject "FourWilds"
    configurations 
    { 
        "Debug",
        "Release"
    }

    multiprocessorcompile "On"

    filter "system:macosx"
        architecture "arm64"

    filter "system:windows or system:linux"
        architecture "x86_64"

    filter {}

include "Thane"

project "FourWilds"
    kind "ConsoleApp"
    ThaneApp()

    targetdir ("bin/" .. outputdir .. "/%{prj.name}")
    objdir ("bin-int/" .. outputdir .. "/%{prj.name}")
    location ("build")

    debugdir("./FourWilds")

    defines { 'FOURWILDS_PROJECT="' .. path.getabsolute("FourWilds/FourWilds.thane") .. '"' }

    files
    {
        "FourWilds/include/**.h",
        "FourWilds/src/**.cpp"
    }

    externalincludedirs
    {
        "FourWilds/include",
        "FourWilds/src"
    }

project "Thane"
    kind "ConsoleApp"
    ThaneApp()

    targetdir ("bin/" .. outputdir .. "/%{prj.name}")
    objdir ("bin-int/" .. outputdir .. "/%{prj.name}")
    location ("build")

    files
    {
        "Tools/src/**.h",
        "Tools/src/**.cpp"
    }

project "Tests"
    kind "ConsoleApp"
    ThaneApp()

    targetdir ("bin/" .. outputdir .. "/%{prj.name}")
    objdir ("bin-int/" .. outputdir .. "/%{prj.name}")
    location ("build")

    files { "Tests/src/**.cpp", "Tools/src/**.cpp" }
    removefiles { "Tools/src/main.cpp" }

    externalincludedirs { "Thane/ext/doctest", "Tools/src" }
