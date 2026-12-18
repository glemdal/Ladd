#define _WIN32_WINNT 0x0A00
#define NOMINMAX
#include "profile.h"
#include <commdlg.h>
#include <dwmapi.h>

static Snapshot base;
static wchar_t folder[MAX_PATH]{};
static HBRUSH bg,field;
static HFONT heading;
static bool light;
static COLORREF surface,ink,muted,control;

static bool loadFile(const wchar_t* path,Sector& s){
    FILE* fp=_wfopen(path,L"rb");
    if(!fp)return false;
    bool ok=fread(s.data(),1,s.size(),fp)==s.size() && fgetc(fp)==EOF && !ferror(fp) && editable(s);
    fclose(fp);
    return ok;
}
static bool backup(const Snapshot& s){
    if(!folder[0])return false;
    if(!CreateDirectoryW(folder,nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)return false;
    SYSTEMTIME t; GetLocalTime(&t);
    wchar_t file[MAX_PATH];
    if(swprintf(file,MAX_PATH,L"%ls\\profile-%d-%04d%02d%02d-%02d%02d%02d-%03d.bin",
        folder,s.id,t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds)<0)return false;
    HANDLE h=CreateFileW(file,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    DWORD count=0;
    bool ok=WriteFile(h,s.bytes.data(),255,&count,nullptr)&&count==255&&FlushFileBuffers(h);
    CloseHandle(h);
    Sector copy;
    return ok && loadFile(file,copy) && copy==s.bytes;
}
static void status(HWND w,const wchar_t* text){
    SetDlgItemTextW(w,108,text);
}
static void showValues(HWND w,const Sector& b){
    SetDlgItemInt(w,104,dpi(b),FALSE);
    SendDlgItemMessageW(w,105,CB_SETCURSEL,b[0],0);
    SendDlgItemMessageW(w,106,CB_SETCURSEL,b[1],0);
    SendDlgItemMessageW(w,107,CB_SETCURSEL,b[8+5*b[2]]-1,0);
}
static void reload(HWND w){
    EnableWindow(GetDlgItem(w,111),FALSE);
    EnableWindow(GetDlgItem(w,109),FALSE);
    base={};
    SetDlgItemTextW(w,102,L"");
    SetDlgItemTextW(w,103,L"");
    SetDlgItemTextW(w,104,L"");
    for(int id=105;id<=107;id++)SendDlgItemMessageW(w,id,CB_SETCURSEL,-1,0);
    status(w,L"Reading mouse...");
    UpdateWindow(w);
    if(!discover(base)){
        status(w,L"Wake one Superlight 2 in onboard mode, then click Reload.");
        return;
    }
    wchar_t text[120];
    swprintf(text,120,L"Profile %d   /   Step %d",base.id,base.bytes[2]+1);
    SetDlgItemTextW(w,102,text);
    swprintf(text,120,L"%ls    %d / %d DPI    HID++ %d Hz",wcsstr(base.path,L"pid_c09b")?L"USB":L"Wireless",
        base.liveX,base.liveY,base.hz);
    SetDlgItemTextW(w,103,text);
    showValues(w,base.bytes);
    if(dpi(base.bytes)!=dpi(base.bytes,1) || base.bytes[8+5*base.bytes[2]]<1 ||
       base.bytes[8+5*base.bytes[2]]>3){
        status(w,L"Custom axis or stage settings. Read only.");
        return;
    }
    int rate=storedRate(base.bytes,base.path);
    if(rate!=base.hz){
        swprintf(text,120,L"Profile %d Hz, HID++ %d Hz. Try Ladd Meter to check motion reports.",rate,base.hz);
        status(w,text);
    }else status(w,L"Editing the default DPI step. Save creates a local backup first.");
    EnableWindow(GetDlgItem(w,111),TRUE);
    EnableWindow(GetDlgItem(w,109),TRUE);
}
static void restore(HWND w){
    wchar_t file[MAX_PATH]{};
    OPENFILENAMEW dialog{};
    dialog.lStructSize=sizeof(dialog); dialog.hwndOwner=w;
    dialog.lpstrFile=file; dialog.nMaxFile=MAX_PATH;
    dialog.lpstrInitialDir=folder;
    dialog.lpstrFilter=L"Ladd profile (*.bin)\0*.bin\0";
    dialog.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR;
    if(!GetOpenFileNameW(&dialog))return;
    Sector other{};
    if(!loadFile(file,other)||other[2]!=base.bytes[2]){
        status(w,L"Choose a valid backup with the same default step."); return;
    }
    showValues(w,other);
    status(w,L"Backup values loaded. Review the four fields and click Save to apply.");
}
static void save(HWND w){
    Sector next=base.bytes;
    auto selection=[&](int id){return int(SendDlgItemMessageW(w,id,CB_GETCURSEL,0,0));};
    wchar_t input[7]{};
    int len=GetDlgItemTextW(w,104,input,7);
    int d=0;
    if(len>=3 && len<=5 && wcsspn(input,L"0123456789")==size_t(len))
        d=GetDlgItemInt(w,104,nullptr,FALSE);
    if(!edit(next,d,selection(105),selection(106),1+selection(107))){
        status(w,L"Use 100 to 32000 DPI in steps of 50 and select all three options.");return;
    }
    if(next==base.bytes){status(w,L"Already saved. Nothing changed.");return;}
    wchar_t prompt[400];
    swprintf(prompt,400,L"Write onboard profile %d, default step %d?\n\n%d DPI on both axes\nWireless %d Hz  /  USB %d Hz\nLift-off distance: %ls\n\nKeep the mouse connected until verification finishes. An interrupted write can damage the profile.",
        base.id,next[2]+1,d,125<<next[0],125<<next[1],selection(107)==0?L"Low":selection(107)==1?L"Medium":L"High");
    if(MessageBoxW(w,prompt,L"Ladd Settings",MB_OKCANCEL|MB_DEFBUTTON2|MB_ICONWARNING)!=IDOK)return;
    const wchar_t* result=L"Mouse unavailable. Wake it and reload.";
    bool attempted=false;
    visitInterfaces([&](HANDLE h,const wchar_t* path){
        if(attempted || wcscmp(path,base.path))return;
        Mouse m{h};
        status(w,L"Checking and saving... Keep the mouse connected.");
        UpdateWindow(w);
        auto state=writeProfile(m,base,next,backup,capture);
        switch(state){
        case SaveResult::Changed: result=L"Can't confirm the original profile. Reload and try again.";return;
        case SaveResult::LowBattery: result=L"Charge to at least 20% and reload before saving.";return;
        case SaveResult::BackupFailed: result=L"Backup failed. Nothing written. Check folder permissions.";return;
        case SaveResult::Unverified: result=L"Write not verified. Check the mouse and backup before retrying.";break;
        case SaveResult::RateMismatch: result=L"Saved. HID++ reports another rate. Check with Ladd Meter.";break;
        case SaveResult::Stored: result=L"Profile saved. Reload or reconnect to check live values.";break;
        case SaveResult::Live: result=L"Saved. Profile and device readings match.";break;
        }
        attempted=true;
    });
    if(attempted){
        EnableWindow(GetDlgItem(w,111),FALSE);
        EnableWindow(GetDlgItem(w,109),FALSE);
        SetDlgItemTextW(w,103,L"Reload to check live values");
    }
    status(w,result);
}

// Launch only the sibling executable. Never search PATH or the working directory.
static HANDLE meterProcess=nullptr;
static void openMeter(HWND w){
    if(meterProcess && WaitForSingleObject(meterProcess,0)==WAIT_OBJECT_0){
        CloseHandle(meterProcess);
        meterProcess=nullptr;
    }
    if(HWND running=FindWindowW(L"LaddMeter",L"Ladd Meter")){
        if(IsIconic(running))ShowWindowAsync(running,SW_RESTORE);
        SetForegroundWindow(running);
        return;
    }
    if(meterProcess)return;
    wchar_t path[MAX_PATH]{};
    DWORD n=GetModuleFileNameW(nullptr,path,MAX_PATH);
    auto slash=n && n<MAX_PATH ? wcsrchr(path,L'\\') : nullptr;
    if(!slash || wcscpy_s(slash+1,MAX_PATH-(slash+1-path),L"LaddMeter.exe")){
        status(w,L"Can't locate Ladd Meter. Try a shorter folder path.");
        return;
    }
    STARTUPINFOW startup{};
    startup.cb=sizeof(startup);
    PROCESS_INFORMATION process{};
    if(!CreateProcessW(path,nullptr,nullptr,nullptr,FALSE,0,nullptr,nullptr,&startup,&process)){
        status(w,L"Couldn't start Ladd Meter. Keep LaddMeter.exe beside LaddSettings.exe.");
        return;
    }
    CloseHandle(process.hThread);
    meterProcess=process.hProcess;
}

static INT_PTR CALLBACK dialogProc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_INITDIALOG:{
        DWORD pref=0,size=sizeof(pref);
        RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
            L"SystemUsesLightTheme",RRF_RT_REG_DWORD,nullptr,&pref,&size);
        light=pref!=0;
        BOOL dark=!light;
        DwmSetWindowAttribute(w,20,&dark,sizeof(dark));
        surface=light?RGB(250,250,251):RGB(32,34,38);
        ink=light?RGB(22,25,30):RGB(248,249,250);
        muted=light?RGB(89,96,105):RGB(173,180,190);
        control=light?RGB(231,233,236):RGB(53,56,62);
        bg=CreateSolidBrush(surface);
        field=CreateSolidBrush(control);
        heading=CreateFontW(-MulDiv(20,GetDpiForWindow(w),96),0,0,0,600,0,0,0,1,0,0,5,0,L"Segoe UI");
        SendDlgItemMessageW(w,101,WM_SETFONT,(WPARAM)heading,TRUE);
        SendDlgItemMessageW(w,104,EM_SETLIMITTEXT,16,0);
        for(int i=0;i<7;i++){
            wchar_t rate[24];
            swprintf(rate,24,L"%d Hz",125<<i);
            SendDlgItemMessageW(w,105,CB_ADDSTRING,0,(LPARAM)rate);
            if(i<4)SendDlgItemMessageW(w,106,CB_ADDSTRING,0,(LPARAM)rate);
        }
        for(auto text:{L"Low",L"Medium",L"High"})
            SendDlgItemMessageW(w,107,CB_ADDSTRING,0,(LPARAM)text);
        PostMessageW(w,WM_COMMAND,110,0);
        return TRUE;
    }
    case WM_CTLCOLORDLG:return (INT_PTR)bg;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORLISTBOX:
    case WM_CTLCOLOREDIT:{
        HDC dc=(HDC)wp;
        int id=GetDlgCtrlID((HWND)lp);
        bool editField=msg!=WM_CTLCOLORSTATIC;
        SetBkColor(dc,editField?control:surface);
        SetTextColor(dc,id==102||id==103||id==108?muted:ink);
        return (INT_PTR)(editField?field:bg);
    }
    case WM_MEASUREITEM:{
        auto item=(MEASUREITEMSTRUCT*)lp;
        if(item->CtlType!=ODT_COMBOBOX)return FALSE;
        item->itemHeight=MulDiv(22,GetDpiForWindow(w),96);
        return TRUE;
    }
    case WM_DRAWITEM:{
        auto d=(DRAWITEMSTRUCT*)lp;
        if(d->CtlType==ODT_COMBOBOX){
            auto dc=d->hDC;
            RECT rect=d->rcItem;
            bool selected=(d->itemState&ODS_SELECTED) && !(d->itemState&ODS_COMBOBOXEDIT);
            FillRect(dc,&rect,selected?GetSysColorBrush(COLOR_HIGHLIGHT):field);
            if(d->itemID!=UINT(-1)){
                wchar_t label[32]{};
                SendMessageW(d->hwndItem,CB_GETLBTEXT,d->itemID,(LPARAM)label);
                SetTextColor(dc,selected?GetSysColor(COLOR_HIGHLIGHTTEXT):ink);
                SetBkMode(dc,TRANSPARENT);
                DrawTextW(dc,label,-1,&rect,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
            }
            if(d->itemState&ODS_FOCUS)DrawFocusRect(dc,&rect);
            return TRUE;
        }
        if(d->CtlType!=ODT_BUTTON)return FALSE;
        auto dc=d->hDC;
        RECT rect=d->rcItem;
        bool primary=d->CtlID==111 && !(d->itemState&ODS_DISABLED);
        auto brush=CreateSolidBrush(primary?ink:control);
        auto region=CreateRoundRectRgn(0,0,rect.right+1,rect.bottom+1,12,12);
        FillRect(dc,&rect,bg); FillRgn(dc,region,brush);
        DeleteObject(region);DeleteObject(brush);
        SetBkMode(dc,TRANSPARENT);
        SetTextColor(dc,d->itemState&ODS_DISABLED?muted:primary?surface:ink);
        wchar_t label[32];GetWindowTextW(d->hwndItem,label,32);
        if(d->itemState&ODS_SELECTED)OffsetRect(&rect,0,1);
        DrawTextW(dc,label,-1,&rect,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        if(d->itemState&ODS_FOCUS){InflateRect(&rect,-4,-4);DrawFocusRect(dc,&rect);}
        return TRUE;
    }
    case WM_COMMAND:
        switch(LOWORD(wp)){
        case IDCANCEL:EndDialog(w,0);return TRUE;
        case 112:openMeter(w);return TRUE;
        case 109:restore(w);return TRUE;
        case 110:reload(w);return TRUE;
        case 111:if(IsWindowEnabled(GetDlgItem(w,111)))save(w);return TRUE;
        }
    }
    return FALSE;
}

int WINAPI WinMain(HINSTANCE instance,HINSTANCE,LPSTR,int){
    auto mutex=CreateMutexW(nullptr,FALSE,L"Local\\LaddSettings");
    if(!mutex||GetLastError()==ERROR_ALREADY_EXISTS)return 0;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    wchar_t path[MAX_PATH]{};
    DWORD n=GetModuleFileNameW(nullptr,path,MAX_PATH);
    if(n && n<MAX_PATH-48){
        auto slash=wcsrchr(path,L'\\');
        if(slash){*slash=0;swprintf(folder,MAX_PATH,L"%ls\\backups",path);}
    }
    auto rc=DialogBoxW(instance,MAKEINTRESOURCEW(100),nullptr,dialogProc);
    if(meterProcess)CloseHandle(meterProcess);
    DeleteObject(bg);DeleteObject(field);DeleteObject(heading);CloseHandle(mutex);
    return rc==-1;
}
