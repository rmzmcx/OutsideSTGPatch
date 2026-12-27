# Changelog

- **Double-click the launcher to start Like Dreamer. The overlay loads fonts by language and uses the game’s cursor.** (`b72ab3d`)

  Double-click `osp_loader.exe` to start the game with the patch. You no longer need to edit the Steam launch options.

  To avoid loading several fonts at once, the overlay loads only the font for the current language and releases it when you switch languages. The game already displays a cursor, so the overlay no longer draws a second one.

  Steam must still be running when you launch the game.

- **Added a launcher, an in-game overlay and a Flip Discard option for Like Dreamer v2.20 (x64).** (`fbc736d`)

  When the launcher loads the patch, the game requests Flip Discard by default. To check whether it took effect, open the Info tab. It shows the active swap effect, presentation rate, resolution, buffer count and sync interval.

  Press Ctrl+Shift+O to change the shortcut, choose Simplified Chinese, English or Japanese, or turn off the startup notice. The patch saves settings to OutsideSTGPatch.ini in the game directory. Restart the game after changing Flip Discard or enabling or disabling the overlay.

  The patch does not yet support frame interpolation or other games.
