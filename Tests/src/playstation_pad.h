#pragma once

#include <vector>

#include <Platform/HID/PlayStationReport.h>

using Bytes = std::vector<uint8>;

inline const Thane::HidProduct DualSense = { 0x054C, 0x0CE6 };
inline const Thane::HidProduct DualShock = { 0x054C, 0x09CC };

struct PlayStationPad {
    uint8 Sticks[4] = { 128, 128, 128, 128 };
    uint8 Triggers[2] = { 0, 0 };
    uint8 Buttons[3] = { 8, 0, 0 };

    Bytes DualShockCable() const { return InDualShockPlaces(64); }
    Bytes DualSenseSimpleBluetooth(size_t size = 78) const { return InDualShockPlaces(size); }

    Bytes InDualShockPlaces(size_t size) const {
        Bytes bytes = { 0x01, Sticks[0], Sticks[1], Sticks[2], Sticks[3], Buttons[0], Buttons[1], Buttons[2], Triggers[0], Triggers[1] };
        bytes.resize(size);
        return bytes;
    }

    Bytes DualShockBluetooth() const {
        Bytes bytes = InDualShockPlaces(76);
        bytes.front() = 0x11;
        bytes.insert(bytes.begin() + 1, { 0xC0, 0x00 });
        return bytes;
    }

    Bytes DualSenseCable() const {
        Bytes bytes = { 0x01, Sticks[0], Sticks[1], Sticks[2], Sticks[3], Triggers[0], Triggers[1], 0x55, Buttons[0], Buttons[1], Buttons[2] };
        bytes.resize(64);
        return bytes;
    }

    Bytes DualSenseBluetooth() const {
        Bytes bytes = DualSenseCable();
        bytes.front() = 0x31;
        bytes.insert(bytes.begin() + 1, 0x10);
        bytes.resize(78);
        return bytes;
    }
};
