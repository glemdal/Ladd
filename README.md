# VoltTray

A small Windows 11 tray utility for checking mouse battery percentage without Logitech G HUB.

**Early preview - 0.2.0**  
Tested wirelessly with a PRO X SUPERLIGHT 2 and a LIGHTSPEED receiver (046D:C54D). Currently reads the first paired device on one supported receiver. Direct USB charging and other models remain untested.

## Use

Run VoltTray.exe and look for the number beside the clock or in the hidden icons menu. Hover for details. Left-click to open the battery panel and refresh. Press Escape or click outside to dismiss it. Right-click for **Refresh** or **Exit VoltTray**.

VoltTray checks once per minute. A question mark means no current reading. Wake the mouse and click Refresh. The tooltip keeps the last successful reading and its local time until exit.

The app only queries HID++ feature discovery and Unified Battery status. No DPI changes, network requests, installer or automatic startup.

## Build

With a Windows C++20 toolchain and CMake installed:

```powershell
cmake -S . -B build
cmake --build build --config Release
```

Alternatively, with LLVM-MinGW on PATH:

```powershell
clang++ -std=c++20 -Os -static -s -Wall main.cpp -mwindows -lhid -lsetupapi -lgdi32 -lshell32 -o VoltTray.exe
```

## Next steps

Test charging and sleep recovery, then add a combined device panel and optional individual icons.

Independent project. Distributed under the [MIT license](LICENSE).
