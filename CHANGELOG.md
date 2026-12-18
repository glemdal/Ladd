# Release notes

## [1.3.1](https://github.com/glemdal/Ladd/releases/tag/v1.3.1) / Confirm updates in About Ladd

Review the version and file list directly in About Ladd. Choose Install and restart or Cancel. Checks time out after 30 seconds and downloads after 3 minutes. You can cancel until the verified files are handed off for installation.

## [1.3.0](https://github.com/glemdal/Ladd/releases/tag/v1.3.0) / Meter for more mice

Meter locks onto the first mouse that sends relative movement through Windows Raw Input. Keep other mice still and move in quick circles for four seconds. Restart Meter to switch mice.

Settings adds read-only DPI and report rate queries for the original PRO X SUPERLIGHT and compatible HID++ devices on slot 1. Click Reload to refresh. Values depend on firmware and still need hardware verification. Profile editing stays limited to the supported Superlight 2 configuration.

## [1.2.1](https://github.com/glemdal/Ladd/releases/tag/v1.2.1) / One row for Superlight

Ladd now checks one slot on the original wired PRO X SUPERLIGHT (046D:C094) to prevent six identical charging entries. The tray displays “PRO X Wireless” as “Superlight”. Receivers still support multiple devices. Settings and Meter functionality is unchanged.

## [1.2.0](https://github.com/glemdal/Ladd/releases/tag/v1.2.0) / One last manual swap :)

- Check for updates from About Ladd. One click to look, one more to install. If you only use the tray app, that's all you get.

## [1.1.1](https://github.com/glemdal/Ladd/releases/tag/v1.1.1) / One more game :)

- A little heads-up at 15% if you want one. Right-click the tray number to turn it on.
- About Ladd puts the version, license and GitHub link in one place.
- Windows now builds and tests all three apps on GitHub.
- Right-click the battery number to open Ladd Settings or Ladd Meter. The shortcuts appear only for apps next to Ladd.exe. Running solo? The shortcuts stay hidden.
- The three apps now have their own source folders and share a tiny launcher.

## [1.1.0](https://github.com/glemdal/Ladd/releases/tag/v1.1.0) / Settings & Meter

- Pick a single EXE or grab all three in the ZIP. Battery-only folks can stick with Ladd.exe.
- Ladd Settings edits DPI, lift-off distance and polling rates on the Superlight 2. It's experimental. Keep the mouse connected during saves and keep your backups private.
- **Test polling rate** now lives right under the rate controls in Settings.
- Ladd Meter counts four seconds of mouse movement. Give it a few quick circles and see how many reports Windows gets.
- Settings now labels the HID++ reading. Our Superlight 2 said 1000 Hz while delivering about 1871 motion reports a second.
- Settings and Meter are separate builds. If you only want the battery number, Ladd.exe is still all you need.

## [1.0.1](https://github.com/glemdal/Ladd/releases/tag/v1.0.1) / A little lightning bolt

A graphite icon and a white lightning bolt for Explorer and Task Manager. The number by the clock stayed put.
