#include "../apps/tray/main.cpp"
#include <cassert>

int main(int argc,char** argv){
    assert(batterySlots(L"hid#vid_046d&pid_c094&mi_01")==1);
    assert(batterySlots(L"hid#vid_046d&pid_c09b&mi_01")==1);
    assert(batterySlots(L"hid#vid_046d&pid_c54d&mi_01")==6);
    assert(batterySlots(L"hid#vid_046d&pid_c52b&mi_01")==6);
    assert(argc==2);
    int mask=argv[1][0]-'0';
    HMENU menu=trayMenu();
    assert(menu);
    assert(GetMenuItemCount(menu)==8+(mask?1:0)+(mask&1)+((mask>>1)&1));
    for(int cmd=1;cmd<=7;cmd++){
        bool expected=cmd<=3 || cmd>=6 || (cmd==4 ? mask&1 : mask&2);
        assert((GetMenuState(menu,cmd,MF_BYCOMMAND)!=UINT(-1))==expected);
    }
    assert(!(GetMenuState(menu,6,MF_BYCOMMAND)&MF_CHECKED));
    DestroyMenu(menu);
    alertsEnabled=true;
    menu=trayMenu();
    assert(GetMenuState(menu,6,MF_BYCOMMAND)&MF_CHECKED);
    DestroyMenu(menu);
    HWND about=CreateDialogW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(200),nullptr,aboutProc);
    assert(about && GetDlgItem(about,202) && GetDlgItem(about,204) && GetDlgItem(about,IDOK));
    if(mask==0){
        for(int action:{0,1,2}){
            assert(update::start(about));
            HANDLE child=OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,GetProcessId(update::worker));
            assert(child);
            auto waitState=[&](LONG expected){
                for(int i=0;i<400 && update::channel->state!=expected;i++)
                    assert(WaitForSingleObject(child,25)==WAIT_TIMEOUT);
                assert(update::channel->state==expected);
            };
            waitState(1);
            update::poll(about);
            wchar_t prompt[256]{};
            GetDlgItemTextW(about,207,prompt,256);
            assert(wcsstr(prompt,L"1.4.3") && wcsstr(prompt,L"LaddMeter.exe") && !wcsstr(prompt,L"LaddSettings.exe"));
            if(action){
                SendMessageW(about,WM_COMMAND,204,0);
                waitState(2);
            }
            if(action==2)update::reset(about,2);
            else SendMessageW(about,WM_COMMAND,IDCANCEL,0);
            DWORD code=1;
            assert(!update::worker && WaitForSingleObject(child,5000)==WAIT_OBJECT_0);
            assert(GetExitCodeProcess(child,&code) && code==(action==2?0:2));
            CloseHandle(child);
        }
    }
    DestroyWindow(about);
    Devices d;
    d.count=1;
    auto& row=d.rows[0];
    wcscpy_s(row.name,80,L"Mouse");
    int calls=0;
    auto send=[&](const wchar_t* text){
        ++calls;
        if(calls==1)assert(wcsstr(text,L"Mouse") && wcsstr(text,L"15%"));
        return true;
    };
    row.status=0;
    row.percent=15;
    checkAlerts(d,false,send);
    row.percent=16;
    checkAlerts(d,true,send);
    assert(!calls);
    row.percent=15;
    checkAlerts(d,true,send);
    row.percent=-1;
    checkAlerts(d,true,send);
    row.percent=10;
    checkAlerts(d,true,send);
    assert(calls==1);
    row.percent=80;
    checkAlerts(d,true,send);
    row.percent=12;
    row.status=1;
    checkAlerts(d,true,send);
    assert(calls==1);
    row.status=0;
    checkAlerts(d,true,send);
    assert(calls==2);
    checkAlerts(d,false,send);
    checkAlerts(d,true,[](const wchar_t*){return false;});
    assert(!row.warned);
    d.count=12;
    for(auto& entry:d.rows){entry.status=0;entry.percent=0;}
    checkAlerts(d,true,send);
    assert(calls==3);
    for(auto& entry:d.rows)assert(entry.warned);
    return 0;
}
