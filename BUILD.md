# Building PSP System Button Remapper

Use Linux or WSL with Bash, Make and PSPDEV including PSPSDK and the SystemControl kernel library. Set `PSPDEV` to your toolchain directory.

```sh
bash tests/build.sh
```

The plugin is written to `.build/latest/psp/SystemButtonRemapper.prx`. Pair it with `SystemButtonRemapper.ini` from the repository root.

## Tests

Use a host C compiler with AddressSanitizer and UndefinedBehaviorSanitizer, plus Python 3 with Unicorn installed. Set `PYTHON` to your virtual environment’s interpreter if needed.

```sh
bash tests/verify.sh
```

This runs the shortcut logic tests, builds the plugin and exercises the ELF and PRX in simulation. Testing button behavior in menus and games still requires a PSP.
