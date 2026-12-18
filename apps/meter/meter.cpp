#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cstdio>
#include <cwchar>
#include <algorithm>
#include <vector>

// Count only non-zero relative motion. No hooks, clicks, coordinates or movement logs.
struct Meter {
    HANDLE mouse{};
    LONGLONG start=0,frequency=0;
    int reports[240]{}, travel[240]{};
    bool interrupted[240]{};
    int seen=0;
    int progress=0;
    wchar_t resultLine[160]{};

    bool selectMouse(){
        UINT n=0;
        if(GetRawInputDeviceList(nullptr,&n,sizeof(RAWINPUTDEVICELIST))!=0 || !n)return false;
        std::vector<RAWINPUTDEVICELIST> list(n);
        UINT count=GetRawInputDeviceList(list.data(),&n,sizeof(RAWINPUTDEVICELIST));
        if(count==UINT(-1))return false;
        for(UINT i=0;i<count;i++){
            if(list[i].dwType!=RIM_TYPEMOUSE)continue;
            wchar_t name[1024]{};
            UINT size=1024;
            if(GetRawInputDeviceInfoW(list[i].hDevice,RIDI_DEVICENAME,name,&size)==UINT(-1))continue;
            CharUpperBuffW(name,lstrlenW(name));
            if(!wcsstr(name,L"VID_046D&PID_C54D")&&!wcsstr(name,L"VID_046D&PID_C09B"))continue;
            if(mouse)return false;
            mouse=list[i].hDevice;
        }
        return mouse!=nullptr;
    }
    int bin() const {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        return int((now.QuadPart-start)*4/frequency);
    }
    void input(HRAWINPUT handle){
        ++seen;
        RAWINPUT raw{};
        UINT size=sizeof(raw);
        if(GetRawInputData(handle,RID_INPUT,&raw,&size,sizeof(RAWINPUTHEADER))==UINT(-1) ||
           raw.header.dwType!=RIM_TYPEMOUSE || raw.header.hDevice!=mouse)return;
        auto& m=raw.data.mouse;
        if((m.usFlags&MOUSE_MOVE_ABSOLUTE)||(!m.lLastX&&!m.lLastY))return;
        int i=bin();
        if(i<0||i>=240)return;
        ++reports[i];
        travel[i]+=int(std::min(10000LL,llabs(m.lLastX)+llabs(m.lLastY)));
    }
    // Require four continuous seconds of fast movement. Ignore partial bins.
    bool complete(int end) const {
        if(end<16 || end>240)return false;
        for(int i=end-16;i<end;i++)
            if(interrupted[i] || reports[i]<20 || travel[i]<600)return false;
        return true;
    }
    int result(int end) {
        int total=0,dist=0,low=INT_MAX,high=0;
        for(int i=end-16;i<end;i++){
            total+=reports[i];dist+=travel[i];
            low=std::min(low,reports[i]*4);high=std::max(high,reports[i]*4);
        }
        printf("%d motion reports in 4 s | %.1f Hz average | %d-%d Hz per quarter second | %.0f counts/s\n",
               total,total/4.0,low,high,dist/4.0);
        swprintf(resultLine,160,L"%.2f Hz    /    %d reports in 4 s",total/4.0,total);
        return total;
    }
};

