#pragma once

#include <vector>

#include <Platform/HID/SwitchReport.h>

using Bytes = std::vector<uint8>;

inline const Thane::HidProduct SwitchPro = { 0x057E, 0x2009 };
inline const Thane::HidProduct Switch2Pro = { 0x057E, 0x2069 };

inline Bytes PackPlace(int x, int y) {
    return { (uint8)x, (uint8)(x >> 8 | (y & 0x0F) << 4), (uint8)(y >> 4) };
}

inline Bytes HoldSwitchSouth(const Bytes& leftStick, const Bytes& rightStick) {
    Bytes bytes = { 0x09, 0x00, 0x00, 0x01, 0x00, 0x00 };
    bytes.insert(bytes.end(), leftStick.begin(), leftStick.end());
    bytes.insert(bytes.end(), rightStick.begin(), rightStick.end());
    bytes.resize(64);
    return bytes;
}
