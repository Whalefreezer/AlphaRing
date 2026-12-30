#include "SteamPads.h"

#include "common.h"

#include <setupapi.h>
extern "C" {
#include <hidsdi.h>
#include <hidpi.h>
}

#include <cwchar>
#include <memory>
#include <mutex>
#include <vector>

#pragma comment(lib, "setupapi.lib")
#pragma comment(lib, "hid.lib")

namespace AlphaRing::Input::SteamPads {
    // Proton's own interface class, for its XInput: GUID_DEVINTERFACE_WINEXINPUT
    static constexpr GUID kInterface = {0x6c53d5fd, 0x6480, 0x440f, {0xb6, 0x18, 0x47, 0x67, 0x50, 0xc5, 0xe1, 0xa6}};
    static constexpr DWORD kLookAgain = 1000; // ms between looks for new controllers

    struct Device {
        HANDLE file = INVALID_HANDLE_VALUE;
        PHIDP_PREPARSED_DATA layout = nullptr;
        HIDP_CAPS caps{};
        USHORT motors[2] = {}; // the link collections of the strong and the weak one
        int motor_count = 0;
        UCHAR motor_report = 0;
        OVERLAPPED reading{};
        std::vector<char> report;

        ~Device() {
            if (file != INVALID_HANDLE_VALUE) {
                CancelIoEx(file, &reading);
                DWORD got;
                if (reading.hEvent && !report.empty()) GetOverlappedResult(file, &reading, &got, TRUE);
                CloseHandle(file);
            }
            if (reading.hEvent) CloseHandle(reading.hEvent);
            if (layout) HidD_FreePreparsedData(layout);
        }

        bool Listen() {
            return ReadFile(file, report.data(), (DWORD)report.size(), nullptr, &reading) || GetLastError() == ERROR_IO_PENDING;
        }
    };

    struct Pad {
        std::shared_ptr<Device> device;
        XINPUT_STATE state{};
    };
    static std::mutex s_mutex; // s_pads
    static Pad s_pads[kLast + 1];

    static std::shared_ptr<Device> Open(const wchar_t* path) {
        auto device = std::make_shared<Device>();
        device->file = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                   OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
        if (device->file == INVALID_HANDLE_VALUE || !HidD_GetPreparsedData(device->file, &device->layout) ||
            HidP_GetCaps(device->layout, &device->caps) != HIDP_STATUS_SUCCESS || !device->caps.InputReportByteLength)
            return nullptr;
        std::vector<HIDP_VALUE_CAPS> values(device->caps.NumberOutputValueCaps);
        auto count = (USHORT)values.size();
        if (count && HidP_GetValueCaps(HidP_Output, values.data(), &count, device->layout) == HIDP_STATUS_SUCCESS)
            for (USHORT i = 0; i < count && device->motor_count < 2; ++i) { // haptics page, intensity; the triggers' come after
                if (values[i].UsagePage != 0x0E || values[i].Range.UsageMin != 0x23) continue;
                device->motor_report = values[i].ReportID;
                device->motors[device->motor_count++] = values[i].LinkCollection;
            }
        device->reading.hEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        device->report.resize(device->caps.InputReportByteLength);
        return device->reading.hEvent && device->Listen() ? device : nullptr;
    }

    // The number of the Steam controller at `path`, or -1.
    static int Number(const wchar_t* path) {
        static constexpr wchar_t kSteam[] = L"vid_28de&pid_11ff&xi_";
        std::wstring lower(path);
        for (auto& c : lower) c = (wchar_t)towlower(c);
        auto at = lower.find(kSteam);
        return at == std::wstring::npos ? -1 : (int)wcstol(lower.c_str() + at + std::size(kSteam) - 1, nullptr, 10);
    }

