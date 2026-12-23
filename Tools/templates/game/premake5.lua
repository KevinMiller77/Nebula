workspace "@Target@"
    startproject "@Target@"
    configurations { "Debug", "Release" }
    multiprocessorcompile "On"

    filter "system:macosx"
        architecture "arm64"

    filter "system:windows or system:linux"
        architecture "x86_64"

    filter {}

include "Thane/Thane"

project "@Target@"
    kind "ConsoleApp"
    ThaneApp()

    targetdir ("bin/" .. outputdir .. "/%{prj.name}")
    objdir ("bin-int/" .. outputdir .. "/%{prj.name}")
    location ("build")

    defines { 'PROJECT_FILE="' .. path.getabsolute("@Target@.thane") .. '"' }

    files { "src/**.h", "src/**.cpp" }
