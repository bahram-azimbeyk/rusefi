# Levin development checkout

This repository is based on official rusEFI release_20260812, commit
`a6d6d77b8876b5941c2ec12da8b28a00b9d7b538`. Do not silently rebase onto master.
The branch is `feature/levin-release-20260812` in bahram-azimbeyk/rusefi.

## Hardware variants

| Target | Hardware | Injector / ignition outputs | SD bus | VSS |
| --- | --- | --- | --- | --- |
| levinlite2 | Lite 2.x, mapping from 2.43 | 4 / 4 | SPI1 PB3/PB4/PB5, CS PD2 | PB6 |
| levinpro2 | Pro 2.x, mapping from 2.3 | 8 / 8 | SPI3 PC10/PC11/PC12, CS PD2 | PB6 |
| levinpro3 | Pro 3.x, mapping from 3.0 KiCad | 8 / 8 | SPI3 PC10/PC11/PC12, CS PD2 | PB4 |

Pro 2.x exposes Analog In 2 on PC0 and has no dedicated knock inputs.
Pro 3.x exposes Analog In 2 on PC4, Analog In 4 on PC5, and
dedicated knock inputs on PC3/PC0. Its second CAN bus uses PB5 RX / PB6 TX.
Internal SD, CAN and stepper wiring is fixed. External channels are configurable.
Labels use simple names such as GROUND SWITCH 1 and PWM OUT 1.
Golf is a hardware reference only.

## Build on this Windows workstation

```powershell
.\build-levin.ps1 -Board levinlite2 -Mode uart
.\build-levin.ps1 -Board levinpro2 -Mode uart
.\build-levin.ps1 -Board levinpro3 -Mode uart
```

The default target is Pro 2.x. Use `-Mode native` for native USB tuning.
The `uart` mode enables CH340/Bluetooth at 115200 baud as well as native USB.
OpenBLT updating uses native USB in both modes.

Packages are in `artifacts/<target>-<mode>-20260812.zip`.
Each includes the console, matching INI, full binary and update SREC.
The full binary starts at 0x08000000. Use the INI from the same package.
The three UART packages were compiled and checked for CRC, image consistency,
flash vectors, INI signature, pin lists and runtime transport presence.
Hardware operation awaits testing on each board.

The checkout has its own `.git` directory; it is not a linked worktree. Build tools
may be shared with the sibling `rusefi` directory; explicit paths are accepted by
the PowerShell helper. The previous hidden worktree is retained as a backup.
Generated files, local build tools and binaries must not be committed. Keep source
changes separate from engine-specific tunes. Hardware execution is not verified
by compilation or host unit tests.