    static void Look() {
        HDEVINFO list = SetupDiGetClassDevsW(&kInterface, nullptr, nullptr, DIGCF_DEVICEINTERFACE | DIGCF_PRESENT);
        if (list == INVALID_HANDLE_VALUE) return;
        SP_DEVICE_INTERFACE_DATA entry{sizeof(entry)};
        for (DWORD i = 0; SetupDiEnumDeviceInterfaces(list, nullptr, &kInterface, i, &entry); ++i) {
            alignas(8) char buffer[sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W) + MAX_PATH * sizeof(wchar_t)];
            auto detail = (SP_DEVICE_INTERFACE_DETAIL_DATA_W*)buffer;
            detail->cbSize = sizeof(*detail);
            if (!SetupDiGetDeviceInterfaceDetailW(list, &entry, detail, sizeof(buffer), nullptr, nullptr)) continue;
            int pad = Number(detail->DevicePath);
            if (pad < kFirst || pad > kLast) continue;
            {
                std::lock_guard lock(s_mutex);
                if (s_pads[pad].device) continue;
            }
            auto device = Open(detail->DevicePath);
            if (!device) continue;
            LOG_INFO("Controller {} found, beyond XInput's four", pad + 1);
            std::lock_guard lock(s_mutex);
            s_pads[pad].device = std::move(device);
            s_pads[pad].state = {};
        }
        SetupDiDestroyDeviceInfoList(list);
    }

    static void Decode(Device& device, XINPUT_GAMEPAD& gamepad) {
        static constexpr WORD kButtons[] = {XINPUT_GAMEPAD_A, XINPUT_GAMEPAD_B, XINPUT_GAMEPAD_X, XINPUT_GAMEPAD_Y,
            XINPUT_GAMEPAD_LEFT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER, XINPUT_GAMEPAD_BACK, XINPUT_GAMEPAD_START,
            XINPUT_GAMEPAD_LEFT_THUMB, XINPUT_GAMEPAD_RIGHT_THUMB};
        static constexpr WORD kUp = XINPUT_GAMEPAD_DPAD_UP, kDown = XINPUT_GAMEPAD_DPAD_DOWN,
                              kLeft = XINPUT_GAMEPAD_DPAD_LEFT, kRight = XINPUT_GAMEPAD_DPAD_RIGHT;
        static constexpr WORD kHat[] = {0, kUp, kUp | kRight, kRight, kRight | kDown, kDown, kDown | kLeft, kLeft, kLeft | kUp};
        auto report = device.report.data();
        auto size = (ULONG)device.report.size();

        gamepad = {};
        USAGE pressed[32];
        ULONG count = (ULONG)std::size(pressed);
        if (HidP_GetUsages(HidP_Input, HID_USAGE_PAGE_BUTTON, 0, pressed, &count, device.layout, report, size) == HIDP_STATUS_SUCCESS)
            for (ULONG i = 0; i < count; ++i)
                if (pressed[i] >= 1 && pressed[i] <= std::size(kButtons)) gamepad.wButtons |= kButtons[pressed[i] - 1];
        const auto value = [&](USAGE usage) -> LONG {
            ULONG v = 0;
            HidP_GetUsageValue(HidP_Input, HID_USAGE_PAGE_GENERIC, 0, usage, &v, device.layout, report, size);
            return (LONG)v;
        };
        const auto flipped = [](LONG v) { return (SHORT)(v <= -32768 ? 32767 : -v); };
        if (LONG hat = value(HID_USAGE_GENERIC_HATSWITCH); hat >= 0 && hat < (LONG)std::size(kHat)) gamepad.wButtons |= kHat[hat];
        gamepad.sThumbLX = (SHORT)value(HID_USAGE_GENERIC_X);
        gamepad.sThumbLY = flipped((SHORT)value(HID_USAGE_GENERIC_Y));
        gamepad.sThumbRX = (SHORT)value(HID_USAGE_GENERIC_RX);
        gamepad.sThumbRY = flipped((SHORT)value(HID_USAGE_GENERIC_RY));
        // One that hasn't moved since its controller came back reads as INT_MIN: let go.
        const auto trigger = [&](USAGE usage) -> BYTE {
            LONG v = value(usage);
            return v < 0 || v > 32767 ? 0 : (BYTE)(v * 255 / 32767);
        };
        gamepad.bLeftTrigger = trigger(HID_USAGE_GENERIC_Z);
        gamepad.bRightTrigger = trigger(HID_USAGE_GENERIC_RZ);
    }

    static DWORD WINAPI Run(void*) {
        ULONGLONG looked = 0;
        for (;;) {
            if (auto now = GetTickCount64(); !looked || now - looked >= kLookAgain) {
                Look();
                looked = now;
            }
            std::shared_ptr<Device> devices[kLast + 1];
            HANDLE events[kLast + 1];
            int pads[kLast + 1], count = 0;
            {
                std::lock_guard lock(s_mutex);
                for (int pad = kFirst; pad <= kLast; ++pad)
                    if (s_pads[pad].device) devices[count] = s_pads[pad].device, pads[count++] = pad;
            }
            if (!count) {
                Sleep(kLookAgain);
                continue;
            }
            for (int i = 0; i < count; ++i) events[i] = devices[i]->reading.hEvent;
            if (WaitForMultipleObjects(count, events, FALSE, kLookAgain) == WAIT_TIMEOUT) continue;
            for (int i = 0; i < count; ++i) { // all that are ready: the first one busy mustn't keep the others waiting
                auto& device = *devices[i];
                DWORD got = 0;
                bool there = GetOverlappedResult(device.file, &device.reading, &got, FALSE);
                if (!there && GetLastError() == ERROR_IO_INCOMPLETE) continue;
                XINPUT_GAMEPAD gamepad{};
                if (there) {
                    Decode(device, gamepad);
                    there = device.Listen();
                }
                std::lock_guard lock(s_mutex);
                auto& pad = s_pads[pads[i]];
                if (there) {
                    pad.state.Gamepad = gamepad;
                    ++pad.state.dwPacketNumber;
                } else {
                    LOG_INFO("Controller {} is gone", pads[i] + 1);
                    device.report.clear(); // nothing pending to wait for
                    pad = {};
                }
            }
        }
    }

    void Start() {
        if (HANDLE thread = CreateThread(nullptr, 0, Run, nullptr, 0, nullptr)) CloseHandle(thread);
    }

    bool Read(int pad, XINPUT_STATE* state) {
        if (pad < kFirst || pad > kLast) return false;
        std::lock_guard lock(s_mutex);
        if (!s_pads[pad].device) return false;
        *state = s_pads[pad].state;
        return true;
    }

    void Vibrate(int pad, const XINPUT_VIBRATION& vibration) {
        std::shared_ptr<Device> device;
        if (pad >= kFirst && pad <= kLast) {
            std::lock_guard lock(s_mutex);
            device = s_pads[pad].device;
        }
        if (!device || !device->motor_count) return;
        std::vector<char> report(device->caps.OutputReportByteLength);
        report[0] = (char)device->motor_report;
        const WORD speeds[2] = {vibration.wLeftMotorSpeed, vibration.wRightMotorSpeed};
        for (int i = 0; i < device->motor_count; ++i)
            HidP_SetUsageValue(HidP_Output, 0x0E, device->motors[i], 0x23, speeds[i], device->layout, report.data(), (ULONG)report.size());
        OVERLAPPED writing{};
        writing.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        DWORD wrote;
        if (WriteFile(device->file, report.data(), (DWORD)report.size(), nullptr, &writing) || GetLastError() == ERROR_IO_PENDING)
            GetOverlappedResult(device->file, &writing, &wrote, TRUE);
        CloseHandle(writing.hEvent);
    }
}
