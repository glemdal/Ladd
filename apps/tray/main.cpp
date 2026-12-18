#define _WIN32_WINNT 0x0A00
#define NOMINMAX
#include <algorithm>
#include "battery.h"
#include "tools.h"
#include <shellapi.h>
#include <dbt.h>
#include <cstdio>
#include "update.h"

static NOTIFYICONDATAW tray{};
static UINT restartMessage;
static bool busy, rescan;
constexpr UINT iconMessage = WM_APP + 1, reading = WM_APP + 2;

static Devices devices, pending;
static bool light, menuOpen;

static bool lightTaskbar() {
    DWORD value = 0, bytes = sizeof(value);
    RegGetValueW(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"SystemUsesLightTheme", RRF_RT_REG_DWORD, nullptr, &value, &bytes);
    return value != 0;
}

static HICON makeIcon(int percent) {
    constexpr int size = 32;
    auto dc = CreateCompatibleDC(nullptr);
    BITMAPINFO bi{};
    bi.bmiHeader = {sizeof(BITMAPINFOHEADER),size,-size,1,32,BI_RGB};
    void *pixels = nullptr;
    auto bitmap = CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&pixels,nullptr,0);
    if (!bitmap) { DeleteDC(dc); return nullptr; }
    auto oldBitmap = SelectObject(dc, bitmap);
    PatBlt(dc,0,0,size,size,BLACKNESS);
    auto font = CreateFontW(percent == 100 ? -18 : -26,0,0,0,FW_BOLD,0,0,0,
        DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Segoe UI");
    auto oldFont = SelectObject(dc, font);
    SetTextColor(dc, RGB(255,255,255));
    SetBkMode(dc, TRANSPARENT);
    wchar_t label[8] = L"?";
    if (percent >= 0) swprintf(label,8,L"%d",percent);
    RECT rect{0,0,size,size};
    DrawTextW(dc,label,-1,&rect,DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    // GDI draws grayscale coverage. Convert to premultiplied BGRA for Explorer.
    GdiFlush();
    COLORREF ink = light ? RGB(25,27,30) : RGB(250,250,250);
    if (percent >= 0 && percent <= 15) ink = light ? RGB(171,43,12) : RGB(255,154,113);
    auto data = static_cast<DWORD*>(pixels);
    for (int i=0; i<size*size; ++i) {
        DWORD a = data[i] & 255;
        data[i] = (a<<24) | ((a*GetRValue(ink)/255)<<16) |
            ((a*GetGValue(ink)/255)<<8) | (a*GetBValue(ink)/255);
    }
    SelectObject(dc,oldFont);
    SelectObject(dc,oldBitmap);
    BYTE maskBits[size*size/8]{};
    auto mask = CreateBitmap(size,size,1,1,maskBits);
    ICONINFO info{TRUE,0,0,mask,bitmap};
    auto icon = CreateIconIndirect(&info);
    DeleteObject(mask);
    DeleteObject(bitmap);
    DeleteObject(font);
    DeleteDC(dc);
    return icon;
}

static void refresh(HWND hwnd) {
    if (busy) return;
    busy = QueueUserWorkItem([](void* context) -> DWORD {
        pending = readDevices(devices);
        PostMessageW(static_cast<HWND>(context),reading,0,0);
        return 0;
    }, hwnd, WT_EXECUTEDEFAULT);
}

static void drawPanel(HDC dc, RECT client, int dpi) {
    auto px = [dpi](int n){ return MulDiv(n,dpi,96); };
    auto fg = light ? RGB(22,25,30) : RGB(248,249,250);
    auto muted = light ? RGB(89,96,105) : RGB(173,180,190);
    auto brush = GetStockObject(DC_BRUSH);
    SelectObject(dc,brush);
    SelectObject(dc,GetStockObject(NULL_PEN));
    SetDCBrushColor(dc,light ? RGB(250,250,251) : RGB(32,34,38));
    FillRect(dc,&client,(HBRUSH)brush);
    SetBkMode(dc,TRANSPARENT);
    auto label = [&](const wchar_t* text,int x,int y,int width,int size,
                     int weight,COLORREF color,UINT align=DT_LEFT) {
        auto font = CreateFontW(-px(size),0,0,0,weight,0,0,0,DEFAULT_CHARSET,
            0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        auto old = SelectObject(dc,font);
        SetTextColor(dc,color);
        RECT r{px(x),px(y),px(x+width),px(y+size+8)};
        DrawTextW(dc,text,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX|align);
        SelectObject(dc,old);
        DeleteObject(font);
    };
    if (!devices.count) label(L"No active device",16,15,192,14,400,muted);
    for (int i=0;i<devices.count;++i) {
        const auto& row = devices.rows[i];
        const int y = i*44;
        const bool offline = row.percent < 0;
        wchar_t name[100]{};
        if (row.name[0]) wcscpy_s(name,100,row.name);
        else swprintf(name,100,L"Device %d",i+1);
        for (int j=0;j<devices.count;++j) {
            if (j!=i && row.name[0] && !wcscmp(row.name,devices.rows[j].name)) {
                swprintf(name,100,L"%d. %ls",i+1,row.name);
                break;
            }
        }
        const bool charging = !offline && row.status==1;
        label(name,16,y+(offline || charging ? 6 : 15),128,14,400,offline ? muted : fg);
        if (offline) {
            wchar_t stamp[32];
            swprintf(stamp,32,L"Last seen %02d:%02d",row.time.wHour,row.time.wMinute);
            label(stamp,16,y+24,128,11,400,muted);
        }
        if (charging) label(L"Charging",16,y+24,128,11,400,muted);
        wchar_t value[16];
        swprintf(value,16,L"%d%%",row.last);
        auto ink = offline ? muted : fg;
        if (!offline && row.percent <= 15)
            ink = light ? RGB(178,55,18) : RGB(255,154,113);
        label(value,144,y+14,64,16,600,ink,DT_RIGHT);
    }

}

static POINT anchor;
static void positionPanel(HWND hwnd) {
    POINT pt = anchor;
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    GetMonitorInfoW(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST),&mi);
    auto r = mi.rcWork;
    // Move to the destination monitor before measuring its DPI.
    if (!IsWindowVisible(hwnd)) SetWindowPos(hwnd,nullptr,r.left,r.top,1,1,SWP_NOACTIVATE|SWP_NOZORDER);
    int dpi = GetDpiForWindow(hwnd);
    int width = MulDiv(224,dpi,96), height = MulDiv(52+44*std::max(0,devices.count-1),dpi,96);
    int x = std::max(r.left+8,std::min(pt.x-width/2,r.right-width-8));
    int y = pt.y-height-12;
    if (y < r.top) y = pt.y+12;
    SetWindowPos(hwnd,HWND_TOPMOST,x,std::min<LONG>(y,r.bottom-height-8),width,height,SWP_SHOWWINDOW);
}

static void showPanel(HWND hwnd) {
    GetCursorPos(&anchor);
    positionPanel(hwnd);
    SetForegroundWindow(hwnd);
    SetFocus(hwnd);
    refresh(hwnd);
    InvalidateRect(hwnd,nullptr,FALSE);
}

static constexpr wchar_t runKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";

static bool startupEnabled() {
    wchar_t cmd[512]{};
    DWORD size = sizeof(cmd);
    return RegGetValueW(HKEY_CURRENT_USER,runKey,L"Ladd",RRF_RT_REG_SZ,
                        nullptr,cmd,&size)==ERROR_SUCCESS;
}

static bool toggleStartup() {
    if (startupEnabled())
        return RegDeleteKeyValueW(HKEY_CURRENT_USER,runKey,L"Ladd")==ERROR_SUCCESS;
    wchar_t path[MAX_PATH]{}, cmd[MAX_PATH+4]{};
    DWORD n = GetModuleFileNameW(nullptr,path,MAX_PATH);
    if (!n || n>=MAX_PATH) return false;
    swprintf(cmd,MAX_PATH+4,L"\"%ls\"",path);
    return RegSetKeyValueW(HKEY_CURRENT_USER,runKey,L"Ladd",REG_SZ,
                            cmd,DWORD((n+3)*sizeof(wchar_t)))==ERROR_SUCCESS;
}

static bool alertsEnabled=false;
static constexpr wchar_t preferences[]=L"Software\\Ladd";

static bool readAlerts(const wchar_t* key=preferences){
    DWORD on=0, size=sizeof(on);
    return RegGetValueW(HKEY_CURRENT_USER,key,L"BatteryAlert",RRF_RT_REG_DWORD,
                        nullptr,&on,&size)==ERROR_SUCCESS && on==1;
}

static bool saveAlerts(bool enabled,const wchar_t* key=preferences){
    DWORD value=enabled?1:0;
    return RegSetKeyValueW(HKEY_CURRENT_USER,key,L"BatteryAlert",REG_DWORD,
                           &value,sizeof(value))==ERROR_SUCCESS;
}

// Each row keeps its flag across reads, including temporary missed replies.
template<class Notify>
static void checkAlerts(Devices& list,bool enabled,Notify notify){
    wchar_t text[256]{};
    bool due[12]{};
    int count=0;
    for(int i=0;i<list.count;++i){
        auto& row=list.rows[i];
        if(!enabled || row.percent>15)row.warned=false;
        if(!enabled || row.warned || row.percent<0 || row.percent>15 || row.status!=0)continue;
        due[i]=true;
        ++count;
        if(count<=3){
            wchar_t line[72]{};
            swprintf(line,72,L"%ls%.42ls   %d%%",count==1?L"":L"\n",
                     row.name[0]?row.name:L"Device",row.percent);
            wcscat_s(text,256,line);
        }
    }
    if(count>3)wcscat_s(text,256,L"\nOpen Ladd for all devices.");
    if(count && notify(text)){
        for(int i=0;i<list.count;++i)if(due[i])list.rows[i].warned=true;
    }
}

static bool notifyLow(const wchar_t* text){
    NOTIFYICONDATAW notice=tray;
    notice.uFlags=NIF_INFO;
    notice.dwInfoFlags=NIIF_INFO | NIIF_RESPECT_QUIET_TIME;
    wcscpy_s(notice.szInfoTitle,64,L"Ladd  \u00b7  Low battery");
    wcscpy_s(notice.szInfo,256,text);
    return Shell_NotifyIconW(NIM_MODIFY,&notice)!=FALSE;
}

static INT_PTR CALLBACK aboutProc(HWND w,UINT msg,WPARAM wp,LPARAM){
    if(msg==WM_INITDIALOG){
        SendDlgItemMessageW(w,201,STM_SETICON,(WPARAM)LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(1)),0);
        return TRUE;
    }
    if(msg==WM_TIMER && wp==10){update::poll(w);return TRUE;}
    if(msg==WM_CLOSE && update::worker){update::reset(w);EndDialog(w,0);return TRUE;}
    if(msg!=WM_COMMAND)return FALSE;
    switch(LOWORD(wp)){
    case 204:
        if(update::worker)update::approve(w);
        else if(!update::start(w))
            MessageBoxW(w,L"Windows PowerShell couldn't start.",L"Ladd",MB_ICONWARNING);
        return TRUE;
    case 202:
        if((INT_PTR)ShellExecuteW(w,L"open",L"https://github.com/glemdal/Ladd",nullptr,nullptr,SW_SHOWNORMAL)<=32)
            MessageBoxW(w,L"Visit github.com/glemdal/Ladd",L"Ladd",MB_OK);
        return TRUE;
    case IDOK: case IDCANCEL:
        if(update::worker){update::reset(w);return TRUE;}
        EndDialog(w,0);
        return TRUE;
    }
    return FALSE;
}

