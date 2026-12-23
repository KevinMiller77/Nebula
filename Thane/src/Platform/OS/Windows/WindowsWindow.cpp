#include "WindowsWindow.h"
#include "WindowsInput.h"

#include <Core/PlatformInfo.h>

#ifdef THN_PLATFORM_WINDOWS

#include <Windows.h>
#include <windowsx.h>
#include <dwmapi.h>

#include <stb_image/stb_image.h>


#include <Core/VFS.h>
#include <Thane_pch.h>

#include <chrono>


#define HINST_THISCOMPONENT ((HINSTANCE)&__ImageBase)

HWND s_WindowHandle;

extern LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
const DWORD s_DefaultWindowedStyle = WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_CLIPCHILDREN;
const DWORD s_DefaultFullscreenStyle = WS_POPUP | WS_VISIBLE;

#endif

namespace Thane{
    #ifdef THN_PLATFORM_WINDOWS
    WindowsData WindowsWindow::data = WindowsData();
    Ref<WindowsWindow> winRef;

    static DWORD WindowedStyle() {
        if (WindowsWindow::data.resizable)
            return s_DefaultWindowedStyle;

        return s_DefaultWindowedStyle & ~(WS_MAXIMIZEBOX | WS_THICKFRAME);
    }

    LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
        if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
            return true;
        switch (msg) {
            case WM_CLOSE: {
                WindowCloseEvent event = WindowCloseEvent();
                winRef->data.EventCallback(event);
                break;
            }
            case WM_DESTROY: {
                PostQuitMessage(0);
                break;
            }
            case WM_SYSKEYDOWN: 
            case WM_KEYDOWN: {
                constexpr LPARAM WasDown = 1 << 30;
                static int s_KeyRepeats = 0;
                s_KeyRepeats = (lParam & WasDown) ? s_KeyRepeats + 1 : 0;

                if (WindowsInput::KeyCodeMapWinToThane.find(wParam) != WindowsInput::KeyCodeMapWinToThane.end()) {
                    Input::SetKeyPressed(WindowsInput::KeyCodeMapWinToThane[wParam]);
                    KeyPressedEvent event((int)WindowsInput::KeyCodeMapWinToThane[wParam], s_KeyRepeats);
                    winRef->data.EventCallback(event);
                }
                break;
            } 
            case WM_SYSKEYUP:
            case WM_KEYUP: {
                if (WindowsInput::KeyCodeMapWinToThane.find(wParam) != WindowsInput::KeyCodeMapWinToThane.end()) {
                    KeyReleasedEvent event((int)WindowsInput::KeyCodeMapWinToThane[wParam]);
                    winRef->data.EventCallback(event);
                    Input::SetKeyReleased(WindowsInput::KeyCodeMapWinToThane[wParam]);
                }
                break;
            }
            case WM_XBUTTONDOWN: {
                MouseCode xButton = (wParam >> 16) == 0x0001 ? MouseCode::ButtonLast : MouseCode::ButtonNext;
                MouseButtonPressedEvent event(xButton);
                winRef->data.EventCallback(event);
                Input::SetMouseButtonPressed(xButton);
                break; 
            }
            case WM_LBUTTONDOWN: {
                MouseButtonPressedEvent event(MouseCode::ButtonLeft);
                winRef->data.EventCallback(event);
                Input::SetMouseButtonPressed(MouseCode::ButtonLeft);
                break;
            }
            case WM_MBUTTONDOWN: {
                MouseButtonPressedEvent event(MouseCode::ButtonMiddle);
                winRef->data.EventCallback(event);
                Input::SetMouseButtonPressed(MouseCode::ButtonMiddle);
                break;
            }
            case WM_RBUTTONDOWN: {
                MouseButtonPressedEvent event(MouseCode::ButtonRight);
                winRef->data.EventCallback(event);
                Input::SetMouseButtonPressed(MouseCode::ButtonRight);
                break;
            }

            case WM_XBUTTONUP:  {
                MouseCode xButton = (wParam >> 16) == 0x0001 ? MouseCode::ButtonLast : MouseCode::ButtonNext;
                MouseButtonReleasedEvent event(xButton);
                winRef->data.EventCallback(event);
                Input::SetMouseButtonReleased(xButton);
                break;                    
            }
            case WM_LBUTTONUP: {
                MouseButtonReleasedEvent event(MouseCode::ButtonLeft);
                winRef->data.EventCallback(event);
                Input::SetMouseButtonReleased(MouseCode::ButtonLeft);
                break;
            }
            case WM_RBUTTONUP: {
                MouseButtonReleasedEvent event(MouseCode::ButtonRight);
                winRef->data.EventCallback(event);
                Input::SetMouseButtonReleased(MouseCode::ButtonRight);
                break;
            }
            case WM_MBUTTONUP: {
                MouseButtonReleasedEvent event(MouseCode::ButtonMiddle);
                winRef->data.EventCallback(event);
                Input::SetMouseButtonReleased(MouseCode::ButtonMiddle);
                break;
            }
            
            case WM_MOUSEMOVE: {
                MouseMovedEvent event(Vec2f((float)GET_X_LPARAM(lParam), (float)GET_Y_LPARAM(lParam)));
                winRef->data.EventCallback(event);
                break;
            }
            case WM_MOUSEWHEEL: {
                int scrollDist = GET_WHEEL_DELTA_WPARAM(wParam);
                MouseScrolledEvent event({0, ((float)scrollDist / (float)WHEEL_DELTA)});
                winRef->data.EventCallback(event);
                break;
            }
            case WM_MOUSEHWHEEL: {
                int scrollDist = GET_WHEEL_DELTA_WPARAM(wParam);
                MouseScrolledEvent event({((float)scrollDist / (float)WHEEL_DELTA), 0});
                winRef->data.EventCallback(event);
                break;
            }
            case WM_SIZE: {
                if (wParam == SIZE_MINIMIZED)
                    break;

                winRef->data.width = LOWORD(lParam);
                winRef->data.height = HIWORD(lParam);
                WindowResizeEvent event({LOWORD(lParam), HIWORD(lParam)});
                winRef->data.EventCallback(event);
                break;
            }
            case WM_MOVING: {
                LockWindowUpdate(NULL);
                break;
            }
            case WM_SETFOCUS: {
                WindowFocusEvent event = WindowFocusEvent();
                winRef->data.EventCallback(event);
                break;
            }
            case WM_KILLFOCUS: {
                WindowLostFocusEvent event = WindowLostFocusEvent();
                winRef->data.EventCallback(event);
                break;
            }
            default: 
                return DefWindowProc(hWnd, msg, wParam, lParam); 
        }
        return 0;
    }

    void HandleError_Int() {
        DWORD error = GetLastError();
        char *message = NULL;
        FormatMessageA(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM,
            NULL,
            error,
            MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
            (LPSTR)&message,
            0,
            NULL);

        LOG_ERR_TAG("[Window]", "%s\n", message);
    }

    void WindowsWindow::HandleError() {
        HandleError_Int();
    }

    WindowsWindow::~WindowsWindow()
    {
        ShutDown();
    }

    void* WindowsWindow::GetNativeWindow() {
        return s_WindowHandle;
    }
    void WindowsWindow::EnableConsole()
    {
        ::ShowWindow(::GetConsoleWindow(), SW_SHOW);
    }

    void WindowsWindow::DisableConsole()
    {
        ::ShowWindow(::GetConsoleWindow(), SW_HIDE);
    }

    WindowsWindow::WindowsWindow(WindowInfo inf)
        : m_Context(nullptr)
    {
        THN_PROFILE_FUNCTION();
        data.height = inf.Height; 
        data.width = inf.Width;
        data.fullscreen = !inf.windowed;

        // Hints
        data.decorated = inf.Decorated;
        data.floating = inf.Floating;
        data.transparent = inf.Transparent;
        data.mousePassthrough = inf.MousePassthrough;


        SetEventCallback(inf.EventCallback);

        LOG_INF("Creating window\n");

        LPCSTR WNDCLASS_NAME_CSTR = "ThaneWindowClass";
        const wchar_t WNDCLASS_NAME[] = L"ThaneWindowClass";

        WNDCLASSEX wc = { sizeof(WNDCLASSEX), 
                        CS_CLASSDC | CS_OWNDC, 
                        WndProc, 
                        0L, 
                        0L, 
                        GetModuleHandle(NULL), 
                        NULL, 
                        NULL, 
                        NULL, 
                        NULL, 
                        WNDCLASS_NAME, 
                        NULL };
    
        if(!::RegisterClassEx(&wc)) {
            assert((1, "Could not register window class"));
        }

        s_WindowHandle = ::CreateWindowExA( inf.ShowOnTaskbar ? 0 : WS_EX_TOOLWINDOW,
                                        WNDCLASS_NAME_CSTR, 
                                        (LPCSTR)inf.Title.c_str(), 
                                        inf.ShowOnTaskbar ? WS_OVERLAPPEDWINDOW : WS_BORDER, 
                                        0, 
                                        0, 
                                        data.width, 
                                        data.height, 
                                        NULL, 
                                        NULL, 
                                        wc.hInstance, 
                                        NULL);

        if (!s_WindowHandle) {
            LOG_ERR("Could not create window\n");
            exit(1);
        }

        m_Context = GraphicsContext::Create(s_WindowHandle);
        m_Context->Init();
        
        UpdateWindowAttribs();
        
        LockWindowUpdate(NULL);

        SetWindowSize(data.width, data.height);

        // Default to VSycnc on
        SetVSync(true);
    }

    
    bool WindowsWindow::SetWindowStyleVar(int style, bool enable) {
        DWORD dwStyle = GetWindowLong(s_WindowHandle, GWL_STYLE);
        if (enable) {
            dwStyle |= style;
        }
        else {
            dwStyle &= ~style;
        }
        return SetWindowLong(s_WindowHandle, GWL_STYLE, dwStyle) != 0;
    }

    void WindowsWindow::SetResizeable(bool resizeable)
    {
        data.resizable = resizeable;
        if (data.fullscreen || !data.decorated)
            return;

        // The frame's thickness changes, so the size is applied again to keep the client area
        SetWindowStyleVar(WS_MAXIMIZEBOX | WS_THICKFRAME, resizeable);
        SetWindowSize(data.width, data.height);
    }

    
    Vec2u WindowsWindow::GetMaxWindowSize() {
        int windowWidth = GetDeviceCaps(GetDC(s_WindowHandle), HORZRES);
        int windowHeight = GetDeviceCaps(GetDC(s_WindowHandle), VERTRES);

        return Vec2u(windowWidth, windowHeight);
    }


    void WindowsWindow::ToggleFullscreen()
    {    
        if (!data.fullscreen) {

            RECT rect;
            GetWindowRect(s_WindowHandle, &rect);
            data.posX = rect.left;
            data.posY = rect.top;
            data.w_width = rect.right - rect.left;
            data.w_height = rect.bottom - rect.top;

            HMONITOR Monitor = MonitorFromWindow(s_WindowHandle, MONITOR_DEFAULTTONEAREST);
            MONITORINFO MonitorInfo = { sizeof(MonitorInfo) };
            if (GetMonitorInfo(Monitor, &MonitorInfo)) {
                DWORD Style = s_DefaultFullscreenStyle;
                SetWindowLongPtr(s_WindowHandle, GWL_STYLE, Style);

                // Set the window to the monitor size
                bool err = !SetWindowPos(   s_WindowHandle, 
                                0, 
                                MonitorInfo.rcMonitor.left, 
                                MonitorInfo.rcMonitor.top,
                                MonitorInfo.rcMonitor.right - MonitorInfo.rcMonitor.left, 
                                MonitorInfo.rcMonitor.bottom - MonitorInfo.rcMonitor.top,
                                SWP_FRAMECHANGED | SWP_SHOWWINDOW
                            );

                if (err) {
                    HandleError();
                    return;
                }
                data.fullscreen = true;
            }
        } else {
            SetWindowLongPtr(s_WindowHandle, GWL_STYLE, WindowedStyle());
            bool err = !SetWindowPos(s_WindowHandle, data.floating ? HWND_TOPMOST : HWND_NOTOPMOST,
                data.posX, data.posY, data.w_width, data.w_height,
                SWP_FRAMECHANGED | SWP_SHOWWINDOW);
            if (err) {
                HandleError();
                return;
            }
            data.fullscreen  = false;
        }
    }

    void WindowsWindow::SetPassthrough(bool enabled) {
        COLORREF key = 0;
        BYTE alpha = 0;
        DWORD flags = 0;
        DWORD exStyle = GetWindowLongW(s_WindowHandle, GWL_EXSTYLE);

        if (exStyle & WS_EX_LAYERED)
            GetLayeredWindowAttributes(s_WindowHandle, &key, &alpha, &flags);

        if (enabled)
            exStyle |= (WS_EX_TRANSPARENT | WS_EX_LAYERED);
        else
        {
            exStyle &= ~WS_EX_TRANSPARENT;
            // NOTE: Window opacity also needs the layered window style so do not
            //       remove it if the window is alpha blended
            if (exStyle & WS_EX_LAYERED)
            {
                if (!(flags & LWA_ALPHA))
                    exStyle &= ~WS_EX_LAYERED;
            }
        }

        SetWindowLongW(s_WindowHandle, GWL_EXSTYLE, exStyle);

        if (enabled)
            SetLayeredWindowAttributes(s_WindowHandle, key, alpha, flags);

        data.mousePassthrough = enabled;
    }

    void WindowsWindow::SetFloating(bool enabled) {
        const HWND after = enabled ? HWND_TOPMOST : HWND_NOTOPMOST;
        SetWindowPos(s_WindowHandle, after, 0, 0, 0, 0, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE);

        data.floating = enabled;
    }

    void WindowsWindow::SetTransparentFramebuffer(bool enabled) {
        BOOL composition, opaque;
        DWORD color;

        if (!THN_IsWindowsVistaOrGreater()) {
            return;
        }

        if (FAILED(DwmIsCompositionEnabled(&composition)) || !composition) {
            return;
        }

        if (enabled && (THN_IsWindows8OrGreater() ||
            (SUCCEEDED(DwmGetColorizationColor(&color, &opaque)) && !opaque)))
        {
            HRGN region = CreateRectRgn(0, 0, -1, -1);
            DWM_BLURBEHIND bb = {0};
            bb.dwFlags = DWM_BB_ENABLE | DWM_BB_BLURREGION;
            bb.hRgnBlur = region;
            bb.fEnable = TRUE;

            DwmEnableBlurBehindWindow(s_WindowHandle, &bb);
            DeleteObject(region);
        }
        else
        {
            // HACK: Disable framebuffer transparency on Windows 7 when the
            //       colorization color is opaque, because otherwise the window
            //       contents is blended additively with the previous frame instead
            //       of replacing it
            DWM_BLURBEHIND bb = {0};
            bb.dwFlags = DWM_BB_ENABLE;
            DwmEnableBlurBehindWindow(s_WindowHandle, &bb);
        }

        data.transparent = enabled;
    }

    void WindowsWindow::SetDecorated(bool enabled) {
        if (enabled) {
            SetWindowLong(s_WindowHandle, GWL_STYLE, data.fullscreen ? s_DefaultFullscreenStyle : WindowedStyle());
        } else {
            SetWindowLong(s_WindowHandle, GWL_STYLE, WS_VISIBLE | WS_POPUP);
        }
        SetWindowSize(data.width, data.height);

        data.decorated = enabled;
    }

    std::chrono::steady_clock::time_point currentFrameTime;
    std::chrono::steady_clock::time_point lastFrameTime;
    void WindowsWindow::OnUpdate()
    {
        fflush(stdout);
        fflush(stderr);

        THN_PROFILE_FUNCTION();
        bool minimized = IsIconic(s_WindowHandle);
        data.wasMinimized = data.minimized && !minimized;
        data.minimized = minimized;

        if (minimized)
        {
            MsgWaitForMultipleObjects(0, nullptr, FALSE, 100, QS_ALLINPUT);
        }

        MSG msg;
        while (PeekMessage(&msg, s_WindowHandle, NULL, NULL, PM_REMOVE) > 0) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        m_Context->SwapBuffers();

        currentFrameTime = std::chrono::steady_clock::now();
        if (lastFrameTime == std::chrono::steady_clock::time_point()) {
            lastFrameTime = currentFrameTime;
        }
        float diff = std::chrono::duration<float>(currentFrameTime - lastFrameTime).count();
        lastFrameTime = currentFrameTime;
        
        frameTime = diff;
    }

    
    float WindowsWindow::GetTime() {
        return frameTime;
    }

    uint32 WindowsWindow::GetWidth() const
    {
        return data.width;
    }


    uint32 WindowsWindow::GetHeight() const
    {
        return data.height;
    }

    uint32* WindowsWindow::GetWidthPtr() const 
    {
        return &(data.width);
    }
    uint32* WindowsWindow::GetHeightPtr() const
    {
        return &(data.height);
    }

    
    void WindowsWindow::SetWindowSize(uint32 width, uint32 height)
    {
        RECT rect;
        if (!GetWindowRect(s_WindowHandle, &rect)) {
            HandleError();
            return;
        }

        data.posX = rect.left;
        data.posY = rect.top;

        RECT outer = { 0, 0, (LONG)width, (LONG)height };
        AdjustWindowRectEx(&outer, (DWORD)GetWindowLong(s_WindowHandle, GWL_STYLE), FALSE, (DWORD)GetWindowLong(s_WindowHandle, GWL_EXSTYLE));

        HWND windowTopOrTopmost = data.floating ? HWND_TOPMOST : HWND_TOP;
        bool err = !SetWindowPos(s_WindowHandle,  windowTopOrTopmost,
            data.posX, data.posY, outer.right - outer.left, outer.bottom - outer.top,
            SWP_FRAMECHANGED | SWP_SHOWWINDOW);
            
        if (err) {
            HandleError();
            return;
        }

        data.width = width;
        data.height = height;
    }

    void WindowsWindow::UpdateWindowAttribs() {
        SetDecorated(data.decorated);
        SetPassthrough(data.mousePassthrough);
        SetTransparentFramebuffer(data.transparent);

        // Setting win size also sets floating info
        SetWindowSize(data.width, data.height);
    }  

    void WindowsWindow::ShutDown()
    {
        THN_PROFILE_FUNCTION();
        DestroyWindow(s_WindowHandle);
    }

    void WindowsWindow::SetVSync(bool enabled)
    {
        m_Context->SetVSync(enabled);
        data.vsync = enabled;
    }

    bool WindowsWindow::IsVSync() const
    {
        return data.vsync;
    }

    float WindowsWindow::GetRefreshInterval() const
    {
        DWM_TIMING_INFO timing = {};
        timing.cbSize = sizeof(timing);
        if (FAILED(DwmGetCompositionTimingInfo(nullptr, &timing)) || timing.rateRefresh.uiNumerator == 0)
        {
            return 0.0f;
        }

        return (float)timing.rateRefresh.uiDenominator / (float)timing.rateRefresh.uiNumerator;
    }

    void WindowsWindow::SetIcon(std::string filepath)
    {
        int width, height, channels;
		stbi_set_flip_vertically_on_load(1);
		stbi_uc* data = nullptr;
		{
			data = stbi_load(filepath.c_str(), &width, &height, &channels, 0);
		}
        if(!data) 
        {
            LOG_ERR("Failed to load image for icon!\n");
        }
        else
        {
            LOG_INF("Loaded image for icon\n");
        }

        // Set win32 window icon using stbi image input

        BITMAPINFO bmi;
        memset(&bmi, 0, sizeof(bmi));
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = width;
        bmi.bmiHeader.biHeight = height;
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;
        bmi.bmiHeader.biSizeImage = width * height * 4;

        HDC hdc = GetDC(s_WindowHandle);
        if(!hdc) {
            LOG_ERR("Failed to get dc for icon\n");
            HandleError();
            return;
        }

        HBITMAP hbm = CreateDIBSection(hdc, &bmi, DIB_RGB_COLORS, NULL, NULL, 0);
        if(!hbm) {
            LOG_ERR("Failed to create bitmap for icon\n");
            HandleError();
            return;
        }
        HDC hdcMem = CreateCompatibleDC(hdc);
        if(!hdcMem) {
            LOG_ERR("Failed to create compatible dc for icon\n");
            HandleError();
            return;
        }

        HBITMAP hbmOld = (HBITMAP)SelectObject(hdcMem, hbm);
        if(!hbmOld) {
            LOG_ERR("Failed to select object for icon\n");
            HandleError();
            return;
        }

        // Draw icon to hdc
        if(!StretchDIBits(hdcMem, 0, 0, width, height, 0, 0, width, height, data, &bmi, DIB_RGB_COLORS, SRCCOPY)) {
            LOG_ERR("Failed to draw icon to dc\n");
            HandleError();
            return;
        }

        // Using the BITMAPINFOHEADER to specify the icon bitmap.
        ICONINFO iconInfo;
        memset(&iconInfo, 0, sizeof(ICONINFO));
        iconInfo.fIcon = TRUE;
        iconInfo.hbmColor = hbm;
        iconInfo.hbmMask = hbm;
    
        // Set icon
        HICON hIcon = CreateIconIndirect(&iconInfo);
        if(!hIcon) {
            LOG_ERR("Failed to create icon\n");
            HandleError();
            return;
        }
        SetClassLongPtr(s_WindowHandle, GCLP_HICON, (LONG_PTR)hIcon);

        // Cleanup
        SelectObject(hdcMem, hbmOld);
        DeleteObject(hbm);
        DeleteDC(hdcMem);
        ReleaseDC(s_WindowHandle, hdc);

    }

    void WindowsWindow::MaximizeWindow()
    {
        bool err = !ShowWindow(s_WindowHandle, SW_MAXIMIZE);
        if (err) {
            HandleError();
            return;
        }
        data.maximized = true;
    }
    void WindowsWindow::RestoreWindow()
    {
        bool err = !ShowWindow(s_WindowHandle, SW_RESTORE);
        if (err) {
            HandleError();
            return;
        }
        data.maximized = false;
    }

    void WindowsWindow::MinimizeWindow()
    {
        bool err = !ShowWindow(s_WindowHandle, SW_MINIMIZE);
        if (err) {
            HandleError();
            return;
        }
        data.maximized = false;
        data.minimized = true;
    }

    bool WindowsInput::IsKeyPressedAsyncInt(KeyCode key) 
    {
        return GetAsyncKeyState(KeyCodeMapThaneToWin[key]) & 0x8000;
    }
    bool WindowsInput::IsMouseButtonPressedAsyncInt(MouseCode key) 
    { 
        return GetAsyncKeyState(MouseCodeMapThaneToWin[key]) & 0x8000;
    }

    Vec2f WindowsInput::GetMousePosInt() 
    { 
        POINT point;
        if (!GetCursorPos(&point) || !ScreenToClient(s_WindowHandle, &point)) {
            HandleError_Int();
            return Vec2f();
        }

        return Vec2f((float)point.x, (float)point.y);
    }

    void WindowsInput::SetMousePosInt(Vec2f pos)
    {
        POINT point = { (LONG)pos.X, (LONG)pos.Y };
        if (!ClientToScreen(s_WindowHandle, &point) || !SetCursorPos(point.x, point.y)) {
            HandleError_Int();
            return;
        }
    }
