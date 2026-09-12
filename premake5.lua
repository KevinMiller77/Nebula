workspace "Nebula"
    architecture "arm64"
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

    outputdir = "%{cfg.buildcfg}/%{cfg.system}%{cfg.architecture}"
    
    group "Dependencies"
        include "Nebula/ext/glad"
        include "Nebula/ext/imgui"
        include "Nebula/ext/yaml-cpp"
        include "Nebula/ext/nfd"
        include "Nebula/ext/imguizmo"
        include "Nebula/ext/SPIRV-Cross"
        include "Nebula/ext/GenericCodeGen"
        include "Nebula/ext/OGLCompiler"
        include "Nebula/ext/OSDependent"
        include "Nebula/ext/MachineIndependent"
        include "Nebula/ext/SPIRV"
        include "Nebula/ext/SPVRemapper"
        include "Nebula/ext/glslang"
        include "Nebula/ext/glslang-default-resource-limits"
        include "Nebula/ext/SPIRV-Tools"
        include "Nebula/ext/SPIRV-Tools-opt"
        include "Nebula/ext/shaderc_util"
        include "Nebula/ext/shaderc"
        group ""
        
project "NebulaEngine"
    kind "StaticLib"
    language "C++"
    cppdialect "C++17"
    staticruntime "on"
    
    targetdir ("bin/" .. outputdir .. "/%{prj.name}")
    objdir ("bin-int/" .. outputdir .. "/%{prj.name}")
    location ("build")


    -- pchheader("Nebula/Nebula_pch.h")
    -- pchsource("Nebula/src/Nebula_pch.h")

    files
    {
        "Nebula/src/Nebula/**.h",
        "Nebula/src/Nebula/**.cpp",
        "Nebula/src/Platform/**.h",
        "Nebula/src/Platform/**.cpp"
    }

    defines
    {
        "_CRT_SECURE_NO_WARNINGS",
        "AL_LIBTYPE_STATIC"
    }

    externalincludedirs
    {
        "Nebula/",
        "Nebula/src",
        "Nebula/src/Nebula",
        "Nebula/include",
        "Nebula/ext",
        "Nebula/ext/stb_image/",
        "Nebula/ext/miniaudio",
        "Nebula/ext/imgui",
        "Nebula/ext/imguizmo",
        "Nebula/ext/glad/include",
        "Nebula/ext/yaml-cpp/include",
        "Nebula/ext/nfd/src/include",
        "Nebula/ext/SPIRV-Cross/",
        "Nebula/ext/shaderc/libshaderc/include",
        "Nebula/ext/shaderc/libshaderc_util/include",
    }

    links
    {
        "imgui",
        "imguizmo",
        "glad",
        "yaml-cpp",
        "nfd",
        "SPIRV-Cross",
        "GenericCodeGen",
        "OGLCompiler",
        "OSDependent",
        "MachineIndependent",
        "SPIRV",
        "SPVRemapper",
        "glslang",
        "glslang-default-resource-limits",
        "SPIRV-Tools",
        "SPIRV-Tools-opt",
        "shaderc_util",
        "shaderc"
    }

    filter "system:windows"
        links
        {
            "opengl32",
            "dwmapi"
        }
        files 
        {
            "Nebula/ext/imgui/backends/imgui_impl_win32.cpp"
        }

    filter "system:linux"
        defines
        {
            "_LIBS_SUPPLIED"
        }
        links
        {
            "X11",
            "GL",
            "GLU",
            "dl"
        }
    
    filter "system:macosx"
        files {
            "Nebula/ext/imgui/backends/imgui_impl_osx.mm",
            "Nebula/ext/imgui/backends/imgui_impl_metal.mm",
            "Nebula/src/**.m",
            "Nebula/src/**.mm",
        }

    filter "configurations:Debug"
        defines "NEB_DEBUG"
        runtime "Debug"
        symbols "on"

    filter "configurations:Release"
        defines "NEB_RELEASE"
        runtime "Release"
        optimize "on"

