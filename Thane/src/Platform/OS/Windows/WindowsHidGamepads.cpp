#include "WindowsHidGamepads.h"

#include <Core/PlatformInfo.h>

#ifdef THN_PLATFORM_WINDOWS

#include <Windows.h>
#include <Xinput.h>
#include <hidusage.h>

#include <Utils/Logging.h>

namespace Thane {
    static HidProduct FindProduct(HANDLE device) {
        RID_DEVICE_INFO info = {};
        info.cbSize = sizeof(info);

        UINT size = sizeof(info);
        if (GetRawInputDeviceInfoW(device, RIDI_DEVICEINFO, &info, &size) == (UINT)-1 || info.dwType != RIM_TYPEHID)
            return {};

        return { (int)info.hid.dwVendorId, (int)info.hid.dwProductId };
    }

    static std::vector<uint8> ReadInput(HRAWINPUT input) {
        UINT size = 0;
        GetRawInputData(input, RID_INPUT, nullptr, &size, sizeof(RAWINPUTHEADER));

        std::vector<uint8> bytes(size);
        if (GetRawInputData(input, RID_INPUT, bytes.data(), &size, sizeof(RAWINPUTHEADER)) != bytes.size())
            return {};

        return bytes;
    }

    static void AddReports(HidGamepads& gamepads, HRAWINPUT input) {
        std::vector<uint8> bytes = ReadInput(input);
        if (bytes.empty())
            return;

        const RAWINPUT& raw = *reinterpret_cast<const RAWINPUT*>(bytes.data());
        if (raw.header.dwType != RIM_TYPEHID)
            return;

        HidProduct product = FindProduct(raw.header.hDevice);
        const RAWHID& reports = raw.data.hid;
        for (DWORD i = 0; i < reports.dwCount; i++) {
            const BYTE* report = reports.bRawData + i * reports.dwSizeHid;
            gamepads.AddReport(raw.header.hDevice, product, std::vector<uint8>(report, report + reports.dwSizeHid));
        }
    }

    WindowsHidGamepads::WindowsHidGamepads() : m_Gamepads(XUSER_MAX_COUNT) {}

    void WindowsHidGamepads::Listen(void* window) {
        RAWINPUTDEVICE gamepads = { HID_USAGE_PAGE_GENERIC, HID_USAGE_GENERIC_GAMEPAD, RIDEV_INPUTSINK | RIDEV_DEVNOTIFY, (HWND)window };
        if (!RegisterRawInputDevices(&gamepads, 1, sizeof(gamepads)))
            LOG_ERR("[Gamepads] Can't listen to PlayStation gamepads, error %lu\n", GetLastError());
    }

    void WindowsHidGamepads::OnMessage(unsigned int message, uint64 wParam, int64 lParam) {
        if (message == WM_INPUT)
            AddReports(m_Gamepads, (HRAWINPUT)lParam);
        else if (message == WM_INPUT_DEVICE_CHANGE && wParam == GIDC_REMOVAL)
            m_Gamepads.Remove((HANDLE)lParam);
    }

    void WindowsHidGamepads::SendInputs(const GamepadTracker::EventCallbackFn& send) {
        m_Gamepads.SendInputs(send);
    }
}

#endif
