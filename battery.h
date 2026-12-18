#pragma once
#include <windows.h>
#include <setupapi.h>
#include <hidsdi.h>

struct Battery {
    int percent = -1;
    int status = -1;
};

static bool transfer(HANDLE device, BYTE *data, bool send, DWORD timeout) {
    OVERLAPPED op{};
    op.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!op.hEvent) return false;
    DWORD count = 0;
    BOOL ok = send ? WriteFile(device, data, 20, &count, &op)
                   : ReadFile(device, data, 20, &count, &op);
    if (!ok && GetLastError() == ERROR_IO_PENDING) {
        if (WaitForSingleObject(op.hEvent, timeout) != WAIT_OBJECT_0)
            CancelIoEx(device, &op);
        ok = GetOverlappedResult(device, &op, &count, TRUE);
    }
    CloseHandle(op.hEvent);
    return ok && count == 20;
}

// HID++ long report, first paired device, software ID 0xB.
static bool query(HANDLE device, BYTE feature, BYTE function, BYTE *reply) {
    BYTE request[20] = {0x11, 1, feature, BYTE(function | 0x0B)};
    if (!feature) {
        request[4] = 0x10;
        request[5] = 0x04; // Unified Battery
    }
    if (!transfer(device, request, true, 300)) return false;
    DWORD start = GetTickCount();
    for (;;) {
        DWORD elapsed = GetTickCount() - start;
        if (elapsed >= 600 || !transfer(device, reply, false, 600 - elapsed))
            return false;
        if (!memcmp(reply, request, 4)) return true;
    }
}

static Battery readBattery() {
    GUID hid;
    HidD_GetHidGuid(&hid);
    auto list = SetupDiGetClassDevsW(&hid, nullptr, nullptr, DIGCF_DEVICEINTERFACE | DIGCF_PRESENT);
    if (list == INVALID_HANDLE_VALUE) return {};
    SP_DEVICE_INTERFACE_DATA iface{};
    iface.cbSize = sizeof(iface);
    Battery result;
    for (DWORD i = 0; SetupDiEnumDeviceInterfaces(list, nullptr, &hid, i, &iface); ++i) {
        alignas(SP_DEVICE_INTERFACE_DETAIL_DATA_W) BYTE storage[2048]{};
        auto info = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(storage);
        info->cbSize = sizeof(*info);
        if (!SetupDiGetDeviceInterfaceDetailW(list, &iface, info, sizeof(storage), nullptr, nullptr))
            continue;
        if (!wcsstr(info->DevicePath, L"vid_046d&pid_c54d&mi_02")) continue;
        HANDLE device = CreateFileW(info->DevicePath, GENERIC_READ | GENERIC_WRITE,
            FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
        if (device == INVALID_HANDLE_VALUE) continue;
        PHIDP_PREPARSED_DATA prep;
        HIDP_CAPS caps{};
        if (HidD_GetPreparsedData(device, &prep)) {
            HidP_GetCaps(prep, &caps);
            HidD_FreePreparsedData(prep);
        }
        BYTE response[20]{};
        if (caps.InputReportByteLength == 20 && caps.OutputReportByteLength == 20 &&
            query(device, 0, 0, response) && response[4] &&
            query(device, response[4], 0x10, response) && response[4] <= 100)
            result = {response[4], response[6]};
        CloseHandle(device);
        if (result.percent >= 0) break;
    }
    SetupDiDestroyDeviceInfoList(list);
    return result;
}
