#include "WindowsHidGamepads.h"

#include <Core/PlatformInfo.h>

#ifdef THN_PLATFORM_WINDOWS

#include <Windows.h>
#include <Xinput.h>
#include <hidusage.h>
#include <hidsdi.h>
#include <bluetoothapis.h>

#include <Platform/HID/PlayStationReport.h>
#include <Utils/Logging.h>

#include "WindowsSwitchUsb.h"

namespace Thane {
    static constexpr const wchar_t* s_BluetoothService = L"{00001124-";
    static constexpr size_t s_MaxSerialLength = 127;
    static constexpr size_t s_CableFeatureSize = 64;
    static constexpr float s_SwitchRetrySeconds = 1.0f;

    static HidProduct FindProduct(HANDLE device) {
        RID_DEVICE_INFO info = {};
        info.cbSize = sizeof(info);

        UINT size = sizeof(info);
        if (GetRawInputDeviceInfoW(device, RIDI_DEVICEINFO, &info, &size) == (UINT)-1 || info.dwType != RIM_TYPEHID)
            return {};

        return { (int)info.hid.dwVendorId, (int)info.hid.dwProductId };
    }

    static std::wstring FindPath(HANDLE device) {
        UINT length = 0;
        GetRawInputDeviceInfoW(device, RIDI_DEVICENAME, nullptr, &length);

        std::wstring path(length, L'\0');
        if (GetRawInputDeviceInfoW(device, RIDI_DEVICENAME, path.data(), &length) == (UINT)-1)
            return {};

        return path;
    }

    static uint64 ReadBluetoothAddress(HANDLE file) {
        wchar_t serialNumber[s_MaxSerialLength] = {};
        return HidD_GetSerialNumberString(file, serialNumber, sizeof(serialNumber)) ? ParseGamepadAddress(serialNumber) : 0;
    }

    static uint64 ReadCableAddress(HANDLE file, uint8 addressReport) {
        std::vector<uint8> bytes(s_CableFeatureSize);
        bytes.front() = addressReport;
        return HidD_GetFeature(file, bytes.data(), (ULONG)bytes.size()) ? ReadGamepadAddress(bytes) : 0;
    }

