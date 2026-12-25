#include "WindowsSwitchHid.h"

#include <Core/PlatformInfo.h>

#ifdef THN_PLATFORM_WINDOWS

#include <Windows.h>
#include <hidsdi.h>

#include <Platform/HID/SwitchProStart.h>

namespace Thane {
    static constexpr DWORD s_TimeoutMilliseconds = 300;

    class HidChannel {
    public:
        explicit HidChannel(const std::wstring& path) {
            m_File = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
            m_Finished = CreateEventW(nullptr, TRUE, FALSE, nullptr);

            PHIDP_PREPARSED_DATA description = nullptr;
            if (m_File == INVALID_HANDLE_VALUE || !HidD_GetPreparsedData(m_File, &description))
                return;

            HidP_GetCaps(description, &m_Sizes);
            HidD_FreePreparsedData(description);
        }

        ~HidChannel() {
            if (m_File != INVALID_HANDLE_VALUE)
                CloseHandle(m_File);
            if (m_Finished)
                CloseHandle(m_Finished);
        }

        HidChannel(const HidChannel&) = delete;
        HidChannel& operator=(const HidChannel&) = delete;

        bool Send(std::vector<uint8> report) {
            if (report.size() > m_Sizes.OutputReportByteLength)
                return false;

            report.resize(m_Sizes.OutputReportByteLength);
            OVERLAPPED progress = MakeProgress();
            return WaitFor(WriteFile(m_File, report.data(), (DWORD)report.size(), nullptr, &progress), progress) > 0;
        }

        std::vector<uint8> WaitForReport() {
            std::vector<uint8> report(m_Sizes.InputReportByteLength);
            if (report.empty())
                return {};

            OVERLAPPED progress = MakeProgress();
            report.resize(WaitFor(ReadFile(m_File, report.data(), (DWORD)report.size(), nullptr, &progress), progress));
            return report;
        }

    private:
        OVERLAPPED MakeProgress() const {
            OVERLAPPED progress = {};
            progress.hEvent = m_Finished;
            return progress;
        }

        // Windows writes into the buffer until it has finished or has really stopped, so this always waits for one of the two
        DWORD WaitFor(BOOL isDone, OVERLAPPED& progress) {
            if (!isDone && GetLastError() != ERROR_IO_PENDING)
                return 0;

            if (WaitForSingleObject(m_Finished, s_TimeoutMilliseconds) != WAIT_OBJECT_0)
                CancelIoEx(m_File, &progress);

            DWORD size = 0;
            return GetOverlappedResult(m_File, &progress, &size, TRUE) ? size : 0;
        }

        HANDLE m_File = INVALID_HANDLE_VALUE;
        HANDLE m_Finished = nullptr;
        HIDP_CAPS m_Sizes = {};
    };

    std::optional<StickRanges> StartSwitchProOverHid(const std::wstring& path, bool isBluetooth) {
        HidChannel hid(path);
        SwitchProChannel channel;
        channel.Send = [&hid](const std::vector<uint8>& report) { return hid.Send(report); };
        channel.WaitForReport = [&hid] { return hid.WaitForReport(); };

        return StartSwitchPro(channel, isBluetooth);
    }
}

#endif
