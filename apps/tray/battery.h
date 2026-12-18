#pragma once
#include "hid.h"

struct Battery {
    wchar_t path[512]{}, name[80]{};
    int slot = 0, last = -1;
    SYSTEMTIME time{};
    int percent = -1;
    int status = -1;
    bool warned = false;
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

// Both wired Superlights echo every slot. Receivers can have distinct devices.
static int batterySlots(const wchar_t* path) {
    return (wcsstr(path,L"vid_046d&pid_c094") || wcsstr(path,L"vid_046d&pid_c09b")) ? 1 : 6;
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
    if (!wcscmp(row.name,L"PRO X Wireless"))
        wcscpy_s(row.name,80,L"Superlight");
    else if ((!wcscmp(row.name,L"PRO X 2") && (wcsstr(row.path,L"pid_c09b") || wcsstr(row.path,L"pid_c54d"))) ||
        !wcscmp(row.name,L"PRO X SUPERLIGHT 2"))
        wcscpy_s(row.name,80,L"Superlight 2");
}

static Devices readDevices(const Devices& old) {
    Devices result;
    visitInterfaces([&](HANDLE device, const wchar_t* path) {
        const int slots = batterySlots(path);
        for (BYTE slot=1;slot<=slots && result.count<12;++slot) {
            Battery row;
            for (int j=0;j<old.count;++j)
                if (old.rows[j].slot==slot && !wcscmp(old.rows[j].path,path))
                    row=old.rows[j];
            row.slot=slot;
            wcscpy_s(row.path,512,path);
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
    });
    return result;
}