    static uint64 ReadAddress(const std::wstring& path, bool isBluetooth, uint8 addressReport) {
        HANDLE file = CreateFileW(path.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            return 0;

        uint64 address = isBluetooth ? ReadBluetoothAddress(file) : ReadCableAddress(file, addressReport);
        CloseHandle(file);
        return address;
    }

    static void AddDevice(HidGamepads& gamepads, HANDLE handle) {
        HidDevice device;
        device.Product = FindProduct(handle);
        if (device.Product.Vendor == 0)
            return;

        std::wstring path = FindPath(handle);
        device.IsBluetooth = path.find(s_BluetoothService) != std::wstring::npos;

        if (std::optional<uint8> addressReport = FindAddressReport(device.Product)) {
            device.Address = ReadAddress(path, device.IsBluetooth, *addressReport);
            if (device.Address == 0)
                LOG_ERR("[Gamepads] Can't read the address of a PlayStation gamepad, so it can count twice\n");
        }

        gamepads.Add(handle, device);
    }

    static bool IsBluetoothConnected(uint64 address) {
        BLUETOOTH_DEVICE_INFO info = {};
        info.dwSize = sizeof(info);
        info.Address.ullLong = address;

        return BluetoothGetDeviceInfo(nullptr, &info) == ERROR_SUCCESS && info.fConnected;
    }

    static std::vector<uint8> ReadInput(HRAWINPUT input) {
        UINT size = 0;
        GetRawInputData(input, RID_INPUT, nullptr, &size, sizeof(RAWINPUTHEADER));

        std::vector<uint8> bytes(size);
        if (GetRawInputData(input, RID_INPUT, bytes.data(), &size, sizeof(RAWINPUTHEADER)) != bytes.size())
            return {};

        return bytes;
    }

    static std::future<std::optional<StickRanges>> StartSwitchInBackground(HANDLE handle) {
        return std::async(std::launch::async, StartSwitch2ProOnCable, FindPath(handle));
    }

    WindowsHidGamepads::WindowsHidGamepads() : m_Gamepads(XUSER_MAX_COUNT) {}

    void WindowsHidGamepads::Listen(void* window) {
        RAWINPUTDEVICE gamepads = { HID_USAGE_PAGE_GENERIC, HID_USAGE_GENERIC_GAMEPAD, RIDEV_INPUTSINK | RIDEV_DEVNOTIFY, (HWND)window };
        if (!RegisterRawInputDevices(&gamepads, 1, sizeof(gamepads)))
            LOG_ERR("[Gamepads] Can't listen to PlayStation and Nintendo gamepads, error %lu\n", GetLastError());
    }

    void WindowsHidGamepads::OnMessage(unsigned int message, uint64 wParam, int64 lParam) {
        if (message == WM_INPUT)
            AddReports(lParam);
        if (message != WM_INPUT_DEVICE_CHANGE)
            return;

        HANDLE handle = (HANDLE)lParam;
        if (wParam == GIDC_REMOVAL) {
            m_SwitchStarts.erase(handle);
            m_Gamepads.Remove(handle);
        } else if (IsSwitch2Pro(FindProduct(handle)) && !m_SwitchStarts.count(handle)) {
            m_SwitchStarts[handle].Answer = StartSwitchInBackground(handle);
        }
    }

    void WindowsHidGamepads::AddReports(int64 input) {
        std::vector<uint8> bytes = ReadInput((HRAWINPUT)input);
        if (bytes.empty())
            return;

        const RAWINPUT& raw = *reinterpret_cast<const RAWINPUT*>(bytes.data());
        if (raw.header.dwType != RIM_TYPEHID)
            return;

        HANDLE handle = raw.header.hDevice;
        if (!m_Gamepads.IsKnown(handle) && !m_SwitchStarts.count(handle))
            AddDevice(m_Gamepads, handle);

        const RAWHID& reports = raw.data.hid;
        for (DWORD i = 0; i < reports.dwCount; i++) {
            const BYTE* report = reports.bRawData + i * reports.dwSizeHid;
            m_Gamepads.AddReport(handle, std::vector<uint8>(report, report + reports.dwSizeHid));
        }
    }

    // Another program, such as Steam, can keep us from starting it. Then it is read with the usual ranges, and we go on trying
    void WindowsHidGamepads::FinishSwitchStarts(float passedSeconds) {
        for (auto start = m_SwitchStarts.begin(); start != m_SwitchStarts.end();) {
            auto& [handle, attempt] = *start;

            if (!attempt.Answer.valid()) {
                attempt.SecondsToNextTry -= passedSeconds;
                if (attempt.SecondsToNextTry <= 0.0f)
                    attempt.Answer = StartSwitchInBackground(handle);
            } else if (attempt.Answer.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
                std::optional<StickRanges> ranges = attempt.Answer.get();
                bool isNew = !m_Gamepads.IsKnown(handle);
                if (!ranges && isNew)
                    LOG_ERR("[Gamepads] Can't start a Switch 2 Pro. Another program may be using it\n");
                if (ranges || isNew)
                    m_Gamepads.Add(handle, { FindProduct(handle), 0, false, ranges.value_or(StickRanges()) });

                if (ranges) {
                    start = m_SwitchStarts.erase(start);
                    continue;
                }

                attempt.SecondsToNextTry = s_SwitchRetrySeconds;
            }

            ++start;
        }
    }

    void WindowsHidGamepads::SendInputs(const GamepadTracker::EventCallbackFn& send) {
        auto now = std::chrono::steady_clock::now();
        float passedSeconds = std::chrono::duration<float>(now - m_LastFrame).count();
        m_LastFrame = now;

        FinishSwitchStarts(passedSeconds);
        m_Gamepads.LetGoOfSwitchedOff(passedSeconds, IsBluetoothConnected);
        m_Gamepads.SendInputs(send);
    }
}

#endif
