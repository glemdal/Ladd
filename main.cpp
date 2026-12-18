#include "battery.h"
#include <shellapi.h>
#include <cstdio>

static NOTIFYICONDATAW tray{};
static UINT restartMessage;
static bool busy;
constexpr UINT iconMessage = WM_APP + 1, reading = WM_APP + 2;

static HICON makeIcon(int percent) {
    constexpr int size = 32;
    auto dc = CreateCompatibleDC(nullptr);
    auto bitmap = CreateBitmap(size, size, 1, 32, nullptr);
    auto oldBitmap = SelectObject(dc, bitmap);
    auto brush = CreateSolidBrush(percent < 0 ? RGB(70,80,96) :
        percent <= 15 ? RGB(168,43,35) : RGB(0,89,82));
    RECT rect{0,0,size,size};
    FillRect(dc, &rect, brush);
    auto font = CreateFontW(percent == 100 ? -17 : -23,0,0,0,FW_BOLD,0,0,0,
        DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Segoe UI");
    auto oldFont = SelectObject(dc, font);
    SetTextColor(dc, RGB(255,255,255));
    SetBkMode(dc, TRANSPARENT);
    wchar_t label[8] = L"?";
    if (percent >= 0) swprintf(label,8,L"%d",percent);
    DrawTextW(dc,label,-1,&rect,DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(dc,oldFont);
    SelectObject(dc,oldBitmap);
    BYTE maskBits[size*size/8]{};
    auto mask = CreateBitmap(size,size,1,1,maskBits);
    ICONINFO info{TRUE,0,0,mask,bitmap};
    auto icon = CreateIconIndirect(&info);
    DeleteObject(mask);
    DeleteObject(bitmap);
    DeleteObject(font);
    DeleteObject(brush);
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

static LRESULT CALLBACK handle(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    if (msg == restartMessage && restartMessage) {
        Shell_NotifyIconW(NIM_ADD,&tray);
        return 0;
    }
    switch (msg) {
    case WM_TIMER:
        refresh(hwnd);
        return 0;
    case reading: {
        busy = false;
        int value = static_cast<int>(w)-1;
        static int last = -1;
        static SYSTEMTIME time{};
        if (value >= 0) {
            last = value;
            GetLocalTime(&time);
        }
        HICON old = tray.hIcon;
        tray.hIcon = makeIcon(value);
        if (value < 0 && last >= 0)
            swprintf(tray.szTip,128,L"VoltTray | No response. Last reading %d%% at %02d:%02d",
                last,time.wHour,time.wMinute);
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
        if (l == WM_RBUTTONUP || l == WM_LBUTTONUP) {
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
    WNDCLASSW cls{};
    cls.hInstance = instance;
    cls.lpszClassName = L"VoltTray";
    cls.lpfnWndProc = handle;
    if (!RegisterClassW(&cls)) return 1;
    auto hwnd = CreateWindowW(cls.lpszClassName,L"VoltTray",WS_POPUP,
        0,0,0,0,nullptr,nullptr,instance,nullptr);
    if (!hwnd) return 1;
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
