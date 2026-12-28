**vibe coding & slop code disclaimer** — This project relies heavily on AI-assisted coding. Some code may be redundant, incomplete, or insufficiently tested. If you run into a problem, please [open an issue](https://github.com/rmzmcx/OutsideSTGPatch/issues) with your game version, patch settings, and steps to reproduce it.

[简体中文](README.md) | English | [日本語](README.ja.md)

# OutsideSTGPatch

OutsideSTGPatch is a high-refresh-rate patch for bullet hell games by Outside. It can enable Flip Discard and use game input and object motion data to predict positions between frames. This makes the player, options, and bullets move more smoothly while preserving the game's logic frame rate.

## Supported games

| Game | Supported version (Steam x64) | Flip Discard | Method B interpolation | In-game settings | Presentation rate display |
| --- | --- | :---: | :---: | :---: | :---: |
| Like Dreamer | v2.20 | ✅ | ✅ | ✅ | ✅ |
| CosmoDreamer | v2.40 | ✅ | ✅ | ✅ | ✅ |

## How to use

Download and extract the patch from [Releases](https://github.com/rmzmcx/OutsideSTGPatch/releases). Make sure Steam is running before you start the game.

- To use the patch
  - Place the patch files in the game's root folder.
  - Double-click `osp_loader.exe` to start the game. To launch directly from Steam instead, right-click the game in your Steam Library, go to **Properties → General → Launch Options**, and enter `"C:\Full\Path\To\Game\osp_loader.exe" %command%`.

Place `osp_loader.exe` and `OutsideSTGPatch.dll` next to the game's executable. In the Steam launch option, replace `C:\Full\Path\To\Game` with the actual game folder. Keep the double quotes and `%command%`.

## In-game settings

Press `Ctrl + Shift + O` to open or close the panel. In **Keys**, you can change the hotkey and switch between Simplified Chinese, English, and Japanese. Each game saves its settings in `OutsideSTGPatch.ini` in its root folder.

- **Frame interpolation** follows the display refresh rate by default. You can also select Whole, Multiplier, Fixed FPS, or Off. The player and options, player shots, and enemy bullets have separate switches.
- **Presentation rate** is available in **Info**. For a persistent readout, enable **Show present rate at bottom left** in **Config**.
- **Flip Discard** is on by default. Restart the game after changing this setting or enabling or disabling the in-game panel.
