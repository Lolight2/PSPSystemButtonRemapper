# PSP System Button Remapper

Use a shortcut when a PSP system button is hard to reach or no longer responds. For example, hold HOME and tap Up to raise the volume. Each shortcut sends one short press. **All shortcuts are off by default.**

**Updating?** Replace only `SystemButtonRemapper.prx` and restart. Keep your existing INI to save your shortcuts and logging preference.

Extract the plugin ZIP. It contains `SystemButtonRemapper.prx` and `SystemButtonRemapper.ini` in `seplugins`. The source ZIP is for building the plugin yourself.

## Choose your shortcuts

Open `SystemButtonRemapper.ini` in a text editor. Remove the `#` from a shortcut to enable it, or add your own line. Use one, two or three different buttons on the left and one system button on the right. Names ignore capitalization.

Put shared shortcuts under `[ALL]`. Each section runs only where your custom firmware loads the plugin. This example keeps L + R free in games and adds Start and Select to the brightness and music note buttons.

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

| Section | Where the shortcuts work |
| --- | --- |
| `[ALL]` | Every enabled mode. Existing shortcuts before the first section also work here. |
| `[VSH]` or `[XMB]` | Home menu |
| `[GAME]` | PSP games and homebrew |
| `[POPS]` | PS1 games |

You can keep your old INI unchanged. For different actions on the same button, put one mapping in each mode you want. Shared shortcuts stay active alongside the mode's shortcuts. Keep `model` and `logging` at the top of the file. Each setting applies to every section.

**The original buttons still work.** For example, `SCREEN = START` can also change the brightness. The music note button can still affect audio. Games and menus can respond to the buttons you press. A shortcut adds one short press and cannot silence a stuck button or reproduce a long press.

### Button names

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

On ARK, `L + R = SELECT` can open the VSH menu even when another button is down. Keep it in `[VSH]` and use it on the idle home menu. Avoid pressing both triggers during USB transfers or in dialogs.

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

For all four sections in the example, replace `vsh` with `always` on that same line. Alternatively, enable the modes you want in the plugin manager. A single INI works across all modes.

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

- Check that the line has no `#` at the start and the plugin is enabled for that mode. Save the INI as UTF-8, up to 4 KB. Each mode can use up to 16 shortcuts including shared ones.
- Use a different output from the buttons you press. Within a mode, each shortcut must be unique. For example, `L = START` and `L + R = SELECT` conflict, even if one is under `[ALL]`. You can put them in separate modes such as `[GAME]` and `[VSH]`.
- An invalid section, conflict or other settings error anywhere in the file disables all shortcuts. Fix the file and restart.
- Leave `model=all` for any PSP. To limit an entire file to one model on a shared card, choose `1000`, `2000`, `3000`, `go` or `street` instead of `all`.
- A button that stays pressed can block shortcuts that use it, even when it’s the button you want to send. Other shortcuts still work.
- New installs use `logging=2` to record problems only. For more detail, set `logging=1`, restart, wait a few seconds and try the shortcut. Look for `SystemButtonRemapper.log` next to the INI. Use `logging=0` to turn logging off. Restart after changing this setting.
- `still held SELECT` means the PSP kept reporting SELECT as pressed. `controller read failed` means the plugin couldn’t read the buttons. `sent SELECT` means it sent the press, though a game or menu can still ignore it. The log stops at 8 KB.

To turn it off, disable `SystemButtonRemapper.prx` in your plugin list and restart.
