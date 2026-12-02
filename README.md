# Rreticle

An adaptive crosshair overlay designed to maximize visibility and minimize visual interference. It dynamically filters and inverts RGB values of individually selected pixels without interpolation.

## Get started

1. Design your crosshair at [rreticle.github.io](https://rreticle.github.io), then click **Download rreticle**.
2. Run `rreticle.exe`. Windows may warn you because the app isn't signed yet. Click **More info**, then **Run anyway**.
3. The crosshair you designed appears in the center of the screen, and the Rreticle icon appears in your system tray.

That's it. To change the crosshair, design one at [rreticle.github.io](https://rreticle.github.io), click **Copy config**, then double-click the tray icon (or right-click it and choose **Paste config**).

Click the tray icon to show or hide the crosshair. To close Rreticle, right-click the tray icon and choose **Exit**. To remove it completely, choose **Uninstall rreticle** instead; it deletes its settings and then the app itself.

## Hotkeys

Hotkeys are off by default. Right-click the tray icon and choose **Enable hotkeys**.

| Keys | Action |
|---|---|
| Ctrl+Alt+R | Crosshair on/off |
| Ctrl+Alt+F | Fill on/off |
| Ctrl+Alt+O | Outline on/off |
| Ctrl+Alt+C | Center dot on/off |
| Ctrl+Alt+Num+ / Num− | Bigger / smaller |

## Good to know

- Works in windowed and borderless fullscreen games. Exclusive fullscreen draws over it.
- Rreticle doesn't read or change any game, and it doesn't connect to the internet. Some games ban all third-party crosshairs, so check your game's rules first.
- The app is unsigned and hasn't been independently audited. The full source is in this repo.

Technical details, the preset format, and build instructions are in [TECHNICAL.md](TECHNICAL.md).
