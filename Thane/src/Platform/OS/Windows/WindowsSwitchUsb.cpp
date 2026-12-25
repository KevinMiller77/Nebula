#include "WindowsSwitchUsb.h"

#include <Core/PlatformInfo.h>

#ifdef THN_PLATFORM_WINDOWS

#include <Windows.h>
#include <initguid.h>
#include <cfgmgr32.h>
#include <devpkey.h>
#include <winusb.h>

#include <Platform/HID/Switch2ProStart.h>

namespace Thane {
    static constexpr GUID s_CommandInterface = { 0x6F13725E, 0xEF0E, 0x4FD3, { 0xAE, 0x5F, 0xB2, 0xDE, 0x98, 0x9E, 0xC8, 0x25 } };
    static constexpr const wchar_t* s_UsbStart      = L"USB\\";
    static constexpr const wchar_t* s_InterfaceMark = L"&MI_";

    static constexpr UCHAR s_CommandPipe = 0x02;
    static constexpr UCHAR s_AnswerPipe = 0x82;
    static constexpr ULONG s_TimeoutMilliseconds = 500;
    static constexpr size_t s_MaxAnswerSize = 256;

    class SwitchUsb {
    public:
        explicit SwitchUsb(const std::wstring& path) {
            m_File = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
            if (m_File == INVALID_HANDLE_VALUE || !WinUsb_Initialize(m_File, &m_Usb))
                return;

            for (UCHAR pipe : { s_CommandPipe, s_AnswerPipe }) {
                ULONG timeout = s_TimeoutMilliseconds;
                WinUsb_SetPipePolicy(m_Usb, pipe, PIPE_TRANSFER_TIMEOUT, sizeof(timeout), &timeout);
            }
        }

        ~SwitchUsb() {
            if (m_Usb)
                WinUsb_Free(m_Usb);
            if (m_File != INVALID_HANDLE_VALUE)
                CloseHandle(m_File);
        }

        SwitchUsb(const SwitchUsb&) = delete;
        SwitchUsb& operator=(const SwitchUsb&) = delete;

        std::vector<uint8> Ask(std::vector<uint8> command) {
            ULONG size = 0;
            if (!m_Usb || !WinUsb_WritePipe(m_Usb, s_CommandPipe, command.data(), (ULONG)command.size(), &size, nullptr))
                return {};

            std::vector<uint8> answer(s_MaxAnswerSize);
            if (!WinUsb_ReadPipe(m_Usb, s_AnswerPipe, answer.data(), (ULONG)answer.size(), &size, nullptr))
                return {};

            answer.resize(size);
            return answer;
        }

    private:
        HANDLE m_File = INVALID_HANDLE_VALUE;
        WINUSB_INTERFACE_HANDLE m_Usb = nullptr;
    };

    static bool IsWholeUsbDevice(const std::wstring& id) {
        return id.rfind(s_UsbStart, 0) == 0 && id.find(s_InterfaceMark) == std::wstring::npos;
    }

    // Windows shows the inputs and the commands of one gamepad as two devices. Both are below the same USB device
    static std::wstring FindUsbDevice(const std::wstring& path) {
        wchar_t id[MAX_DEVICE_ID_LEN] = {};
        ULONG size = sizeof(id);
        DEVPROPTYPE type = 0;
        if (CM_Get_Device_Interface_PropertyW(path.c_str(), &DEVPKEY_Device_InstanceId, &type, (PBYTE)id, &size, 0) != CR_SUCCESS)
            return {};

        DEVINST device = 0;
        CONFIGRET result = CM_Locate_DevNodeW(&device, id, CM_LOCATE_DEVNODE_NORMAL);
        while (result == CR_SUCCESS && !IsWholeUsbDevice(id)) {
            result = CM_Get_Parent(&device, device, 0);
            if (result == CR_SUCCESS)
                result = CM_Get_Device_IDW(device, id, MAX_DEVICE_ID_LEN, 0);
        }

        return result == CR_SUCCESS ? id : std::wstring();
    }

    static std::vector<std::wstring> FindCommandPaths() {
        GUID kind = s_CommandInterface;
        ULONG length = 0;
        if (CM_Get_Device_Interface_List_SizeW(&length, &kind, nullptr, CM_GET_DEVICE_INTERFACE_LIST_PRESENT) != CR_SUCCESS)
            return {};

        std::vector<wchar_t> list(length);
        if (CM_Get_Device_Interface_ListW(&kind, nullptr, list.data(), length, CM_GET_DEVICE_INTERFACE_LIST_PRESENT) != CR_SUCCESS)
            return {};

        std::vector<std::wstring> paths;
        for (const wchar_t* path = list.data(); *path; path += paths.back().size() + 1)
            paths.push_back(path);

        return paths;
    }

    std::optional<StickRanges> StartSwitch2ProOnCable(const std::wstring& inputPath) {
        std::wstring gamepad = FindUsbDevice(inputPath);
        if (gamepad.empty())
            return std::nullopt;

        for (const std::wstring& path : FindCommandPaths()) {
            if (FindUsbDevice(path) != gamepad)
                continue;

            SwitchUsb usb(path);
            return StartSwitch2Pro([&usb](const std::vector<uint8>& command) { return usb.Ask(command); });
        }

        return std::nullopt;
    }
}

#endif