#else
    WindowsData WindowsWindow::data = WindowsData();
    
    void WindowsWindow::ToggleFullscreen() {}
    WindowsWindow::WindowsWindow(WindowInfo inf) {}
    WindowsWindow::~WindowsWindow() {}
    void WindowsWindow::HandleError() {}
    void WindowsWindow::OnUpdate() {} 
    float WindowsWindow::GetTime() { return 0; }
    uint32 WindowsWindow::GetWidth() const { return 0; }
    uint32 WindowsWindow::GetHeight() const { return 0; }
    void WindowsWindow::SetWindowSize(uint32 width, uint32 height) {}
    void WindowsWindow::SetResizeable(bool resizeable) {};
    uint32* WindowsWindow::GetWidthPtr() const { return nullptr; }
    uint32* WindowsWindow::GetHeightPtr() const { return nullptr; }
    void WindowsWindow::SetIcon(std::string filepath) {}
    void WindowsWindow::MaximizeWindow() {}
    void WindowsWindow::RestoreWindow()  {} 
    void WindowsWindow::MinimizeWindow() {}
    Vec2u WindowsWindow::GetMaxWindowSize() { return Vec2u(0, 0); }
    void WindowsWindow::SetPassthrough(bool enabled) {}
    void WindowsWindow::SetFloating(bool enabled) {}
    void WindowsWindow::SetTransparentFramebuffer(bool enabled) {}
    void WindowsWindow::SetDecorated(bool enabled) {}
    void WindowsWindow::SetVSync(bool enabled) {}
    bool WindowsWindow::IsVSync() const { return true; }
    float WindowsWindow::GetRefreshInterval() const { return 0.0f; }
    void* WindowsWindow::GetNativeWindow() { return nullptr; }
    void WindowsWindow::EnableConsole()  {}
    void WindowsWindow::DisableConsole() {}
    void WindowsWindow::ShutDown() {}
    bool WindowsWindow::SetWindowStyleVar(int style, bool enable) { return true; }
    void WindowsWindow::UpdateWindowAttribs() {}

    bool WindowsInput::IsKeyPressedAsyncInt(KeyCode key) { return true; }
    bool WindowsInput::IsMouseButtonPressedAsyncInt(MouseCode key) { return true;}
    Vec2f WindowsInput::GetMousePosInt() { return Vec2f(0.0f, 0.0f); }
    void WindowsInput:: SetMousePosInt(Vec2f newPos) {}

#endif
}