workspace "Nebula"
    startproject "CallOfTheForest"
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

project "CallOfTheForest"
    kind "ConsoleApp"
    NebulaApp()

    targetdir ("bin/" .. outputdir .. "/%{prj.name}")
    objdir ("bin-int/" .. outputdir .. "/%{prj.name}")
    location ("build")

    debugdir("./CallOfTheForest")

    defines { 'COTF_ASSET_DIR="' .. path.getabsolute("CallOfTheForest/assets") .. '"' }

    files
    {
        "CallOfTheForest/include/**.h",
        "CallOfTheForest/src/**.cpp"
    }

    externalincludedirs
    {
        "CallOfTheForest/include",
        "CallOfTheForest/src"
    }
