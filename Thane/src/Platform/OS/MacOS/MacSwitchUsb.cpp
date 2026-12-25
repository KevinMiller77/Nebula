#include "MacSwitchUsb.h"

#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOCFPlugIn.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/usb/IOUSBHostFamilyDefinitions.h>
#include <IOKit/usb/IOUSBLib.h>

#include <Platform/HID/Switch2ProStart.h>

namespace Thane {
    static constexpr int s_CommandInterface = 1;
    static constexpr UInt32 s_TimeoutMilliseconds = 500;
    static constexpr UInt32 s_PacketSize = 64;

    class SwitchUsb {
    public:
        explicit SwitchUsb(io_service_t service) {
            IOCFPlugInInterface** plugin = nullptr;
            SInt32 score = 0;
            if (IOCreatePlugInInterfaceForService(service, kIOUSBInterfaceUserClientTypeID, kIOCFPlugInInterfaceID, &plugin, &score) != kIOReturnSuccess || !plugin)
                return;

            (*plugin)->QueryInterface(plugin, CFUUIDGetUUIDBytes(kIOUSBInterfaceInterfaceID300), (LPVOID*)&m_Usb);
            IODestroyPlugInInterface(plugin);

            m_IsOpen = m_Usb && (*m_Usb)->USBInterfaceOpen(m_Usb) == kIOReturnSuccess;
            if (m_IsOpen)
                FindPipes();
        }

        ~SwitchUsb() {
            if (m_IsOpen)
                (*m_Usb)->USBInterfaceClose(m_Usb);
            if (m_Usb)
                (*m_Usb)->Release(m_Usb);
        }

        SwitchUsb(const SwitchUsb&) = delete;
        SwitchUsb& operator=(const SwitchUsb&) = delete;

        std::vector<uint8> Ask(std::vector<uint8> command) {
            if (!m_CommandPipe || !m_AnswerPipe)
                return {};
            if ((*m_Usb)->WritePipeTO(m_Usb, m_CommandPipe, command.data(), (UInt32)command.size(), s_TimeoutMilliseconds, s_TimeoutMilliseconds) != kIOReturnSuccess)
                return {};

            std::vector<uint8> answer;
            UInt32 size = s_PacketSize;
            while (size == s_PacketSize) {
                uint8 packet[s_PacketSize] = {};
                if ((*m_Usb)->ReadPipeTO(m_Usb, m_AnswerPipe, packet, &size, s_TimeoutMilliseconds, s_TimeoutMilliseconds) != kIOReturnSuccess) {
                    (*m_Usb)->ClearPipeStallBothEnds(m_Usb, m_AnswerPipe);
                    return {};
                }

                answer.insert(answer.end(), packet, packet + size);
            }

            return answer;
        }

    private:
        void FindPipes() {
            UInt8 count = 0;
            (*m_Usb)->GetNumEndpoints(m_Usb, &count);

            for (UInt8 pipe = 1; pipe <= count; pipe++) {
                UInt8 direction = 0, number = 0, type = 0, interval = 0;
                UInt16 size = 0;
                (*m_Usb)->GetPipeProperties(m_Usb, pipe, &direction, &number, &type, &size, &interval);

                if (type == kUSBBulk)
                    (direction == kUSBOut ? m_CommandPipe : m_AnswerPipe) = pipe;
            }
        }

        IOUSBInterfaceInterface300** m_Usb = nullptr;
        bool m_IsOpen = false;

        UInt8 m_CommandPipe = 0;
        UInt8 m_AnswerPipe = 0;
    };

    // The inputs and the commands of one gamepad are two parts of the same USB device
    static io_service_t FindUsbDevice(uint64 inputDeviceId) {
        io_registry_entry_t entry = IOServiceGetMatchingService(kIOMainPortDefault, IORegistryEntryIDMatching(inputDeviceId));
        while (entry && !IOObjectConformsTo(entry, kIOUSBHostDeviceClassName)) {
            io_registry_entry_t parent = 0;
            IORegistryEntryGetParentEntry(entry, kIOServicePlane, &parent);
            IOObjectRelease(entry);
            entry = parent;
        }

        return entry;
    }

    static int ReadInterfaceNumber(io_service_t service) {
        CFTypeRef property = IORegistryEntryCreateCFProperty(service, CFSTR(kUSBHostMatchingPropertyInterfaceNumber), kCFAllocatorDefault, 0);
        if (!property)
            return -1;

        int number = -1;
        if (CFGetTypeID(property) == CFNumberGetTypeID())
            CFNumberGetValue((CFNumberRef)property, kCFNumberIntType, &number);

        CFRelease(property);
        return number;
    }

    static io_service_t FindCommandInterface(io_service_t device) {
        io_iterator_t children = 0;
        if (IORegistryEntryGetChildIterator(device, kIOServicePlane, &children) != kIOReturnSuccess)
            return 0;

        io_service_t child = IOIteratorNext(children);
        while (child && ReadInterfaceNumber(child) != s_CommandInterface) {
            IOObjectRelease(child);
            child = IOIteratorNext(children);
        }

        IOObjectRelease(children);
        return child;
    }

    std::optional<StickRanges> StartSwitch2ProOnCable(uint64 inputDeviceId) {
        io_service_t device = FindUsbDevice(inputDeviceId);
        if (!device)
            return std::nullopt;

        io_service_t commands = FindCommandInterface(device);
        IOObjectRelease(device);
        if (!commands)
            return std::nullopt;

        SwitchUsb usb(commands);
        IOObjectRelease(commands);
        return StartSwitch2Pro([&usb](const std::vector<uint8>& command) { return usb.Ask(command); });
    }
}