project "NebulaStudio"
    kind "ConsoleApp"
    language "C++"
    cppdialect "C++17"
    staticruntime "on"  
    
    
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

    defines
    {
        "_CRT_SECURE_NO_WARNINGS",
        "FT2_BUILD_LIBRARY"
    }

    externalincludedirs
    {
        "NebulaStudio/src",
        "NebulaStudio/src/Nebula",
        "NebulaStudio/include",
        "Nebula",

        "Nebula/ext",
        "Nebula/ext/imgui",
        "Nebula/ext/imguizmo",
        "Nebula/ext/stb_image/",
        "Nebula/ext/yaml-cpp/include",
        "Nebula/ext/nfd/src/include",

        "Nebula/include",
        "Nebula/src/Nebula"
    }

    links
    {
        "NebulaEngine"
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
        buildoptions {
            "-stdlib=libc++",
            "-F /Applications/Xcode.app/Contents/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/System/Library/Frameworks/",
        }

        linkoptions {
            "-F /Applications/Xcode.app/Contents/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/System/Library/Frameworks/"
        }

        externalincludedirs
        {
            "NebulaStudio/src/Platform/MacOS",
        }
        
        defines
        {
            "_LIBS_SUPPLIED"
        }
        
        links
        {
            "Foundation.framework",
            "Metal.framework",
            "MetalKit.framework", 
            "AppKit.framework",
            "QuartzCore.framework",
            "Foundation.framework",
            "CoreGraphics.framework",
            "GameController.framework",
            "Carbon.framework",
            "CoreFoundation.framework",
            "CoreAudio.framework",
            "AudioToolbox.framework",
            "pthread",
            "imgui",
            "imguizmo",
            "glad",
            "yaml-cpp",
            "nfd",
            "SPIRV-Cross",
            "GenericCodeGen",
            "OGLCompiler",
            "OSDependent",
            "MachineIndependent",
            "SPIRV",
            "SPVRemapper",
            "glslang",
            "glslang-default-resource-limits",
            "SPIRV-Tools",
            "SPIRV-Tools-opt",
            "shaderc_util",
            "shaderc",
        }


    filter "system:linux"
        defines
        {
            "_LIBS_SUPPLIED"
        }
        
        links
        {
            "X11",
            "GL",
            "GLU",
            "dl",
            "pthread",
            "imgui",
            "imguizmo",
            "glad",
            "yaml-cpp",
            "nfd",
            "SPIRV-Cross",
            "GenericCodeGen",
            "OGLCompiler",
            "OSDependent",
            "MachineIndependent",
            "SPIRV",
            "SPVRemapper",
            "glslang",
            "glslang-default-resource-limits",
            "SPIRV-Tools",
            "SPIRV-Tools-opt",
            "shaderc_util",
            "shaderc",
        }

    filter "configurations:Debug"
        defines "NEB_DEBUG"
        runtime "Debug"
        symbols "on"

    filter "configurations:Release"
        defines "NEB_RELEASE"
        runtime "Release"
        optimize "on"

project "CallOfTheForest"
    kind "ConsoleApp"
    language "C++"
    cppdialect "C++17"
    staticruntime "on"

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
        "CallOfTheForest/src",
        "Nebula",
        "Nebula/include",
        "Nebula/src/Nebula",
        "Nebula/ext",
        "Nebula/ext/imgui",
        "Nebula/ext/imguizmo",
        "Nebula/ext/stb_image/",
        "Nebula/ext/yaml-cpp/include",
        "Nebula/ext/nfd/src/include"
    }

    links
    {
        "NebulaEngine"
    }

    filter "system:macosx"
        buildoptions {
            "-stdlib=libc++",
            "-F /Applications/Xcode.app/Contents/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/System/Library/Frameworks/",
        }

        linkoptions {
            "-F /Applications/Xcode.app/Contents/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/System/Library/Frameworks/"
        }

        defines
        {
            "_LIBS_SUPPLIED"
        }

        links
        {
            "Foundation.framework",
            "Metal.framework",
            "MetalKit.framework",
            "AppKit.framework",
            "QuartzCore.framework",
            "CoreGraphics.framework",
            "GameController.framework",
            "Carbon.framework",
            "CoreFoundation.framework",
            "CoreAudio.framework",
            "AudioToolbox.framework",
            "pthread",
            "imgui",
            "imguizmo",
            "glad",
            "yaml-cpp",
            "nfd",
            "SPIRV-Cross",
            "GenericCodeGen",
            "OGLCompiler",
            "OSDependent",
            "MachineIndependent",
            "SPIRV",
            "SPVRemapper",
            "glslang",
            "glslang-default-resource-limits",
            "SPIRV-Tools",
            "SPIRV-Tools-opt",
            "shaderc_util",
            "shaderc",
        }

    filter "configurations:Debug"
        defines "NEB_DEBUG"
        runtime "Debug"
        symbols "on"

    filter "configurations:Release"
        defines "NEB_RELEASE"
        runtime "Release"
        optimize "on"