static HMENU trayMenu(){
    auto menu=CreatePopupMenu();
    if(!menu)return nullptr;
    AppendMenuW(menu,MF_DISABLED,0,L"Ladd");
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    bool settings=ladd::available(ladd::settings);
    bool meter=ladd::available(ladd::meter);
    if(settings)AppendMenuW(menu,MF_STRING,4,ladd::settings.title);
    if(meter)AppendMenuW(menu,MF_STRING,5,ladd::meter.title);
    if(settings || meter)AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    AppendMenuW(menu,MF_STRING,1,L"Refresh");
    AppendMenuW(menu,MF_STRING | (alertsEnabled?MF_CHECKED:0),6,L"Battery alert at 15%");
    AppendMenuW(menu,MF_STRING | (startupEnabled()?MF_CHECKED:0),3,L"Start with Windows");
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    AppendMenuW(menu,MF_STRING,7,L"About Ladd");
    AppendMenuW(menu,MF_STRING,2,L"Exit Ladd");
    return menu;
}

static LRESULT CALLBACK handle(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    if (msg == restartMessage && restartMessage) {
        Shell_NotifyIconW(NIM_ADD,&tray);
        return 0;
    }
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        auto dc = BeginPaint(hwnd,&ps);
        RECT client;
        GetClientRect(hwnd,&client);
        drawPanel(dc,client,GetDpiForWindow(hwnd));
        EndPaint(hwnd,&ps);
        return 0;
    }
    case WM_ACTIVATE:
        if (LOWORD(w)==WA_INACTIVE && !menuOpen) ShowWindow(hwnd,SW_HIDE);
        return 0;
    case WM_KEYDOWN:
        if (w == VK_ESCAPE) ShowWindow(hwnd,SW_HIDE);
        return 0;
    case WM_SETTINGCHANGE:
        light = lightTaskbar();
        refresh(hwnd);
        return 0;
    case WM_DEVICECHANGE:
        if (w == DBT_DEVNODES_CHANGED) SetTimer(hwnd,2,900,nullptr);
        return 0;
    case WM_TIMER:
        if (w == 2) {
            KillTimer(hwnd,2);
            if (busy) { rescan=true; return 0; }
        }
        refresh(hwnd);
        return 0;
    case reading: {
        busy = false;
        int previous = devices.count;
        devices = pending;
        if (previous != devices.count && IsWindowVisible(hwnd)) positionPanel(hwnd);
        InvalidateRect(hwnd,nullptr,FALSE);
        HICON old = tray.hIcon;
        int value = devices.lowest();
        tray.hIcon = makeIcon(value);
        wcscpy_s(tray.szTip,128,devices.count ? L"Ladd" : L"Ladd | No active device");
        for (int i=0;i<devices.count;++i) {
            auto& row=devices.rows[i];
            wchar_t line[96];
            swprintf(line,96,L"\n%.38ls  %d%%%ls",row.name[0] ? row.name : L"Device",
                row.last,row.percent<0 ? L" (last seen)" : row.status==1 ? L" (charging)" : L"");
            if (wcslen(tray.szTip)+wcslen(line)>=128) break;
            wcscat_s(tray.szTip,128,line);
        }
        if (!Shell_NotifyIconW(NIM_MODIFY,&tray)) Shell_NotifyIconW(NIM_ADD,&tray);
        if (old) DestroyIcon(old);
        checkAlerts(devices,alertsEnabled,notifyLow);
        if (rescan) { rescan=false; refresh(hwnd); }
        return 0;
    }
    case iconMessage:
        if(!IsWindowEnabled(hwnd))return 0;
        if (l == WM_LBUTTONUP || l == NIN_BALLOONUSERCLICK) showPanel(hwnd);
        if (l == WM_RBUTTONUP) {
            ShowWindow(hwnd,SW_HIDE);
            menuOpen = true;
            POINT p;
            GetCursorPos(&p);
            auto menu = trayMenu();
            if(!menu){menuOpen=false;return 0;}
            SetForegroundWindow(hwnd);
            int action = TrackPopupMenu(menu,TPM_RETURNCMD | TPM_RIGHTBUTTON,
                p.x,p.y,0,hwnd,nullptr);
            DestroyMenu(menu);
            menuOpen = false;
            PostMessageW(hwnd,WM_NULL,0,0);
            if (action == 4 || action == 5) {
                const auto& tool = action==4 ? ladd::settings : ladd::meter;
                if(!ladd::launch(tool))
                    MessageBoxW(hwnd,L"Couldn't open the app. Check that the EXE is still beside Ladd.exe.",
                                tool.title,MB_ICONWARNING);
            }
            if (action == 1) refresh(hwnd);
            if (action == 3 && !toggleStartup())
                MessageBoxW(hwnd,L"Unable to change startup settings.",L"Ladd",MB_ICONWARNING);
            if (action == 6) {
                if(saveAlerts(!alertsEnabled)){
                    alertsEnabled=!alertsEnabled;
                    if(busy)rescan=true;
                    else refresh(hwnd);
                }else MessageBoxW(hwnd,L"Unable to save the alert preference.",L"Ladd",MB_ICONWARNING);
            }
            if (action == 7 && DialogBoxW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(200),hwnd,aboutProc)==1)
                DestroyWindow(hwnd);
            if (action == 2) DestroyWindow(hwnd);
        }
        return 0;
    case WM_DESTROY:
        Shell_NotifyIconW(NIM_DELETE,&tray);
        DestroyIcon(tray.hIcon);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd,msg,w,l);
}

