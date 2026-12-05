# neirabtprinter-cc3551e

Neira Bluetooth printer firmware, being ported from the MKL82 to the TI CC3551E.

## Layout

- The repository root is the folder to open in the IDE.
- The CCStudio project is one level down, in `neirabtprinter-cc3551e/`. Keep it there: CCStudio expects the opened folder to be the parent of its projects.

## Toolchain

| Component | Version |
|---|---|
| SimpleLink Wi-Fi SDK | 10.30.00.18 |
| SimpleLink Wi-Fi Toolbox | 4.3.23 |
| SysConfig | 1.29.2 |
| TI Arm Clang, Debug configuration | 4.0.4 LTS |
| TI Arm Clang, Release configuration | 5.1.1 LTS |

## Rules

- Change `.syscfg` files only through SysConfig, never by editing the text.
- Treat the TI SDK as read-only.
- Build through CCStudio, not by calling `make` directly.
- `Debug/` and `Release/` are build output and are not committed.
