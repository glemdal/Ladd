#define _WIN32_WINNT 0x0A00
#define NOMINMAX
#include <algorithm>
#include "battery.h"
#include <shellapi.h>
#include <cstdio>

static NOTIFYICONDATAW tray{};
static UINT restartMessage;
static bool busy;
constexpr UINT iconMessage = WM_APP + 1, reading = WM_APP + 2;

static Battery current;
static SYSTEMTIME updated{};
static int last = -1;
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
        auto b = readBattery();
        PostMessageW(static_cast<HWND>(context),reading,b.percent+1,b.status);
        return 0;
    }, hwnd, WT_EXECUTEDEFAULT);
}

static void paintPanel(HWND hwnd) {
    PAINTSTRUCT ps;
    auto dc = BeginPaint(hwnd,&ps);
    RECT client;
    GetClientRect(hwnd,&client);
    int dpi = GetDpiForWindow(hwnd);
    auto px = [dpi](int n){ return MulDiv(n,dpi,96); };
    auto fg = light ? RGB(22,25,30) : RGB(248,249,250);
    auto muted = light ? RGB(89,96,105) : RGB(173,180,190);
    auto accent = light ? RGB(0,116,94) : RGB(105,225,192);
    if (current.percent >= 0 && current.percent <= 15)
        accent = light ? RGB(178,55,18) : RGB(255,154,113);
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
        DrawTextW(dc,text,-1,&r,DT_SINGLELINE|DT_VCENTER|align);
        SelectObject(dc,old);
        DeleteObject(font);
    };
    label(L"VoltTray",20,12,120,14,600,fg);
    wchar_t stamp[48] = L"Waiting for mouse";
    if (busy) wcscpy_s(stamp,48,L"Refreshing\u2026");
    else if (last >= 0)
        swprintf(stamp,48,current.percent < 0 ? L"Last seen %02d:%02d" : L"Updated %02d:%02d",
            updated.wHour,updated.wMinute);
    label(stamp,140,13,140,12,400,muted,DT_RIGHT);
    label(L"LIGHTSPEED",20,49,160,16,600,fg);
    label(current.percent < 0 ? L"No response" : current.status == 1 ? L"Charging" :
        current.status == 2 ? L"Full" : L"Wireless",20,71,150,13,400,muted);
    wchar_t value[12] = L"\u2014";
    if (last >= 0) swprintf(value,12,L"%d%%",last);
    label(value,165,47,115,31,600,current.percent < 0 ? muted : fg,DT_RIGHT);
    auto bar = [&](int width,COLORREF color){
        SetDCBrushColor(dc,color);
        RoundRect(dc,px(20),px(106),px(20+width),px(112),px(6),px(6));
    };
    bar(260,light ? RGB(224,227,231) : RGB(62,66,72));
    if (current.percent > 0) bar(MulDiv(current.percent,260,100),accent);
    EndPaint(hwnd,&ps);
}

static void showPanel(HWND hwnd) {
    POINT pt;
    GetCursorPos(&pt);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    GetMonitorInfoW(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST),&mi);
    auto r = mi.rcWork;
    // Move to the destination monitor before measuring its DPI.
    SetWindowPos(hwnd,nullptr,r.left,r.top,1,1,SWP_NOACTIVATE|SWP_NOZORDER);
    int dpi = GetDpiForWindow(hwnd);
    int width = MulDiv(300,dpi,96), height = MulDiv(132,dpi,96);
    int x = std::max(r.left+8,std::min(pt.x-width/2,r.right-width-8));
    int y = pt.y-height-12;
    if (y < r.top) y = pt.y+12;
    SetWindowPos(hwnd,HWND_TOPMOST,x,std::min<LONG>(y,r.bottom-height-8),width,height,SWP_SHOWWINDOW);
    SetForegroundWindow(hwnd);
    SetFocus(hwnd);
    refresh(hwnd);
    InvalidateRect(hwnd,nullptr,FALSE);
}

static LRESULT CALLBACK handle(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    if (msg == restartMessage && restartMessage) {
        Shell_NotifyIconW(NIM_ADD,&tray);
        return 0;
    }
    switch (msg) {
    case WM_PAINT:
        paintPanel(hwnd);
        return 0;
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
    case WM_TIMER:
        refresh(hwnd);
        return 0;
    case reading: {
        busy = false;
        int value = static_cast<int>(w)-1;
        current = {value,static_cast<int>(l)};
        if (value >= 0) {
            last = value;
            GetLocalTime(&updated);
        }
        InvalidateRect(hwnd,nullptr,FALSE);
        HICON old = tray.hIcon;
        tray.hIcon = makeIcon(value);
        if (value < 0 && last >= 0)
            swprintf(tray.szTip,128,L"VoltTray | No response. Last reading %d%% at %02d:%02d",
                last,updated.wHour,updated.wMinute);
        else if (value < 0)
            wcscpy_s(tray.szTip,128,L"VoltTray | No response. Wake mouse and refresh.");
        else
            swprintf(tray.szTip,128,L"VoltTray | LIGHTSPEED  %d%%%ls",value,
                l == 1 ? L"  Charging" : l == 2 ? L"  Full" : L"");
        if (!Shell_NotifyIconW(NIM_MODIFY,&tray)) Shell_NotifyIconW(NIM_ADD,&tray);
        if (old) DestroyIcon(old);
        return 0;
    }
    case iconMessage:
        if (l == WM_LBUTTONUP) showPanel(hwnd);
        if (l == WM_RBUTTONUP) {
            ShowWindow(hwnd,SW_HIDE);
            menuOpen = true;
            POINT p;
            GetCursorPos(&p);
            auto menu = CreatePopupMenu();
            AppendMenuW(menu,MF_DISABLED,0,tray.szTip);
            AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
            AppendMenuW(menu,MF_STRING,1,L"Refresh");
            AppendMenuW(menu,MF_STRING,2,L"Exit VoltTray");
            SetForegroundWindow(hwnd);
            int action = TrackPopupMenu(menu,TPM_RETURNCMD | TPM_RIGHTBUTTON,
                p.x,p.y,0,hwnd,nullptr);
            DestroyMenu(menu);
            menuOpen = false;
            PostMessageW(hwnd,WM_NULL,0,0);
            if (action == 1) refresh(hwnd);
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

int WINAPI WinMain(HINSTANCE instance,HINSTANCE,LPSTR,int) {
    if (!CreateMutexW(nullptr,FALSE,L"Local\\VoltTray.SingleInstance") ||
        GetLastError() == ERROR_ALREADY_EXISTS) return 0;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    light = lightTaskbar();
    WNDCLASSW cls{};
    cls.hCursor = LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));
    cls.hInstance = instance;
    cls.lpszClassName = L"VoltTray";
    cls.lpfnWndProc = handle;
    if (!RegisterClassW(&cls)) return 1;
    auto hwnd = CreateWindowExW(WS_EX_TOOLWINDOW,cls.lpszClassName,L"VoltTray",WS_POPUP,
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
    MSG msg;
    while (GetMessageW(&msg,nullptr,0,0)>0) DispatchMessageW(&msg);
    return 0;
}