int WINAPI WinMain(HINSTANCE instance,HINSTANCE,LPSTR args,int) {
    if (!CreateMutexW(nullptr,FALSE,L"Local\\Ladd.SingleInstance") ||
        GetLastError() == ERROR_ALREADY_EXISTS) return 0;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    light = lightTaskbar();
    alertsEnabled=readAlerts();
    WNDCLASSW cls{};
    cls.hCursor = LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));
    cls.hInstance = instance;
    cls.lpszClassName = L"Ladd";
    cls.lpfnWndProc = handle;
    if (!RegisterClassW(&cls)) return 1;
    auto hwnd = CreateWindowExW(WS_EX_TOOLWINDOW,cls.lpszClassName,L"Ladd",WS_POPUP,
        0,0,0,0,nullptr,nullptr,instance,nullptr);
    if (!hwnd) return 1;
    if (auto dwm = LoadLibraryW(L"dwmapi.dll")) {
        using SetAttr = HRESULT(WINAPI*)(HWND,DWORD,LPCVOID,DWORD);
        auto set = reinterpret_cast<SetAttr>(GetProcAddress(dwm,"DwmSetWindowAttribute"));
        DWORD rounded = 2;
        if (set) set(hwnd,33,&rounded,sizeof(rounded));
        FreeLibrary(dwm);
    }
    restartMessage = RegisterWindowMessageW(L"TaskbarCreated");
    tray.cbSize = sizeof(tray);
    tray.hWnd = hwnd;
    tray.uID = 1;
    tray.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE;
    tray.uCallbackMessage = iconMessage;
    SetTimer(hwnd,1,60000,nullptr);
    refresh(hwnd);
    if(!strcmp(args,"--update-failed"))
        MessageBoxW(nullptr,L"Update failed. Check the .ladd- folder beside Ladd.exe for recovery files.",L"Ladd",MB_ICONWARNING);
    MSG msg;
    while (GetMessageW(&msg,nullptr,0,0)>0) DispatchMessageW(&msg);
    return 0;
}
