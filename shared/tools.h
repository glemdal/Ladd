#pragma once
#include <windows.h>
#include <cwchar>

namespace ladd {
struct Tool {
    const wchar_t* file;
    const wchar_t* title;
    const wchar_t* windowClass;
};
inline constexpr Tool settings{L"LaddSettings.exe",L"Ladd Settings",L"#32770"};
inline constexpr Tool meter{L"LaddMeter.exe",L"Ladd Meter",L"LaddMeter"};

// Only look beside the running EXE. The working directory and PATH are irrelevant.
inline bool locate(const Tool& tool,wchar_t (&path)[MAX_PATH]){
    DWORD n=GetModuleFileNameW(nullptr,path,MAX_PATH);
    auto slash=n && n<MAX_PATH ? wcsrchr(path,L'\\') : nullptr;
    if(!slash || wcscpy_s(slash+1,MAX_PATH-(slash+1-path),tool.file))return false;
    auto flags=GetFileAttributesW(path);
    return flags!=INVALID_FILE_ATTRIBUTES && !(flags&FILE_ATTRIBUTE_DIRECTORY);
}

inline bool available(const Tool& tool){
    wchar_t path[MAX_PATH]{};
    return locate(tool,path);
}

inline bool launch(const Tool& tool){
    wchar_t path[MAX_PATH]{};
    if(!locate(tool,path))return false;
    HWND window=FindWindowW(tool.windowClass,tool.title);
    if(window){
        DWORD pid=0;
        GetWindowThreadProcessId(window,&pid);
        auto process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
        if(process){
            wchar_t image[MAX_PATH]{};
            DWORD size=MAX_PATH;
            bool same=QueryFullProcessImageNameW(process,0,image,&size) && !_wcsicmp(image,path);
            CloseHandle(process);
            if(same){
                if(IsIconic(window))ShowWindowAsync(window,SW_RESTORE);
                SetForegroundWindow(window);
                return true;
            }
        }
    }
    STARTUPINFOW startup{};
    startup.cb=sizeof(startup);
    PROCESS_INFORMATION process{};
    if(!CreateProcessW(path,nullptr,nullptr,nullptr,FALSE,0,nullptr,nullptr,&startup,&process))
        return false;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
}
}
