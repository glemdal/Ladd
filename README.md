# Ladd

A small Windows 11 tray utility for checking battery levels on Logitech receivers without Logitech G HUB.

**Early preview - 0.3.1**  
Tested over USB (046D:C09B) and wirelessly with a PRO X SUPERLIGHT 2 and a LIGHTSPEED receiver (046D:C54D). Ladd checks up to six paired addresses per compatible Logitech HID++ receiver and displays up to 12 devices reporting Unified Battery percentages. Multi-device layouts have been tested with simulated readings. Additional hardware and Bluetooth are unverified.

## Use

Run Ladd.exe and look for the number beside the clock or in the hidden icons menu. Hover for details. Left-click to open the battery panel and refresh. Press Escape or click outside to dismiss it. Right-click for **Refresh** or **Exit Ladd**.

The tray number shows the lowest current percentage. Click for one row per device. A charging device shows Charging below its name. If a device stops responding while its receiver remains connected, its last reading appears dimmed with a timestamp and is excluded from the minimum. A question mark means no current reading. Wake the device and refresh. Ladd checks every minute and after device changes.

The app only queries HID++ feature discovery, device names and Unified Battery status. No DPI changes, network requests, installer or automatic startup.

## Build

With a Windows C++20 toolchain and CMake installed:

```powershell
cmake -S . -B build
cmake --build build --config Release
```

Alternatively, with LLVM-MinGW on PATH:

```powershell
clang++ -std=c++20 -Os -static -s -Wall main.cpp -mwindows -lhid -lsetupapi -lgdi32 -lshell32 -o Ladd.exe
```

## Next steps

Verify simultaneous hardware readings, charging and sleep recovery. Add optional individual icons.

Independent project. Distributed under the [MIT license](LICENSE).
