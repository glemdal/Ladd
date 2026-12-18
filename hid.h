#pragma once
#include <windows.h>
#include <setupapi.h>
#include <hidsdi.h>

#include <cstdio>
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

// HID++ long report. Shared by the tray and the settings reader.
static bool query(HANDLE device, BYTE slot, BYTE feature, BYTE function, BYTE *reply,
                  BYTE a=0, BYTE b=0, BYTE client=0x0B) {
    BYTE request[20] = {0x11, slot, feature, BYTE(function | client), a, b};
    if (!transfer(device, request, true, 300)) return false;
    DWORD start = GetTickCount();
    for (;;) {
        DWORD elapsed = GetTickCount() - start;
        if (elapsed >= 600 || !transfer(device, reply, false, 600 - elapsed))
            return false;
        if (reply[1]==slot && reply[2]==0xff && reply[3]==feature && reply[4]==request[3])
            return false;
        if (!memcmp(reply, request, 4)) return true;
    }
}

template<class Visitor>
static void visitInterfaces(Visitor visit) {
    GUID hid;
    HidD_GetHidGuid(&hid);
    auto list = SetupDiGetClassDevsW(&hid, nullptr, nullptr, DIGCF_DEVICEINTERFACE | DIGCF_PRESENT);
    if (list == INVALID_HANDLE_VALUE) return;
    SP_DEVICE_INTERFACE_DATA iface{};
    iface.cbSize = sizeof(iface);

    for (DWORD i = 0; SetupDiEnumDeviceInterfaces(list, nullptr, &hid, i, &iface); ++i) {
        alignas(SP_DEVICE_INTERFACE_DETAIL_DATA_W) BYTE storage[2048]{};
        auto info = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(storage);
        info->cbSize = sizeof(*info);
        if (!SetupDiGetDeviceInterfaceDetailW(list, &iface, info, sizeof(storage), nullptr, nullptr))
            continue;
        if (!wcsstr(info->DevicePath, L"vid_046d&pid_")) continue;
        HANDLE device = CreateFileW(info->DevicePath, GENERIC_READ | GENERIC_WRITE,
            FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
        if (device == INVALID_HANDLE_VALUE) continue;
        PHIDP_PREPARSED_DATA prep;
        HIDP_CAPS caps{};
        if (HidD_GetPreparsedData(device, &prep)) {
            HidP_GetCaps(prep, &caps);
            HidD_FreePreparsedData(prep);
        }
        if (caps.InputReportByteLength==20 && caps.OutputReportByteLength==20 &&
            caps.UsagePage==0xff00 && caps.Usage==2 && wcslen(info->DevicePath)<512) {
            visit(device,info->DevicePath);
        }
        CloseHandle(device);
    }
    SetupDiDestroyDeviceInfoList(list);
}
