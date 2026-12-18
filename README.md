# Ladd

I just wanted to know if my mouse would make it through one more game.

Ladd puts the battery percentage next to the Windows clock. One little number, no G HUB required.

![Ladd preview showing the tray number, wireless panel and USB charging panel](preview.png)

*Example readings rendered by Ladd. Both connection modes follow the Windows taskbar theme.*

[Download Ladd.exe for Windows 11 x64](https://github.com/glemdal/Ladd/releases/download/v1.0.1/Ladd.exe) | [Release notes](https://github.com/glemdal/Ladd/releases/tag/v1.0.1)

## The 30-second setup

1. Save `Ladd.exe` somewhere you'll keep it and run it. The download is unsigned.
2. Look beside the clock. If the number's hiding behind the little arrow, drag it out.
3. Left-click for a fresh reading. Right-click for **Start with Windows**, **Refresh** or **Exit Ladd**.

Startup is off by default. If you turn it on, turn it off again before moving or deleting the file.

## What the number means

The lowest live battery wins. Click to see each device and who's charging. A dimmed row with a time is the last reading before a device went quiet. It doesn't count toward the tray number.

Seeing a **?** instead? Give the mouse a wiggle and click the icon. Ladd also checks once a minute and when devices change.

## Side quest: Ladd Settings

Curious which DPI you landed on three profiles ago? Build `LaddSettings.exe` from this repo and run it once. It shows X/Y DPI, configured polling rate, lift-off distance and profile mode. Close the window and it's done.

This is a **read-only preview** for the Superlight 2, separate from the 1.0.1 tray download. It reads the first matching mouse on slot 1. It doesn't change your settings or run in the background.

## Tested on my desk

- **Ladd** - PRO X SUPERLIGHT 2 over LIGHTSPEED (046D:C54D) and USB (046D:C09B).
- **Ladd Settings** - the same mouse over LIGHTSPEED. USB still needs a test.

The tray supports up to 12 rows across compatible HID++ receivers. I've tested multi-device layouts with simulated readings. Other models and Bluetooth are still unverified.

Neither app needs a network connection.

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
windres settings.rc -O coff -o settings.res.o
clang++ settings.res.o -std=c++20 -Os -static -s -Wall settings.cpp -mwindows -lhid -lsetupapi -o LaddSettings.exe
```

Independent project. Distributed under the [MIT license](LICENSE).
