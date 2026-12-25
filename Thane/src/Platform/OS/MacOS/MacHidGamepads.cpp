#include "MacHidGamepads.h"

#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/hid/IOHIDManager.h>

#include <Utils/Logging.h>

#include "MacSwitchUsb.h"

namespace Thane {
    static constexpr int s_FirstNumber = 8;
    static constexpr size_t s_ReportSize = 64;

    static const CFStringRef s_RunLoopMode = CFSTR("ThaneGamepads");

    static CFDictionaryRef MatchProduct(const HidProduct& product) {
        CFNumberRef vendorNumber = CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &product.Vendor);
        CFNumberRef productNumber = CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &product.Product);

        const void* keys[] = { CFSTR(kIOHIDVendorIDKey), CFSTR(kIOHIDProductIDKey) };
        const void* values[] = { vendorNumber, productNumber };
        CFDictionaryRef match = CFDictionaryCreate(kCFAllocatorDefault, keys, values, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);

        CFRelease(vendorNumber);
        CFRelease(productNumber);
        return match;
    }

    static uint64 FindDeviceId(IOHIDDeviceRef device) {
        uint64_t id = 0;
        IORegistryEntryGetRegistryEntryID(IOHIDDeviceGetService(device), &id);
        return id;
    }

    static void OnReport(void* gamepads, IOReturn, void* device, IOHIDReportType, uint32_t, uint8_t* bytes, CFIndex size) {
        static_cast<HidGamepads*>(gamepads)->AddReport(device, std::vector<uint8>(bytes, bytes + size));
    }

    // Apple's GameController doesn't know a Switch 2 Pro, so its reports come from the USB device itself
    MacHidGamepads::MacHidGamepads() : m_Gamepads(s_FirstNumber) {
        m_Manager = IOHIDManagerCreate(kCFAllocatorDefault, kIOHIDOptionsTypeNone);

        CFDictionaryRef match = MatchProduct(Switch2ProProduct);
        IOHIDManagerSetDeviceMatching(m_Manager, match);
        CFRelease(match);

        IOHIDManagerRegisterDeviceMatchingCallback(m_Manager, OnPluggedIn, this);
        IOHIDManagerRegisterDeviceRemovalCallback(m_Manager, OnUnplugged, this);
        IOHIDManagerScheduleWithRunLoop(m_Manager, CFRunLoopGetCurrent(), s_RunLoopMode);

        IOReturn result = IOHIDManagerOpen(m_Manager, kIOHIDOptionsTypeNone);
        if (result != kIOReturnSuccess)
            LOG_ERR("[Gamepads] Can't listen to Nintendo gamepads, error %x\n", result);
    }

    MacHidGamepads::~MacHidGamepads() {
        IOHIDManagerUnscheduleFromRunLoop(m_Manager, CFRunLoopGetCurrent(), s_RunLoopMode);
        IOHIDManagerClose(m_Manager, kIOHIDOptionsTypeNone);
        CFRelease(m_Manager);
    }

    void MacHidGamepads::OnPluggedIn(void* gamepads, int, void*, IOHIDDeviceRef device) {
        auto& self = *static_cast<MacHidGamepads*>(gamepads);

        std::vector<uint8>& buffer = self.m_ReportBuffers[device];
        buffer.resize(s_ReportSize);
        IOHIDDeviceRegisterInputReportCallback(device, buffer.data(), (CFIndex)buffer.size(), OnReport, &self.m_Gamepads);

        self.m_Starter.Begin(device, { Switch2ProProduct }, [id = FindDeviceId(device)] { return StartSwitch2ProOnCable(id); });
    }

    void MacHidGamepads::OnUnplugged(void* gamepads, int, void*, IOHIDDeviceRef device) {
        auto& self = *static_cast<MacHidGamepads*>(gamepads);
        self.m_Starter.Cancel(device);
        self.m_Gamepads.Remove(device);

        std::vector<uint8>& buffer = self.m_ReportBuffers[device];
        IOHIDDeviceRegisterInputReportCallback(device, buffer.data(), (CFIndex)buffer.size(), nullptr, nullptr);
        self.m_ReportBuffers.erase(device);
    }

    void MacHidGamepads::SendInputs(const GamepadTracker::EventCallbackFn& send) {
        while (CFRunLoopRunInMode(s_RunLoopMode, 0.0, true) == kCFRunLoopRunHandledSource) {}

        auto now = std::chrono::steady_clock::now();
        float passedSeconds = std::chrono::duration<float>(now - m_LastFrame).count();
        m_LastFrame = now;

        m_Starter.AddStarted(m_Gamepads, passedSeconds);
        m_Gamepads.SendInputs(send);
    }
}
