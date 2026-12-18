# Ladd

I just wanted to know if my mouse would make it through one more game.

So I made Ladd. It puts your Logitech battery percentage next to the Windows clock. No G HUB required.

*I'll watch the battery. You play.* ( ˶ᵔ ᵕ ᵔ˶ )

![Ladd preview showing the tray number, wireless panel and USB charging panel](docs/images/preview.png)

*Example readings rendered by Ladd. Both connection modes follow the Windows taskbar theme.*

## Downloads

**[Download the full kit for Windows 11 x64](https://github.com/glemdal/Ladd/releases/download/v1.3.1/Ladd-1.3.1-win-x64.zip)** | [Release notes](https://github.com/glemdal/Ladd/releases/tag/v1.3.1)

Just here for the little number? Grab **Ladd.exe** and you're done. Settings and Meter are side quests.

| Download | What it does |
| --- | --- |
| [Ladd.exe](https://github.com/glemdal/Ladd/releases/download/v1.3.1/Ladd.exe) | Shows battery percentage in the tray. |
| [LaddSettings.exe](https://github.com/glemdal/Ladd/releases/download/v1.3.1/LaddSettings.exe) | Reads Superlight settings. Experimental editing on Superlight 2. |
| [LaddMeter.exe](https://github.com/glemdal/Ladd/releases/download/v1.3.1/LaddMeter.exe) | Counts movement reports for four seconds. |

Extract the ZIP before running. Keep Settings and Meter together for **Test polling rate**. Only the tray app has an optional startup setting. All three builds are portable and unsigned.

## The 30-second setup

1. Save `Ladd.exe` somewhere you'll keep it and run it. The download is unsigned.
2. Look beside the clock. If the number's hiding behind the little arrow, drag it out.
3. Left-click for a fresh reading. Right-click for **Start with Windows**, **Refresh** or **Exit Ladd**.

Want the extras? Pop `LaddSettings.exe` or `LaddMeter.exe` beside `Ladd.exe`. Right-click the number and you'll see a shortcut for each one. They only run when you open them.

**About Ladd** is in there too, with the version, license and GitHub link.

| Right-click menu | About Ladd |
| :---: | :---: |
| ![Ladd tray menu with both tools, battery alert and startup enabled](docs/images/menu.png) | ![About Ladd showing version 1.2.0 and the Check for updates button](docs/images/about.png) |

**Battery alert at 15%** is for those of us who see 16% and queue again anyway.

It's off by default. Turn it on in the right-click menu for one heads-up per device at 15% or below. Charging or sleeping devices stay quiet. A reading above 15% resets the alert. Ladd remembers your choice after a restart. Windows notification settings can silence the message.

Startup is off by default. If you turn it on, turn it off again before moving or deleting the file.

## Check for updates

**Old update window playing hide-and-seek?** Exit Ladd, close Settings and Meter, then replace the EXEs you use with the 1.3.1 downloads above. Keep your `backups` folder and start `Ladd.exe` again. You’ll also need this manual swap if you’re on 1.1.1 or earlier.

1. Right-click the battery number and choose **About Ladd → Check for updates**.
2. Ladd checks the latest stable release on GitHub. If you're up to date, you're done.
3. If there's a newer version, review the file list, close Settings and Meter, then choose **Install and restart**. **Cancel** stops the check or download before installation.

Ladd checks each download against the SHA-256 digest on GitHub, replaces only the Ladd apps already in that folder and restarts the tray. Your preferences and backups stay put. Keep the apps in a folder you can write to. The files are unsigned, so you're trusting this repo and GitHub.

Windows PowerShell runs only when you ask for an update check. Nothing polls GitHub in the background.

## What the number means

The number shows the lowest battery level among devices that are awake. Click to see each device and who's charging. A dimmed row with a time is the last reading before a device went quiet. It doesn't count toward the tray number.

Seeing a **?** instead? Give the mouse a wiggle and click the icon. Ladd also checks once a minute and when devices change.

## Ladd Settings

![Ladd Settings showing the DPI, wireless and USB rates, lift-off distance and Test polling rate button](docs/images/settings.png)

**Original PRO X SUPERLIGHT?** Open Settings and hit **Reload** to see what your mouse reports for DPI and Hz. This works in read-only mode on compatible HID++ devices in slot 1. What shows up depends on the firmware. I still need to check the readings on real hardware.

Open `LaddSettings.exe` to edit the default DPI step on a Superlight 2 in onboard mode. The top line shows what the mouse reports over HID++. That Hz value can be misleading. The fields below are saved profile values, so they can differ if you switched steps.

- Set both axes together (100 to 32000 DPI, steps of 50), lift-off distance, wireless rate (up to 8000 Hz) and USB rate (up to 1000 Hz).
- **Reload** discards your edits. **Restore** loads these four fields from a matching backup for review. Click **Save** to apply them. It leaves buttons, macros and the other DPI steps alone.
- **Save** asks for confirmation, checks the active profile again and backs up the 255-byte sector in `backups` beside the executable. Settings reads the file back and checks every byte before writing to the mouse. If the backup fails, the mouse stays as it was. Keep that folder private. Leave the mouse connected until verification finishes. Reconnect and reload if live values lag behind.

**Experimental.** Only format 7, slot 1 and matching X/Y settings are supported. Writes replace the whole sector. An interruption could leave an invalid profile. Restore requires a readable profile. On a wireless Superlight 2, the DPI test went from 1000 to 100 and back to 1000. Both axes followed each change, and the final 255 bytes matched the original backup. Lift-off distance switched from Medium to Low and back.

More on the protocol in the [OpenMouse profile notes](https://github.com/OpenMouse-Project/mouse-protocol/blob/main/docs/logitech-onboard-profiles.md) and [Solaar](https://github.com/pwr-Solaar/Solaar).

## Ladd Meter

I set my mouse to 2000 Hz. It kept telling me 1000.

So I made a tiny app to count. This was supposed to be a battery project.

![Ladd Meter showing 7482 Windows motion reports in four seconds, averaging 1870.50 Hz](docs/images/meter.png)

*Example result rendered with the total from the 2000 Hz test below.*

Open `LaddMeter.exe` on its own or click **Test polling rate** in Settings. Your unsaved edits can wait.

1. Keep the Meter window in front. The first mouse you move gets the spotlight, so leave the others still.
2. Draw quick circles until the bar fills. No clicks needed. If you slow down, the four-second streak starts over.
3. Press **Esc** to close. Want to try another mouse? Open Meter again.

| Wireless profile | HID++ reading | Motion reports in 4 s | Average |
| --- | --- | --- | --- |
| 1000 Hz | 1000 Hz | 3969 | 992.25 Hz |
| 2000 Hz | 1000 Hz | 7482 | 1870.5 Hz |

One run per setting on a Superlight 2 at 1000 DPI. Even the slowest quarter second in the second run came in at 1784 Hz. The mouse got past 1000 Hz even though the readout never budged.

Meter counts nonzero relative movement reports that Windows delivers through Raw Input. It can't see every USB poll. Speed, motion and scheduling all affect the result. Meter doesn't change settings or save your movements.

## Tested on my desk

- **Ladd** - PRO X SUPERLIGHT 2 over LIGHTSPEED (046D:C54D) and USB (046D:C09B).
- **Ladd Settings** - the same mouse over LIGHTSPEED and USB. With the cable plugged in, the mouse reported 1050 DPI, 500 Hz and Low after saving. I switched back to 1000 DPI, 1000 Hz and Medium and checked all 255 bytes against the backup. A perfect match.
- **Original PRO X SUPERLIGHT** - A tester confirmed wireless battery readings and charging detection. The USB duplicate fix still needs a hardware retest.

The tray supports up to 12 rows across compatible HID++ receivers. I've tested multi-device layouts with simulated readings. Other models and Bluetooth are still unverified.

All three apps work offline. Ladd only goes online when you ask it to check for or install an update.

## A quick tour

| Folder | What's inside |
| --- | --- |
| [apps](apps) | Tray, Settings and Meter each have their own folder. |
| [shared](shared) | HID++ communication and shortcuts between apps. |
| [tests](tests) | Profile, dialog, meter and tray menu checks. |
| [assets](assets) | The little lightning bolt. |
| [docs/images](docs/images) | The previews on this page. |

## Build on Windows

[Windows builds and tests](https://github.com/glemdal/Ladd/actions/workflows/windows.yml) run on every push and pull request. Successful runs keep all three apps and the license in a downloadable artifact for 14 days.

Use CMake 3.20+ with a C++20 compiler and a Windows resource compiler.

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix build/package
```

All three programs land in `build/package`. For just the battery app, build with `--target Ladd` and skip the install step.

Made by Glemdal for one more game.

Independent project. Distributed under the [MIT license](LICENSE).
