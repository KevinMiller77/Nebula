workspace "Nebula"
    startproject "NebulaStudio"
    configurations 
    { 
        "Debug",
        "Release"
    }

    flags
    {
        "MultiProcessorCompile"
    }

    filter "system:macosx"
        architecture "arm64"

    filter "system:windows or system:linux"
        architecture "x86_64"

    filter {}

    outputdir = "%{cfg.buildcfg}/%{cfg.system}%{cfg.architecture}"

include "Nebula"

project "NebulaStudio"
    kind "ConsoleApp"
    NebulaApp()

    targetname("NebulaStudio")
    targetdir ("bin/" .. outputdir .. "/%{prj.name}")
    objdir ("bin-int/" .. outputdir .. "/%{prj.name}")
    location ("build")

    debugdir("./NebulaStudio")

    files
    {
        "NebulaStudio/src/**.h",
        "NebulaStudio/src/**.cpp"
    }

    externalincludedirs
    {
        "NebulaStudio/src",
        "NebulaStudio/include"
    }

    filter "system:windows"
        ignoredefaultlibraries
        {
            "user32", 
            "gdi32", 
            "shell32",
            "msvcrtd"
        }

    filter "system:macosx"
        externalincludedirs
        {
            "NebulaStudio/src/Platform/MacOS",
        }

    filter {}

project "CallOfTheForest"
    kind "ConsoleApp"
    NebulaApp()

    targetdir ("bin/" .. outputdir .. "/%{prj.name}")
    objdir ("bin-int/" .. outputdir .. "/%{prj.name}")
    location ("build")

    debugdir("./CallOfTheForest")

    files
    {
        "CallOfTheForest/src/**.h",
        "CallOfTheForest/src/**.cpp"
    }

    externalincludedirs
    {
        "CallOfTheForest/src"
    }
