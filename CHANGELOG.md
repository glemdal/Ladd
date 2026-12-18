# Release notes

## [1.3.1](https://github.com/glemdal/Ladd/releases/tag/v1.3.1) / The update window retired from hide-and-seek

Someone found the old Yes/No prompt in a taskbar preview and couldn't get it to come out. So the question now lives right inside **About Ladd**.

Check the version and file list, then pick **Install and restart** or **Cancel**. Checks time out after 30 seconds, downloads after 3 minutes. You can cancel right up until installation starts.

Stuck on the old prompt? Close Ladd and replace the EXEs you use by hand this time. Keep your `backups` folder.

## [1.3.0](https://github.com/glemdal/Ladd/releases/tag/v1.3.0) / The supporting cast gets an episode

- **Meter** now follows the first mouse you move, even if it's from another brand. Give it four seconds of quick circles. Restart Meter to switch mice.
- **Settings** can ask the original PRO X SUPERLIGHT and compatible HID++ devices on slot 1 for DPI and Hz. Hit **Reload** for a fresh reading. Firmware varies and I still need to verify the numbers on hardware. Only the supported Superlight 2 setup can edit profiles.

## [1.2.1](https://github.com/glemdal/Ladd/releases/tag/v1.2.1) / One mouse, six copies

A friend plugged in one Superlight and got six identical rows. Impressive, but I think one will do.

Ladd now checks a single slot on the wired original PRO X SUPERLIGHT (046D:C094) and shortens “PRO X Wireless” to “Superlight”. Receivers still get all six slots. Settings and Meter work as before.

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
