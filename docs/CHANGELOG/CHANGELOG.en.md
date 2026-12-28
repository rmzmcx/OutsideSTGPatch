# Changelog

- **Added CosmoDreamer v2.40 support and moved each game's integration into its own source file.** (`e5788ca`)

  Double-click `osp_loader.exe` in the CosmoDreamer folder to start the game with the patch. The trilingual menu lets you configure Flip Discard and Method B frame interpolation and view interpolation statistics. Each game keeps its own settings in `OutsideSTGPatch.ini` in its game folder.

  The games store input and motion data differently, so each integration handles scene detection and motion data separately. Both share the layer cache and presentation scheduler. CosmoDreamer has separate interpolation controls for the player and options, player shots, and enemy bullets. Menus and paused scenes retain the target presentation rate. Interpolation stops during replay fast-forward.

  Some special player attacks remain unsupported. Lasers have no dedicated handling yet.

- **Added Method B frame interpolation for Like Dreamer with separate controls for the player and options, player shots, and enemy bullets.** (`6a4f8f4`)

  To smooth motion on high-refresh-rate displays, Method B extrapolates positions from game input and object movement data. Game logic still runs at 60 fps. Extra frames redraw the visible dialogue text so letters appear at the original pace and sound effects play only once.

  The target follows the display refresh rate by default. You can also choose the highest whole multiple of 60 within that rate, specify a multiplier, set a fixed rate or turn interpolation off. For targets such as 144 fps, the patch distributes extra frames across several logic frames. Menus and pauses repeat the full image. Replay fast-forward skips extra frames.

  Enable “Show interpolation status” in Config to see planned and actual extra frames and object counts for the previous logic frame in Info.

  Some special player attacks are still unsupported. Lasers have no dedicated interpolation yet.

- **Double-click the launcher to start Like Dreamer. The overlay loads fonts by language and uses the game’s cursor.** (`b72ab3d`)

  Double-click `osp_loader.exe` to start the game with the patch. You no longer need to edit the Steam launch options.

  To avoid loading several fonts at once, the overlay loads only the font for the current language and releases it when you switch languages. The game already displays a cursor, so the overlay no longer draws a second one.

  Steam must still be running when you launch the game.

- **Added a launcher, an in-game overlay and a Flip Discard option for Like Dreamer v2.20 (x64).** (`fbc736d`)

  When the launcher loads the patch, the game requests Flip Discard by default. To check whether it took effect, open the Info tab. It shows the active swap effect, presentation rate, resolution, buffer count and sync interval.

  Press Ctrl+Shift+O to change the shortcut, choose Simplified Chinese, English or Japanese, or turn off the startup notice. The patch saves settings to OutsideSTGPatch.ini in the game directory. Restart the game after changing Flip Discard or enabling or disabling the overlay.

  The patch does not yet support frame interpolation or other games.
