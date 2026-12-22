<p align="center"><img src="assets/title.png" width="800" alt="PSP System Button Remapper"></p>

<p align="center"><img src="assets/ai-disclosure.png" width="800" alt="AI Disclosure"></p>

I used Codex, Claude and Mistral to help develop and document this plugin.

<p align="center"><img src="assets/summary.png" width="800" alt="Summary"></p>

Create shortcuts for PSP system buttons that are hard to reach, broken or missing.

You can hold HOME and tap Up or Down to change the volume. You can also use L + R for SELECT on the home menu and keep both triggers free in games.

**The original buttons still work.** Each shortcut adds one short press. Using the brightness button for START can still change brightness.

<p align="center"><a name="instructions"></a><img src="assets/instructions.png" width="800" alt="Instructions"></p>

1. [Download PSP System Button Remapper 2.0 RC5](https://github.com/Lolight2/PSPSystemButtonRemapper/releases/download/v2.0.0-rc5/PSP-System-Button-Remapper-2.0.0-rc5.zip) and unzip it. **Updating?** Replace only `SystemButtonRemapper.prx`, keep your settings and restart.
2. Open `seplugins/SystemButtonRemapper.ini` in a text editor. **All shortcuts are off by default.** Remove the `#` from the lines you want or add your own. For example, this setup shares volume shortcuts across modes and gives PSP and PS1 games new ways to press START and SELECT.

   ```ini
   [ALL]
   HOME + UP = VOLUP
   HOME + DOWN = VOLDOWN

   [VSH]
   L + R = SELECT

   [GAME]
   SCREEN = START
   NOTE = SELECT

   [POPS]
   SCREEN = START
   NOTE = SELECT
   ```

3. Copy `SystemButtonRemapper.prx` and your edited `SystemButtonRemapper.ini` into `seplugins` on your Memory Stick or PSP Go internal storage.
4. **On ARK**, add or edit the remapper entry in `seplugins/PLUGINS.TXT`. This line enables shortcuts on the home menu, in PSP games and in PS1 games. For PSP Go internal storage, use `ef0:` instead of `ms0:`.

   ```text
   always, ms0:/seplugins/SystemButtonRemapper.prx, on
   ```

   **Shortcuts work on the home menu but not in games?** Change `vsh` to `always` in the existing remapper entry. `vsh` loads the plugin only on the home menu, even if your INI uses `[ALL]`.

   **On PRO**, enable the plugin in **VSH** for the home menu, **GAME** for PSP games and **POPS** for PS1 games. See the [ARK and PRO setup guide](GUIDE.md) for manual installation.
5. Restart your PSP, have fun!

[See all supported buttons and shortcut examples](GUIDE.md)

<p align="center"><img src="assets/compatibility.png" width="800" alt="Compatibility"></p>

Designed for **PSP-1000, 2000, 3000, Go and Street** running 6.60 or 6.61 custom firmware. Earlier versions were tested on PSP Street and PSP-3000. A PSP-2000 user reported that RC5 worked on ARK after changing `vsh` to `always`.

On PSP Street, you can assign a shortcut to the missing music note button (`NOTE`). If you use ARK’s mute shortcut, avoid assigning both volume buttons together.

<p align="center"><img src="assets/license.png" width="800" alt="License"></p>

[GNU GPLv3](LICENSE) (GPL-3.0-only). You can use, modify and share the software, including commercially. Distributed modified versions must also provide their source under the GPL.

Earlier releases retain the license they shipped with.

Copyright (c) 2026 PSPSystemButtonRemapper contributors.

<details>
<summary align="center"><img src="assets/technical-details.png" width="800" alt="Technical Details"></summary>

Use one, two or three input buttons in the [settings file](SystemButtonRemapper.ini). Each mode allows up to 16 shortcuts, including shared ones. Shortcuts before the first section work like `[ALL]`. The home menu also accepts the section name `[XMB]`. Restart after editing the file. HOLD blocks shortcuts until you unlock the PSP and release the buttons.

A stuck button can still affect games and menus. Shortcuts that use it wait for it to be released. Other shortcuts keep working. On PSP Go, both plugin copies prefer the internal settings file. New installs log problems only.

[Settings, troubleshooting and removal](GUIDE.md) · [Build and test from source](BUILD.md)

</details>
