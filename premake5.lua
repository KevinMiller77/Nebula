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

project "Tests"
    kind "ConsoleApp"
    ThaneApp()

    targetdir ("bin/" .. outputdir .. "/%{prj.name}")
    objdir ("bin-int/" .. outputdir .. "/%{prj.name}")
    location ("build")

    files { "Tests/src/**.cpp" }

    externalincludedirs { "Thane/ext/doctest" }
