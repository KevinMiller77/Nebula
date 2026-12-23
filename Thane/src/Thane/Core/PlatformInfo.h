#pragma once

#include <memory>
#include <functional>
// Platform detection using predefined macros

#ifdef _WIN32
	/* Windows x64/x86 */
	#ifdef _WIN64
		/* Windows x64  */
		#include <Windows.h>
        #include <VersionHelpers.h>

        #define THN_IsWindowsVistaOrGreater()                                     \
            IsWindowsVersionOrGreater(HIBYTE(_WIN32_WINNT_VISTA),   \
                                                LOBYTE(_WIN32_WINNT_VISTA), 0)
        #define THN_IsWindows7OrGreater()                                         \
            IsWindowsVersionOrGreater(HIBYTE(_WIN32_WINNT_WIN7),    \
                                                LOBYTE(_WIN32_WINNT_WIN7), 0)
        #define THN_IsWindows8OrGreater()                                         \
            IsWindowsVersionOrGreater(HIBYTE(_WIN32_WINNT_WIN8),    \
                                                LOBYTE(_WIN32_WINNT_WIN8), 0)
        #define THN_IsWindows8Point1OrGreater()                                   \
            IsWindowsVersionOrGreater(HIBYTE(_WIN32_WINNT_WINBLUE), \
                                                LOBYTE(_WIN32_WINNT_WINBLUE), 0)
		
        #define THN_PLATFORM_WINDOWS
		#define THN_PLATFORM_WIN64
	#else
		/* Windows x86 */
		
		#include <windows.h>
		#define THN_PLATFORM_WINDOWS
	#endif
#elif defined(__APPLE__) || defined(__MACH__)
	#include <TargetConditionals.h>
	/* TARGET_OS_MAC exists on all the platforms
	 * so we must check all of them (in this order)
	 * to ensure that we're running on MAC
	 * and not some other Apple platform */
	#if TARGET_IPHONE_SIMULATOR == 1
		#error "IOS simulator is not supported!"
	#elif TARGET_OS_IPHONE == 1
		#define THN_PLATFORM_IOS
		#error "IOS is not supported!"
	#elif TARGET_OS_MAC == 1
		#define THN_PLATFORM_MACOS
	#endif
/* We also have to check __ANDROID__ before __linux__
 * since android is based on the linux kernel
 * it has __linux__ defined */
#elif defined(__ANDROID__)
	#define THN_PLATFORM_ANDROID
	#error "Android is not supported!"
#elif defined(__linux__)
	#define THN_PLATFORM_LINUX
#elif defined(__EMSCRIPTEN__)
	#define THN_PLATFORM_EM
#else
	/* Unknown compiler/platform */
	#error "Unknown platform!"
#endif // End of platform detection

#ifdef THN_PLATFORM_MACOS
	#define THN_GAPI_METAL
#else
	#define THN_GAPI_OPENGL
#endif

#define BIT(x) (1 << x)