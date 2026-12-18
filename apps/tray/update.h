#pragma once
#include <windows.h>
#include "update_script.h"

namespace update {
inline HANDLE worker, ready;
inline bool start(HWND dialog){
    wchar_t system[MAX_PATH]{}, eventName[64]{};
    auto n=GetSystemDirectoryW(system,MAX_PATH);
    if(!n || n>=MAX_PATH || wcscat_s(system,MAX_PATH,L"\\WindowsPowerShell\\v1.0\\powershell.exe"))return false;
    auto id=GetCurrentProcessId();
    swprintf(eventName,64,L"Local\\LaddUpdate%lu",id);
    ready=CreateEventW(nullptr,TRUE,FALSE,eventName);
    if(!ready)return false;
    wchar_t cmd[sizeof(script)/sizeof(wchar_t)+512];
    swprintf(cmd,sizeof(cmd)/sizeof(wchar_t),
        L"powershell.exe -NoLogo -NoProfile -NonInteractive -Command \"$trayId=%lu;\n%ls\"",id,script);
    STARTUPINFOW si{};
    si.cb=sizeof(si);
    PROCESS_INFORMATION pi{};
    if(!CreateProcessW(system,cmd,nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi)){
        CloseHandle(ready);
        return false;
    }
    CloseHandle(pi.hThread);
    worker=pi.hProcess;
    EnableWindow(GetDlgItem(dialog,204),FALSE);
    SetDlgItemTextW(dialog,204,L"Checking...");
    SetTimer(dialog,10,250,nullptr);
    return true;
}

inline void poll(HWND dialog){
    if(!worker)return;
    const bool install=WaitForSingleObject(ready,0)==WAIT_OBJECT_0;
    if(!install && WaitForSingleObject(worker,0)!=WAIT_OBJECT_0)return;
    KillTimer(dialog,10);
    DWORD code=1;
    GetExitCodeProcess(worker,&code);
    CloseHandle(worker);
    CloseHandle(ready);
    worker=nullptr;
    if(install){
        EndDialog(dialog,1);
        return;
    }
    SetDlgItemTextW(dialog,204,L"Check for updates");
    EnableWindow(GetDlgItem(dialog,204),TRUE);
    if(code==2)return;
    MessageBoxW(dialog,code==0 ? L"You're up to date :)" :
        code==3 ? L"Couldn't install the update. Close Settings and Meter and check folder permissions." :
                  L"Couldn't check GitHub. Check your connection and try again.",
        L"Ladd",code==0 ? MB_OK : MB_ICONWARNING);
}
}
