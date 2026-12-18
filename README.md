# Ladd

A small Windows 11 tray utility for checking battery levels on Logitech receivers without Logitech G HUB.

![Ladd preview showing the tray number, wireless panel and USB charging panel](preview.png)

*Example readings rendered by Ladd. Both connection modes follow the Windows taskbar theme.*

[Download Ladd.exe for Windows 11 x64](https://github.com/glemdal/Ladd/releases/download/v1.0.1/Ladd.exe) | [Release notes](https://github.com/glemdal/Ladd/releases/tag/v1.0.1)

## Compatibility

Tested over USB (046D:C09B) and wirelessly with a PRO X SUPERLIGHT 2 and a LIGHTSPEED receiver (046D:C54D). Ladd checks up to six paired addresses per compatible Logitech HID++ receiver and displays up to 12 devices reporting Unified Battery percentages. Multi-device layouts have been tested with simulated readings. Additional hardware and Bluetooth are unverified.

## Use

Run Ladd.exe and look for the number beside the clock or in the hidden icons menu. Hover for details. Left-click to open the battery panel and refresh. Press Escape or click outside to dismiss it. Right-click for **Refresh**, **Start with Windows** or **Exit Ladd**.

Startup is optional and off by default. Keep the executable in a stable folder. Disable startup before moving or deleting it.

The tray number shows the lowest current percentage. Click for one row per device. A charging device shows Charging below its name. If a device stops responding while its receiver remains connected, its last reading appears dimmed with a timestamp and is excluded from the minimum. A question mark means no current reading. Wake the device and refresh. Ladd checks every minute and after device changes.

The app only queries HID++ feature discovery, device names and Unified Battery status. No DPI changes, network requests, or installer.

## Build

With a Windows C++20 toolchain and CMake installed:

```powershell
cmake -S . -B build
cmake --build build --config Release
```

Alternatively, with LLVM-MinGW on PATH:

```powershell
windres Ladd.rc -O coff -o Ladd.res.o
clang++ Ladd.res.o -std=c++20 -Os -static -s -Wall main.cpp -mwindows -lhid -lsetupapi -lgdi32 -lshell32 -ladvapi32 -o Ladd.exe
```

Independent project. Distributed under the [MIT license](LICENSE).
