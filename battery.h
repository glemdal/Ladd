#pragma once
#include <windows.h>
#include <setupapi.h>
#include <hidsdi.h>

#include <cstdio>
struct Battery {
    wchar_t path[512]{}, name[80]{};
    int slot = 0, last = -1;
    SYSTEMTIME time{};
    int percent = -1;
    int status = -1;
};

struct Devices {
    Battery rows[12]{};
    int count = 0;
    int lowest() const {
        int n = -1;
        for (int i=0;i<count;++i) {
            int p = rows[i].percent;
            if (p >= 0 && (n < 0 || p < n)) n = p;
        }
        return n;
    }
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

// HID++ long report. Only discovery, device name and battery reads.
static bool query(HANDLE device, BYTE slot, BYTE feature, BYTE function, BYTE *reply,
                  BYTE a=0, BYTE b=0) {
    BYTE request[20] = {0x11, slot, feature, BYTE(function | 0x0B), a, b};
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

// The wired Superlight 2 echoes every slot number. It is one endpoint.
static bool wiredSuperlight(const wchar_t* path) {
    return wcsstr(path,L"vid_046d&pid_c09b") != nullptr;
}

static void readName(HANDLE device, BYTE slot, Battery& row) {
    BYTE r[20]{};
    if (!query(device,slot,0,0,r,0,5) || !r[4]) return;
    BYTE feature = r[4];
    if (!query(device,slot,feature,0,r)) return;
    int length = r[4];
    if (!length || length > 79) return;
    char name[80]{};
    for (int pos=0; pos<length; pos+=16) {
        if (!query(device,slot,feature,0x10,r,BYTE(pos))) return;
        memcpy(name+pos,r+4,length-pos<16 ? length-pos : 16);
    }
    MultiByteToWideChar(CP_UTF8,0,name,-1,row.name,80);
    if ((!wcscmp(row.name,L"PRO X 2") && (wiredSuperlight(row.path) || wcsstr(row.path,L"pid_c54d"))) ||
        !wcscmp(row.name,L"PRO X SUPERLIGHT 2"))
        wcscpy_s(row.name,80,L"Superlight 2");
}

static Devices readDevices(const Devices& old) {
    GUID hid;
    HidD_GetHidGuid(&hid);
    auto list = SetupDiGetClassDevsW(&hid, nullptr, nullptr, DIGCF_DEVICEINTERFACE | DIGCF_PRESENT);
    if (list == INVALID_HANDLE_VALUE) return {};
    SP_DEVICE_INTERFACE_DATA iface{};
    iface.cbSize = sizeof(iface);
    Devices result;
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
            const int slots = wiredSuperlight(info->DevicePath) ? 1 : 6;
            for (BYTE slot=1;slot<=slots && result.count<12;++slot) {
                Battery row;
                for (int j=0;j<old.count;++j)
                    if (old.rows[j].slot==slot && !wcscmp(old.rows[j].path,info->DevicePath))
                        row=old.rows[j];
                row.slot=slot;
                wcscpy_s(row.path,512,info->DevicePath);
                row.percent=row.status=-1;
                BYTE r[20]{};
                const int attempts = (slot==1 || row.last>=0) ? 2 : 1;
                for (int attempt=0;attempt<attempts;++attempt) {
                    if (attempt) Sleep(100);
                    if (query(device,slot,0,0,r,0x10,4) && r[4] &&
                        query(device,slot,r[4],0x10,r) && r[4]<=100) break;
                    r[4]=255;
                }
                if (r[4]<=100) {
                    row.percent=row.last=r[4];
                    row.status=r[6];
                    GetLocalTime(&row.time);
                    if (!row.name[0] || old.count==0) readName(device,slot,row);
                }
                if (row.last>=0) result.rows[result.count++]=row;
            }
        }
        CloseHandle(device);
    }
    SetupDiDestroyDeviceInfoList(list);
    return result;
}
