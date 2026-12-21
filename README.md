# Ladd

I just wanted to know if my mouse would make it through one more game.

Ladd puts your Logitech battery percentage next to the Windows clock. No G HUB needed.

*I'll watch the battery. You play.* ( ˶ᵔ ᵕ ᵔ˶ )

![Battery percentage, wireless reading and USB charging in Ladd](docs/images/preview.png)

**[Download Ladd.exe](https://github.com/glemdal/Ladd/releases/latest/download/Ladd.exe)** · [All three apps (1.3.1 ZIP)](https://github.com/glemdal/Ladd/releases/download/v1.3.1/Ladd-1.3.1-win-x64.zip) · [Release notes](https://github.com/glemdal/Ladd/releases/latest)

Windows 11 x64 · Portable · Unsigned

## Getting started

Run `Ladd.exe` from a folder you'll keep. If you grabbed the ZIP, extract it first. Only the battery app stays in the tray.

- **Left-click** to refresh and see each device. The tray shows the lowest battery among awake devices. Dimmed readings don't count.
- **Right-click** to enable **Start with Windows** or **Battery alert at 15%**. Both are off by default. Autostart is confirmed on Windows 11.
- **Seeing a ?** Wake your device and click again. Ladd also checks once a minute and when devices change.

## Tested devices

| Logitech model | Battery in the tray | Settings |
| --- | --- | --- |
| PRO X SUPERLIGHT 2 | Confirmed over LIGHTSPEED and USB, including charging | Onboard editing tested over wireless and USB |
| PRO X SUPERLIGHT (original) | Wireless battery and charging confirmed | Read-only, DPI and Hz still need a hardware check |

Ladd looks for compatible Logitech HID++ devices automatically. The tray can show up to 12 rows. A mouse and keyboard together still need a real-world test.

The original SUPERLIGHT still needs a USB retest to confirm it shows up just once.

Tried another mouse or keyboard? [Tell me what worked](https://github.com/glemdal/Ladd/issues/1). Model, connection type and Ladd version are plenty. Please leave out serial numbers and backup files.

## Updates

Right-click the number → **About Ladd → Check for updates**. Close Settings and Meter before choosing **Install and restart**. Ladd checks the downloads against GitHub's SHA-256 digests and updates only the apps in its folder. Your preferences and backups stay put. Keep the apps in a folder you can write to.

PowerShell only runs when you ask for updates. No background checks. If an older update prompt gets stuck, exit all three apps and replace the EXEs manually.

<details>
<summary>Tray menu and About Ladd</summary>

![Tray menu with both optional apps](docs/images/menu.png)
![About Ladd with Check for updates](docs/images/about.png)

</details>

## Optional extras

Keep these next to `Ladd.exe` for shortcuts in the right-click menu. They only run when you open them.

### [Ladd Settings](https://github.com/glemdal/Ladd/releases/latest/download/LaddSettings.exe)

Edit the Superlight 2's default DPI step, lift-off distance and wireless or USB polling rate. Settings needs exactly one compatible device. If it finds several, disconnect the others and hit **Reload**.

**Experimental.** Writes replace the whole onboard profile sector (format 7, slot 1, matching X/Y). **Save** verifies a local copy in `backups` before writing. Keep the mouse connected until it finishes. An interrupted write can leave the profile unreadable. **Restore** needs a readable profile and loads just those four fields for review. Click **Save** to apply them.

![Ladd Settings with profile controls and Test polling rate](docs/images/settings.png)

### [Ladd Meter](https://github.com/glemdal/Ladd/releases/latest/download/LaddMeter.exe)

I set my mouse to 2000 Hz. It kept telling me 1000. So I made a tiny app to count.

Open Meter or click **Test polling rate** in Settings. Keep the window in front and move one mouse in quick circles for four seconds. Meter counts movement reports Windows receives, so the result depends on motion. Press **Esc** to close.

![Ladd Meter showing 1870.5 Hz on a Superlight 2 set to 2000 Hz](docs/images/meter.png)

## Build on Windows

Use CMake 3.20+, a C++20 compiler and a Windows resource compiler.

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix build/package
```

[Windows builds and tests](https://github.com/glemdal/Ladd/actions/workflows/windows.yml) · [Changelog](CHANGELOG.md) · [MIT license](LICENSE)

Made by Glemdal. Independent project, unaffiliated with Logitech.
