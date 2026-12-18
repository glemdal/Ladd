#include "hid.h"

// Separate HID++ client ID from the tray. Only getter functions are used.
struct Reader {
    HANDLE device;
    BYTE slot;
    BYTE data[20]{};

    bool get(unsigned id, BYTE fn) {
        BYTE root[20]{};
        return query(device,slot,0,0,root,BYTE(id>>8),BYTE(id),0x0C) &&
               root[4] && query(device,slot,root[4],fn,data,0,0,0x0C);
    }
    int word(int offset) const { return (data[4+offset]<<8) | data[5+offset]; }
};

static bool inspect(wchar_t (&summary)[512]) {
    bool found=false;
    visitInterfaces([&](HANDLE device,const wchar_t* path){
        if (found || (!wcsstr(path,L"pid_c54d") && !wcsstr(path,L"pid_c09b"))) return;
        Reader r{device,1};
        if (!r.get(0x2202,0x10) && !r.get(0x2202,0x10)) return;
        BYTE caps=r.data[6];
        if (!r.get(0x2202,0x50)) return;
        int x=r.word(1) ? r.word(1) : r.word(3);
        int y=(caps&1) ? (r.word(5) ? r.word(5) : r.word(7)) : x;
        if (!x || !y) return;
        found=true;
        const wchar_t* levels[]={L"Unknown",L"Low",L"Medium",L"High"};
        int lod=(caps&2) && r.data[13]<=3 ? r.data[13] : 0;
        wchar_t rate[32]=L"Unavailable", profile[48]=L"Unavailable";
        if (r.get(0x8061,0x20) && r.data[4]<=6)
            swprintf(rate,32,L"%d Hz",125 << r.data[4]);
        if (r.get(0x8100,0x20)) {
            if (r.data[4]==2) wcscpy_s(profile,48,L"Software mode");
            else if (r.data[4]==1 && r.get(0x8100,0x40))
                swprintf(profile,48,L"Onboard %d",r.word(0));
        }
        swprintf(summary,512,L"Superlight 2   /   %ls\n\nDPI (X / Y)\t%d / %d\nPolling rate\t%ls\nLift-off distance\t%ls\nProfile\t\t%ls\n\nRead only. Your settings are unchanged.",
            wcsstr(path,L"pid_c09b") ? L"USB" : L"LIGHTSPEED",x,y,rate,levels[lod],profile);
    });
    return found;
}

#ifdef LADD_REPORT
int main() {
    wchar_t text[512]{};
    if (!inspect(text)) return 1;
    wprintf(L"%ls\n",text);
}
#else
int WINAPI WinMain(HINSTANCE,HINSTANCE,LPSTR,int) {
    wchar_t text[512]{};
    while (!inspect(text)) {
        if (MessageBoxW(nullptr,L"Wake your Superlight 2 or check the cable, then try again.",
                         L"Ladd Settings",MB_RETRYCANCEL)!=IDRETRY) return 1;
    }
    MessageBoxW(nullptr,text,L"Ladd Settings",MB_OK);
    return 0;
}
#endif
