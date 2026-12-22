# PSP System Button Remapper

Use a shortcut when a PSP system button is hard to reach or no longer responds. For example, hold HOME and tap Up to raise the volume. Each shortcut sends one short press. **All shortcuts are off by default.**

**Updating?** Replace only `SystemButtonRemapper.prx` and restart. Keep your existing INI to save your shortcuts and logging preference.

Extract the plugin ZIP. It contains `SystemButtonRemapper.prx` and `SystemButtonRemapper.ini` in `seplugins`. The source ZIP is for building the plugin yourself.

## Choose your shortcuts

Open `SystemButtonRemapper.ini` in a text editor. Remove the `#` from the shortcuts you want or add your own. For example, to control the volume with the D-pad, use these lines.

```ini
HOME + UP = VOLUP
HOME + DOWN = VOLDOWN
```

Use two or three different buttons on the left and one system button on the right. Names ignore capitalization.

| Buttons you can press | Names to use | Can also be sent |
| --- | --- | --- |
| HOME or PS button | `HOME` or `PS` | Yes |
| Volume up and down | `VOLUP`, `VOLDOWN` | Yes |
| Screen brightness and music note | `SCREEN`, `NOTE` | Yes |
| Start and Select | `START`, `SELECT` | Yes |
| D-pad | `UP`, `DOWN`, `LEFT`, `RIGHT` | No |
| Shoulder buttons | `L`, `R` or `LTRIGGER`, `RTRIGGER` | No |
| Face buttons | `TRIANGLE`, `CIRCLE`, `CROSS`, `SQUARE` | No |

Other examples include `L + R + TRIANGLE = SCREEN` and `START + SELECT = HOME`. On a PSP Street, `VOLUP + VOLDOWN = NOTE` can supply the missing music note button. ARK's mute shortcut uses the same volume buttons, so choose a different combination or turn off that shortcut in ARK.

**The original buttons still work.** A game or menu may also respond to the buttons you press. Avoid combinations you already use. This plugin adds shortcuts. It cannot silence a stuck button or reproduce a long press.

## Install

For PSP-1000, 2000, 3000, Go and Street with 6.60 or 6.61 custom firmware. Start with the home menu (XMB). Button behavior can vary by model, firmware, game and other plugins.

1. Back up your plugin list and settings. Copy `SystemButtonRemapper.prx` and your edited `SystemButtonRemapper.ini` into `seplugins` on your Memory Stick or Go internal storage.
2. Enable `SystemButtonRemapper.prx` once in each mode you want. Keep your other plugins in place.
3. Restart the PSP. Allow a few seconds, release all buttons, then try a shortcut. You can keep HOME held and tap Up repeatedly for separate volume steps. Holding both buttons sends just one press. HOLD blocks shortcuts. Release all buttons after unlocking. Restart after editing the INI.

### ARK

Add this line to `seplugins/PLUGINS.TXT` for the home menu.

```text
vsh, ms0:/seplugins/SystemButtonRemapper.prx, on
```

Use `always` in place of `vsh` to include games and PS1 games, or choose individual modes in the plugin manager.

### PRO

Add this line to `seplugins/vsh.txt` for the home menu. Use the same line in `game.txt` for PSP games or `pops.txt` for PS1 games if wanted.

```text
ms0:/seplugins/SystemButtonRemapper.prx 1
```

### PSP Go

For internal storage, use the following home menu entry in the appropriate list.

**ARK** in `ef0:/seplugins/PLUGINS.TXT`

```text
vsh, ef0:/seplugins/SystemButtonRemapper.prx, on
```

**PRO** in `ef0:/seplugins/vsh.txt`

```text
ef0:/seplugins/SystemButtonRemapper.prx 1
```

One settings file is enough. If you need the plugin on both drives, keep the same folder path. Both copies prefer the internal INI. A card-only INI works when the card is inserted. Leave the sample INI off internal storage if you want to use your card settings.

## If a shortcut doesn't work

- Check that the shortcut line has no `#` at the start. The plugin reads up to 16 shortcuts in a 4 KB plain text file. Save as UTF-8.
- Keep the output button out of its own combination. Don't use duplicate combinations or put every button of one shortcut inside another. For example, choose either `L + R` or `L + R + UP`. Invalid settings disable the shortcuts until you fix the file and restart.
- Leave `model=all` for any PSP. To limit an entire file to one model on a shared card, choose `1000`, `2000`, `3000`, `go` or `street` instead of `all`.
- A button that stays pressed can block shortcuts that use it, even when it’s the button you want to send. Other shortcuts still work.
- New installs use `logging=2` to record problems only. For more detail, set `logging=1`, restart, wait a few seconds and try the shortcut. Look for `SystemButtonRemapper.log` next to the INI. Use `logging=0` to turn logging off. Restart after changing this setting.
- `still held SELECT` means the PSP kept reporting SELECT as pressed. `controller read failed` means the plugin couldn’t read the buttons. `sent SELECT` means it sent the press, though a game or menu can still ignore it. The log stops at 8 KB.

To turn it off, disable `SystemButtonRemapper.prx` in your plugin list and restart.
