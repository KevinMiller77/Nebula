#include "PlayStationReport.h"

#include <algorithm>
#include <cwctype>

namespace Thane {
    static constexpr int s_Sony = 0x054C;
    static constexpr int s_DualSenses[] = { 0x0CE6, 0x0DF2 };
    static constexpr int s_DualShocks[] = { 0x05C4, 0x09CC, 0x0BA0 };
    static constexpr int s_DualShockAdapter = 0x0BA0;

    static constexpr size_t s_CableSize = 64;
    static constexpr size_t s_BluetoothSizes[] = { 10, 78 };

    static constexpr uint8 s_DualSenseAddressReport = 0x09;
    static constexpr uint8 s_DualShockAddressReport = 0x12;
    static constexpr size_t s_AddressSize = 6;

    static constexpr size_t s_AdapterState = 31;
    static constexpr uint8 s_IsAdapterEmpty = 0x04;

    struct ReportLayout {
        size_t Sticks;
        size_t Triggers;
        size_t Buttons;
    };

    static constexpr ReportLayout s_DualShockCable = { 1, 8, 5 };
    static constexpr ReportLayout s_DualShockBluetooth = { 3, 10, 7 };
    static constexpr ReportLayout s_DualSenseCable = { 1, 5, 8 };
    static constexpr ReportLayout s_DualSenseBluetooth = { 2, 6, 9 };

    struct ReportButton {
        GamepadCode Input;
        size_t Byte;
        int Bit;
    };

    static constexpr ReportButton s_Buttons[] = {
        { GamepadCode::West, 0, 4 }, { GamepadCode::South, 0, 5 }, { GamepadCode::East, 0, 6 }, { GamepadCode::North, 0, 7 },
        { GamepadCode::LeftShoulder, 1, 0 }, { GamepadCode::RightShoulder, 1, 1 },
        { GamepadCode::Select, 1, 4 }, { GamepadCode::Start, 1, 5 },
        { GamepadCode::LeftStickPress, 1, 6 }, { GamepadCode::RightStickPress, 1, 7 },
        { GamepadCode::TouchpadPress, 2, 1 }
    };

    template<typename Number, size_t Count>
    static bool Contains(const Number (&numbers)[Count], Number number) {
        return std::find(std::begin(numbers), std::end(numbers), number) != std::end(numbers);
    }

    // Over Bluetooth, a DualSense sends its inputs in the places of a DualShock 4 on a cable, until a program asks it for more
    static std::optional<ReportLayout> FindFirstLayout(bool isDualSense, size_t size) {
        if (!isDualSense || Contains(s_BluetoothSizes, size))
            return s_DualShockCable;

        return size == s_CableSize ? std::optional(s_DualSenseCable) : std::nullopt;
    }

    static std::optional<ReportLayout> FindLayout(const HidProduct& product, const std::vector<uint8>& bytes) {
        bool isDualSense = Contains(s_DualSenses, product.Product);
        bool isDualShock = Contains(s_DualShocks, product.Product);
        if (product.Vendor != s_Sony || bytes.empty() || (!isDualSense && !isDualShock))
            return std::nullopt;

        switch (bytes.front()) {
            case 0x01: return FindFirstLayout(isDualSense, bytes.size());
            case 0x11: return isDualShock ? std::optional(s_DualShockBluetooth) : std::nullopt;
            case 0x31: return isDualSense ? std::optional(s_DualSenseBluetooth) : std::nullopt;
            default:   return std::nullopt;
        }
    }

    static Vec2f ReadStick(const uint8* bytes) {
        auto scaleAxis = [](uint8 value) { return std::clamp((value - 128) / 127.0f, -1.0f, 1.0f); };
        return { scaleAxis(bytes[0]), -scaleAxis(bytes[1]) };
    }

    static Vec2f ReadTrigger(uint8 value) {
        return { value / 255.0f, 0.0f };
    }

    // Clockwise from up, and 8 is at rest
    static Vec2f ReadDirectionPad(uint8 buttons) {
        static const Vec2f s_Directions[] = { { 0, 1 }, { 1, 1 }, { 1, 0 }, { 1, -1 }, { 0, -1 }, { -1, -1 }, { -1, 0 }, { -1, 1 } };

        size_t direction = buttons & 0x0F;
        return direction < std::size(s_Directions) ? s_Directions[direction] : Vec2f(0.0f, 0.0f);
    }

    // Sony's USB adapter for a DualShock 4 also sends reports while no gamepad is connected to it
    static bool IsEmptyAdapter(const HidProduct& product, const std::vector<uint8>& bytes) {
        return product.Product == s_DualShockAdapter && bytes.size() > s_AdapterState && (bytes[s_AdapterState] & s_IsAdapterEmpty);
    }

    static void LetGo(GamepadTracker::Amounts& amounts) {
        for (auto& [input, amount] : amounts)
            amount = Vec2f(0.0f, 0.0f);
    }

    void GamepadReport::LetGoOfEverything() {
        LetGo(Sticks);
        LetGo(Buttons);
    }

    // The report that holds the gamepad's own Bluetooth address. Sony's adapter has none, as its gamepad can change
    std::optional<uint8> FindAddressReport(const HidProduct& product) {
        if (product.Vendor != s_Sony || product.Product == s_DualShockAdapter)
            return std::nullopt;

        if (Contains(s_DualSenses, product.Product))
            return s_DualSenseAddressReport;

        return Contains(s_DualShocks, product.Product) ? std::optional(s_DualShockAddressReport) : std::nullopt;
    }

    uint64 ReadGamepadAddress(const std::vector<uint8>& addressReport) {
        if (addressReport.size() <= s_AddressSize)
            return 0;

        uint64 address = 0;
        for (size_t i = s_AddressSize; i > 0; i--)
            address = address << 8 | addressReport[i];

        return address;
    }

    // Over Bluetooth, the serial number is the address in hex digits
    uint64 ParseGamepadAddress(const std::wstring& serialNumber) {
        bool isAddress = serialNumber.size() == 2 * s_AddressSize && std::all_of(serialNumber.begin(), serialNumber.end(), std::iswxdigit);
        return isAddress ? std::stoull(serialNumber, nullptr, 16) : 0;
    }

    std::optional<GamepadReport> ReadPlayStationReport(const HidProduct& product, const std::vector<uint8>& bytes) {
        std::optional<ReportLayout> layout = FindLayout(product, bytes);
        if (!layout || bytes.size() < std::max(layout->Triggers + 2, layout->Buttons + 3))
            return std::nullopt;

        const uint8* sticks = &bytes[layout->Sticks];
        const uint8* triggers = &bytes[layout->Triggers];
        const uint8* buttons = &bytes[layout->Buttons];

        GamepadReport report;
        report.Sticks = { { GamepadCode::LeftStick, ReadStick(sticks) }, { GamepadCode::RightStick, ReadStick(sticks + 2) } };
        report.Buttons = {
            { GamepadCode::DPad, ReadDirectionPad(buttons[0]) },
            { GamepadCode::LeftTrigger, ReadTrigger(triggers[0]) },
            { GamepadCode::RightTrigger, ReadTrigger(triggers[1]) }
        };

        for (const ReportButton& button : s_Buttons)
            report.Buttons[button.Input] = { (float)((buttons[button.Byte] >> button.Bit) & 1), 0.0f };

        if (IsEmptyAdapter(product, bytes))
            report.LetGoOfEverything();

        return report;
    }
}
