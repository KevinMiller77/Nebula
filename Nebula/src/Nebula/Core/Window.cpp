#include "Window.h"

#include <Core/Input.h>
#include <Core/PlatformInfo.h>
#include <Utils/Logging.h>

#include <cstdio>
#include <filesystem>

#ifdef NEB_PLATFORM_WINDOWS
#include <Platform/OS/Windows/WindowsWindow.h>
#endif
#ifdef NEB_PLATFORM_LINUX
#include <Platform/OS/Linux/LinuxWindow.h>
#endif
#ifdef NEB_PLATFORM_MACOS
#include <Platform/OS/MacOS/MacWindow.h>
#endif


namespace Nebula{

    WindowType Window::GetWindowType()
    {
    #ifdef NEB_PLATFORM_WINDOWS
        return WindowType::Windows;
    #endif
    #ifdef NEB_PLATFORM_LINUX
        return WindowType::Linux;
    #endif
    #ifdef NEB_PLATFORM_MACOS
        return WindowType::MacOS;
    #endif
    }

    Ref<Window> Window::Create(const WindowInfo& inf)
	{
	#ifdef NEB_PLATFORM_WINDOWS
		return CreateRef<WindowsWindow>(inf);
	#endif
	#ifdef NEB_PLATFORM_LINUX
		return CreateRef<LinuxWindow>(inf);
	#endif
	#ifdef NEB_PLATFORM_MACOS
		return CreateRef<MacWindow>(inf);
	#endif
	}

	void Window::SwapIO(std::string in, std::string out, std::string err)
	{
		if (!std::filesystem::exists(in))
			fclose(fopen(in.c_str(), "w"));

		if (!freopen(in.c_str(), "r", stdin))
			LOG_ERR("Could not open stdin\n");
		if (!freopen(out.c_str(), "w", stdout))
			LOG_ERR("Could not open stdout\n");
		if (!freopen(err.c_str(), "w", stderr))
			LOG_ERR("Could not open stderr\n");

		setvbuf(stdout, nullptr, _IOLBF, 0);
	}

}