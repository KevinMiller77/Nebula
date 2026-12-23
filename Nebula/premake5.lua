-- Engine module: include this from a workspace, then call NebulaApp() inside each app project.

NebulaDir = path.getabsolute(".")
NebulaRoot = path.getabsolute("..")

-- Premake 5.0 calls arm64 AARCH64; keep the ARM64 folder names scripts and docs use
if outputdir == nil then
    outputdir = '%{cfg.buildcfg}/%{cfg.system}%{cfg.architecture == "AARCH64" and "ARM64" or cfg.architecture}'
end

local function UsesOpenGL()
    return _TARGET_OS ~= "macosx"
end

-- Workspace-wide, so the engine, its dependencies and every app agree
filter "system:macosx"
    systemversion "14.0"
    linkoptions { "-mmacosx-version-min=14.0" }
    makesettings { "CC = /usr/bin/clang", "CXX = /usr/bin/clang++", "AR = /usr/bin/ar" }

filter {}

group "Dependencies"
    include "ext/imgui"
    include "ext/imguizmo"
    include "ext/yaml-cpp"
    include "ext/nfd"

    if UsesOpenGL() then
        include "ext/glad"
        include "ext/SPIRV-Cross"
        include "ext/GenericCodeGen"
        include "ext/OGLCompiler"
        include "ext/OSDependent"
        include "ext/MachineIndependent"
        include "ext/SPIRV"
        include "ext/SPVRemapper"
        include "ext/glslang"
        include "ext/glslang-default-resource-limits"
        include "ext/SPIRV-Tools"
        include "ext/SPIRV-Tools-opt"
        include "ext/shaderc_util"
        include "ext/shaderc"
    end
group ""

local NebulaIncludeDirs = {
    NebulaDir,
    NebulaDir .. "/src",
    NebulaDir .. "/src/Nebula",
    NebulaDir .. "/include",
    NebulaDir .. "/ext",
    NebulaDir .. "/ext/stb_image",
    NebulaDir .. "/ext/miniaudio",
    NebulaDir .. "/ext/imgui",
    NebulaDir .. "/ext/imguizmo",
    NebulaDir .. "/ext/yaml-cpp/include",
    NebulaDir .. "/ext/nfd/src/include",
}

local OpenGLIncludeDirs = {
    NebulaDir .. "/ext/glad/include",
    NebulaDir .. "/ext/SPIRV-Cross",
    NebulaDir .. "/ext/shaderc/libshaderc/include",
    NebulaDir .. "/ext/shaderc/libshaderc_util/include",
}

local NebulaDependencies = { "imgui", "imguizmo", "yaml-cpp", "nfd" }

local OpenGLDependencies = {
    "glad",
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

local MacFrameworks = {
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
}

project "NebulaEngine"
    kind "StaticLib"
    language "C++"
    cppdialect "C++17"
    staticruntime "on"

    targetdir (NebulaRoot .. "/bin/" .. outputdir .. "/%{prj.name}")
    objdir (NebulaRoot .. "/bin-int/" .. outputdir .. "/%{prj.name}")
    location (NebulaRoot .. "/build")

    files {
        "src/Nebula/**.h",
        "src/Nebula/**.cpp",
        "src/Platform/**.h",
        "src/Platform/**.cpp",
    }

    defines {
        "_CRT_SECURE_NO_WARNINGS",
        "YAML_CPP_STATIC_DEFINE",
        'NEB_ENGINE_ASSET_DIR="' .. NebulaDir .. '/assets"',
    }

    externalincludedirs (NebulaIncludeDirs)

    if UsesOpenGL() then
        externalincludedirs (OpenGLIncludeDirs)
    end

    filter "system:macosx"
        files {
            "ext/imgui/backends/imgui_impl_osx.mm",
            "ext/imgui/backends/imgui_impl_metal.mm",
            "src/**.m",
            "src/**.mm",
        }
        removefiles {
            "src/Platform/Graphics/GL/**",
            "src/Platform/OS/Windows/**",
            "src/Platform/OS/Linux/**",
        }

    filter "system:windows"
        defines { "NOMINMAX" }
        files { "ext/imgui/backends/imgui_impl_win32.cpp" }
        removefiles {
            "src/Platform/Graphics/Metal/**",
            "src/Platform/OS/MacOS/**",
            "src/Platform/OS/Linux/**",
        }

    filter "system:linux"
        removefiles {
            "src/Platform/Graphics/Metal/**",
            "src/Platform/OS/MacOS/**",
            "src/Platform/OS/Windows/**",
        }

    filter "configurations:Debug"
        defines "NEB_DEBUG"
        runtime "Debug"
        symbols "on"

    filter "configurations:Release"
        defines "NEB_RELEASE"
        runtime "Release"
        optimize "on"

    filter {}

-- Call inside an app project: adds the engine's include dirs, links and build settings.
function NebulaApp()
    language "C++"
    cppdialect "C++17"
    staticruntime "on"

    defines { "YAML_CPP_STATIC_DEFINE" }
    externalincludedirs (NebulaIncludeDirs)
    links { "NebulaEngine" }
    links (NebulaDependencies)

    if UsesOpenGL() then
        links (OpenGLDependencies)
    end

    filter "system:macosx"
        buildoptions { "-stdlib=libc++" }
        links (MacFrameworks)
        links { "pthread" }

    filter "system:windows"
        defines { "_CRT_SECURE_NO_WARNINGS", "NOMINMAX" }
        links { "opengl32", "dwmapi", "user32", "gdi32", "shell32", "ole32", "uuid" }

    filter "system:linux"
        links { "X11", "GL", "GLU", "dl", "pthread" }

    filter "configurations:Debug"
        defines "NEB_DEBUG"
        runtime "Debug"
        symbols "on"

    filter "configurations:Release"
        defines "NEB_RELEASE"
        runtime "Release"
        optimize "on"

    filter {}
end