static LRESULT CALLBACK receive(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    auto state=reinterpret_cast<Meter*>(GetWindowLongPtrW(w,GWLP_USERDATA));
    if(msg==WM_CLOSE || (msg==WM_KEYDOWN && wp==VK_ESCAPE)){DestroyWindow(w);return 0;}
    if(msg==WM_PAINT && state){
        PAINTSTRUCT ps;
        auto dc=BeginPaint(w,&ps);
        RECT r;GetClientRect(w,&r);
        SetDCBrushColor(dc,RGB(32,34,38));
        FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
        SetBkMode(dc,TRANSPARENT);
        bool active=GetForegroundWindow()==w;
        auto line=[&](int y,int size,const wchar_t* text,COLORREF color){
            auto font=CreateFontW(-size,0,0,0,500,0,0,0,1,0,0,5,0,L"Segoe UI");
            auto old=SelectObject(dc,font);
            SetTextColor(dc,color);
            RECT rect{0,y,r.right,y+42};
            DrawTextW(dc,text,-1,&rect,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
            SelectObject(dc,old);DeleteObject(font);
        };
        bool done=state->resultLine[0];
        line(18,23,done?state->resultLine:active?L"Move in quick circles":L"Click here to start",RGB(248,249,250));
        line(62,15,done?L"Windows Raw Input    /    Esc to close":L"Keep this window active for 4 seconds of steady motion",RGB(188,192,201));
        RECT track{40,125,r.right-40,130};
        SetDCBrushColor(dc,RGB(70,72,76));FillRect(dc,&track,(HBRUSH)GetStockObject(DC_BRUSH));
        track.right=40+(track.right-40)*state->progress/16;
        SetDCBrushColor(dc,RGB(240,240,240));FillRect(dc,&track,(HBRUSH)GetStockObject(DC_BRUSH));
        EndPaint(w,&ps);return 0;
    }
    if(msg==WM_ACTIVATE){
        if(state && LOWORD(wp)==WA_INACTIVE && state->frequency){
            int i=state->bin();
            if(i>=0 && i<240)state->interrupted[i]=true;
        }
        InvalidateRect(w,nullptr,FALSE);
    }
    if(msg==WM_INPUT){
        auto m=reinterpret_cast<Meter*>(GetWindowLongPtrW(w,GWLP_USERDATA));
        if(m)m->input(reinterpret_cast<HRAWINPUT>(lp));
    }
    return DefWindowProcW(w,msg,wp,lp);
}

static int measure(){
    Meter m;
    if(!m.selectMouse()){
        MessageBoxW(nullptr,L"Connect one Superlight 2 by USB or LIGHTSPEED. Keep only one connection plugged in.",L"Ladd Meter",MB_OK);
        return 0;
    }
    WNDCLASSW cls{};
    cls.hInstance=GetModuleHandleW(nullptr);
    cls.hIcon=LoadIconW(cls.hInstance,MAKEINTRESOURCEW(1));
    cls.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));
    cls.lpfnWndProc=receive;
    cls.lpszClassName=L"LaddMeter";
    if(!RegisterClassW(&cls)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return 0;
    auto w=CreateWindowW(cls.lpszClassName,L"Ladd Meter",WS_CAPTION|WS_SYSMENU,(GetSystemMetrics(SM_CXSCREEN)-500)/2,(GetSystemMetrics(SM_CYSCREEN)-200)/2,500,200,nullptr,nullptr,cls.hInstance,nullptr);
    if(!w)return 0;
    SetWindowLongPtrW(w,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(&m));
    RAWINPUTDEVICE rid{1,2,0,w};
    if(!RegisterRawInputDevices(&rid,1,sizeof(rid))){DestroyWindow(w);return 0;}
    LARGE_INTEGER f,t;
    QueryPerformanceFrequency(&f);QueryPerformanceCounter(&t);
    m.frequency=f.QuadPart;m.start=t.QuadPart;
    ShowWindow(w,SW_SHOWNORMAL);
    SetForegroundWindow(w);
    puts("Ready! Draw quick circles for 6 seconds. No clicks needed.");
    fflush(stdout);
    int total=0,streak=0;
    for(int i=0;i<240;){
        MsgWaitForMultipleObjects(0,nullptr,FALSE,25,QS_ALLINPUT);
        MSG msg;
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE))DispatchMessageW(&msg);
        if(!IsWindow(w))break;
        int end=std::min(m.bin(),240);
        while(i<end){
            streak=GetForegroundWindow()==w && !m.interrupted[i] && m.travel[i]>=600&&m.reports[i]>=20?streak+1:0;
            ++i;
            if(streak){printf("\rSteady movement: %d / 16   ",streak);fflush(stdout);}
            if(streak!=m.progress){m.progress=streak;InvalidateRect(w,nullptr,FALSE);}
            if(streak>=16 && m.complete(i)){puts("");total=m.result(i);break;}
        }
        if(total)break;
    }
    rid.dwFlags=RIDEV_REMOVE;rid.hwndTarget=nullptr;
    RegisterRawInputDevices(&rid,1,sizeof(rid));
    if(IsWindow(w)){
        if(!total)wcscpy_s(m.resultLine,160,L"No steady sample. Try again.");
        InvalidateRect(w,nullptr,FALSE);
        DWORD until=GetTickCount();
        while(IsWindow(w) && GetTickCount()-until<15000){
            MSG msg;while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE))DispatchMessageW(&msg);
            Sleep(15);
        }
        DestroyWindow(w);
    }
    if(!total){
        int sum=0,peak=0,travel=0;
        for(int i=0;i<240;i++){sum+=m.reports[i];peak=std::max(peak,m.reports[i]);travel=std::max(travel,m.travel[i]);}
        printf("\nNo steady sample. Received %d raw events, %d matching movements. Peak %d reports, %d counts per 250 ms.\n",m.seen,sum,peak,travel);
    }
    return total;
}
#ifndef LADD_EMBED_METER
int WINAPI WinMain(HINSTANCE,HINSTANCE,LPSTR,int){
    auto mutex=CreateMutexW(nullptr,FALSE,L"Local\\LaddMeter.SingleInstance");
    if(!mutex || GetLastError()==ERROR_ALREADY_EXISTS)return 0;
    SetProcessDPIAware();
    return measure()?0:1;
}
#endif
