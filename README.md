<p align="center"><img src="assets/title.png" width="800" alt="PSP System Button Remapper"></p>

<p align="center"><img src="assets/ai-disclosure.png" width="800" alt="AI Disclosure"></p>

I used Codex, Claude and Mistral to help develop and document this plugin.

<p align="center"><img src="assets/summary.png" width="800" alt="Summary"></p>

Create shortcuts for PSP system buttons that are hard to reach, broken or missing.

**Example:** You can hold HOME and tap Up or Down to change the volume, or use START + SELECT as a HOME button.

**The original buttons still work.** Games and menus can also respond to them, so choose combinations you don’t normally use. Each shortcut sends one short press.

<p align="center"><a name="instructions"></a><img src="assets/instructions.png" width="800" alt="Instructions"></p>

1. [Download PSP System Button Remapper 2.0 RC4](https://github.com/Lolight2/PSPSystemButtonRemapper/releases/download/v2.0.0-rc4/PSP-System-Button-Remapper-2.0.0-rc4.zip) and unzip it. **Updating?** Replace only `SystemButtonRemapper.prx`, keep your settings and restart.
2. Open `seplugins/SystemButtonRemapper.ini` in a text editor. **All shortcuts are off by default.** Remove the `#` from the lines you want and save the file. For volume control, the two lines should look like this.

   ```ini
   HOME + UP = VOLUP
   HOME + DOWN = VOLDOWN
   ```

3. Copy `SystemButtonRemapper.prx` and your edited `SystemButtonRemapper.ini` into `seplugins` on your Memory Stick or PSP Go internal storage.
4. Enable `SystemButtonRemapper.prx` in your custom firmware’s plugin manager. Choose **VSH** for the home menu, **GAME** for PSP games and **POPS** for PS1 games. See the [ARK and PRO setup guide](GUIDE.md) for manual installation.
5. Restart your PSP, have fun!

[See all supported buttons and shortcut examples](GUIDE.md)

<p align="center"><img src="assets/compatibility.png" width="800" alt="Compatibility"></p>

Designed for **PSP-1000, 2000, 3000, Go and Street** running 6.60 or 6.61 custom firmware. Earlier versions were tested on PSP Street and PSP-3000. RC4 has been tested in simulation only.

On PSP Street, you can assign a shortcut to the missing music note button (`NOTE`). If you use ARK’s mute shortcut, avoid assigning both volume buttons together.

<p align="center"><img src="assets/license.png" width="800" alt="License"></p>

Released under the [MIT License](LICENSE).

<details>
<summary align="center"><img src="assets/technical-details.png" width="800" alt="Technical Details"></summary>

The [settings file](SystemButtonRemapper.ini) accepts up to 16 shortcuts. Combine two or three different buttons to send one system button press. Restart after editing the file. HOLD blocks shortcuts until you unlock the PSP and release the buttons.

A stuck button can still affect games and menus. Shortcuts that use it wait for it to be released. Other shortcuts keep working. On PSP Go, both plugin copies prefer the internal settings file. New installs log problems only.

[Settings, troubleshooting and removal](GUIDE.md) · [Build and test from source](BUILD.md)

</details>
