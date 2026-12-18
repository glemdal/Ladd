#pragma once
#include <windows.h>
#ifdef LADD_TEST_UPDATE
#include "test_update_script.h"
#else
#include "update_script.h"
#endif

namespace update {
// The worker publishes the offer and readiness. Only the tray writes the decision.
// A cancelled download cannot install, even if the tray exits before cleanup.
struct Channel {
    volatile LONG state, decision;
    int major, minor, patch, files;
};
static_assert(sizeof(Channel)==24);
inline HANDLE worker,map;
inline Channel* channel;
enum Phase { Checking, Offer, Downloading };
inline Phase phase;
inline ULONGLONG deadline;

inline void reset(HWND w,LONG decision=-1){
    KillTimer(w,10);
    InterlockedExchange(&channel->decision,decision);
    UnmapViewOfFile(channel);CloseHandle(map);
    CloseHandle(worker);
    worker=nullptr;
    channel=nullptr;
    ShowWindow(GetDlgItem(w,207),SW_HIDE);
    for(int id:{203,205,206})ShowWindow(GetDlgItem(w,id),SW_SHOWNA);
    SetDlgItemTextW(w,204,L"Check for updates");
    EnableWindow(GetDlgItem(w,204),TRUE);
    SetDlgItemTextW(w,IDOK,L"Close");
}
inline bool start(HWND w){
    wchar_t system[MAX_PATH]{}, name[80]{};
    auto n=GetSystemDirectoryW(system,MAX_PATH);
    if(!n || n>=MAX_PATH || wcscat_s(system,MAX_PATH,L"\\WindowsPowerShell\\v1.0\\powershell.exe"))return false;
    auto id=GetCurrentProcessId();
    swprintf(name,80,L"Local\\LaddUpdate%lu_%llu",id,GetTickCount64());
    map=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(Channel),name);
    if(!map)return false;
    if(GetLastError()==ERROR_ALREADY_EXISTS){CloseHandle(map);return false;}
    channel=(Channel*)MapViewOfFile(map,FILE_MAP_WRITE,0,0,sizeof(Channel));
    if(!channel){CloseHandle(map);return false;}
    wchar_t cmd[sizeof(script)/sizeof(wchar_t)+512];
    swprintf(cmd,sizeof(cmd)/sizeof(wchar_t),
        L"powershell.exe -NoLogo -NoProfile -NonInteractive -Command \"$trayId=%lu;$channelName='%ls';\n%ls\"",id,name,script);
    STARTUPINFOW si{};
    si.cb=sizeof(si);
    PROCESS_INFORMATION pi{};
    if(!SetTimer(w,10,250,nullptr) ||
       !CreateProcessW(system,cmd,nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi)){
        KillTimer(w,10);
        UnmapViewOfFile(channel);CloseHandle(map);
        channel=nullptr;
        return false;
    }
    CloseHandle(pi.hThread);
    worker=pi.hProcess;
    phase=Checking;
    deadline=GetTickCount64()+30000;
    SetDlgItemTextW(w,IDOK,L"Cancel");
    SendMessageW(w,WM_NEXTDLGCTL,(WPARAM)GetDlgItem(w,IDOK),TRUE);
    EnableWindow(GetDlgItem(w,204),FALSE);
    SetDlgItemTextW(w,204,L"Checking...");
    return true;
}
inline void approve(HWND w){
    if(phase!=Offer)return;
    phase=Downloading;
    deadline=GetTickCount64()+180000;
    SendMessageW(w,WM_NEXTDLGCTL,(WPARAM)GetDlgItem(w,IDOK),TRUE);
    EnableWindow(GetDlgItem(w,204),FALSE);
    SetDlgItemTextW(w,204,L"Downloading...");
    InterlockedExchange(&channel->decision,1);
}
inline void poll(HWND w){
    if(!worker)return;
    if(WaitForSingleObject(worker,0)==WAIT_OBJECT_0){
        DWORD code=1;
        GetExitCodeProcess(worker,&code);
        reset(w);
        if(code!=2)MessageBoxW(w,code==0 ? L"You're up to date :)" :
            code==3 ? L"Couldn't install the update. Close Settings and Meter and check folder permissions." :
                      L"Couldn't check GitHub. Check your connection and try again.",
            L"Ladd",code==0 ? MB_OK : MB_ICONWARNING);
        return;
    }
    if(phase!=Offer && GetTickCount64()>=deadline){
        reset(w);
        MessageBoxW(w,L"Update timed out. No files replaced. Please try again.",L"Ladd",MB_ICONWARNING);
        return;
    }
    LONG state=InterlockedCompareExchange(&channel->state,0,0);
    if(phase==Checking && state==1){
        phase=Offer;
        wchar_t text[256];
        swprintf(text,256,L"Install v%d.%d.%d from GitHub?\nLadd.exe%ls%ls\nClose Settings and Meter first.",
            channel->major,channel->minor,channel->patch,
            channel->files&1?L", LaddSettings.exe":L"",channel->files&2?L", LaddMeter.exe":L"");
        for(int id:{203,205,206})ShowWindow(GetDlgItem(w,id),SW_HIDE);
        SetDlgItemTextW(w,207,text);
        ShowWindow(GetDlgItem(w,207),SW_SHOWNA);
        SetDlgItemTextW(w,204,L"Install and restart");
        EnableWindow(GetDlgItem(w,204),TRUE);
    }else if(phase==Downloading && state==2){
        reset(w,2);
        EndDialog(w,1);
    }
}
}
