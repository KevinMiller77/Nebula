-- Engine module: include this from a workspace, then call ThaneApp() inside each app project.

ThaneDir = path.getabsolute(".")
ThaneRoot = path.getabsolute("..")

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

local ThaneIncludeDirs = {
    ThaneDir,
    ThaneDir .. "/src",
    ThaneDir .. "/src/Thane",
    ThaneDir .. "/include",
    ThaneDir .. "/ext",
    ThaneDir .. "/ext/stb_image",
    ThaneDir .. "/ext/miniaudio",
    ThaneDir .. "/ext/imgui",
    ThaneDir .. "/ext/imguizmo",
    ThaneDir .. "/ext/yaml-cpp/include",
    ThaneDir .. "/ext/nfd/src/include",
}

local OpenGLIncludeDirs = {
    ThaneDir .. "/ext/glad/include",
    ThaneDir .. "/ext/SPIRV-Cross",
    ThaneDir .. "/ext/shaderc/libshaderc/include",
    ThaneDir .. "/ext/shaderc/libshaderc_util/include",
}

local ThaneDependencies = { "imgui", "imguizmo", "yaml-cpp", "nfd" }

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
    "IOKit.framework",
    "Carbon.framework",
    "CoreFoundation.framework",
    "CoreAudio.framework",
    "AudioToolbox.framework",
}

project "ThaneEngine"
    kind "StaticLib"
    language "C++"
    cppdialect "C++20"
    staticruntime "on"

    targetdir (ThaneRoot .. "/bin/" .. outputdir .. "/%{prj.name}")
    objdir (ThaneRoot .. "/bin-int/" .. outputdir .. "/%{prj.name}")
    location (ThaneRoot .. "/build")

    files {
        "src/Thane/**.h",
        "src/Thane/**.cpp",
        "src/Platform/**.h",
        "src/Platform/**.cpp",
    }

    defines {
        "_CRT_SECURE_NO_WARNINGS",
        "YAML_CPP_STATIC_DEFINE",
        'THN_ENGINE_ASSET_DIR="' .. ThaneDir .. '/assets"',
    }

    externalincludedirs (ThaneIncludeDirs)

    if UsesOpenGL() then
        externalincludedirs (OpenGLIncludeDirs)
    end

    filter "system:macosx"
        buildoptions { "-fno-char8_t" }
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
        buildoptions { "/Zc:char8_t-", "/utf-8" }
        files { "ext/imgui/backends/imgui_impl_win32.cpp" }
        removefiles {
            "src/Platform/Graphics/Metal/**",
            "src/Platform/OS/MacOS/**",
            "src/Platform/OS/Linux/**",
        }

    filter "system:linux"
        buildoptions { "-fno-char8_t" }
        removefiles {
            "src/Platform/Graphics/Metal/**",
            "src/Platform/OS/MacOS/**",
            "src/Platform/OS/Windows/**",
        }

    filter "configurations:Debug"
        defines "THN_DEBUG"
        runtime "Debug"
        symbols "on"

    filter "configurations:Release"
        defines "THN_RELEASE"
        runtime "Release"
        optimize "on"

    filter {}

-- Call inside an app project: adds the engine's include dirs, links and build settings.
function ThaneApp()
    language "C++"
    cppdialect "C++20"
    staticruntime "on"

    defines { "YAML_CPP_STATIC_DEFINE" }
    externalincludedirs (ThaneIncludeDirs)
    links { "ThaneEngine" }
    links (ThaneDependencies)

    if UsesOpenGL() then
        links (OpenGLDependencies)
    end

    filter "system:macosx"
        buildoptions { "-stdlib=libc++", "-fno-char8_t", "-Wno-unknown-warning-option", "-Wno-enum-constexpr-conversion" }
        links (MacFrameworks)
        links { "pthread" }

    filter "system:windows"
        defines { "_CRT_SECURE_NO_WARNINGS", "NOMINMAX" }
        buildoptions { "/Zc:char8_t-", "/utf-8" }
        links { "opengl32", "dwmapi", "user32", "gdi32", "shell32", "ole32", "uuid", "xinput", "hid", "bthprops", "winusb", "cfgmgr32", "delayimp" }
        linkoptions { "/DELAYLOAD:XINPUT1_4.dll" }

    filter "system:linux"
        buildoptions { "-fno-char8_t" }
        links { "X11", "GL", "GLU", "dl", "pthread" }

    filter "configurations:Debug"
        defines "THN_DEBUG"
        runtime "Debug"
        symbols "on"

    filter "configurations:Release"
        defines "THN_RELEASE"
        runtime "Release"
        optimize "on"

    filter {}
end
