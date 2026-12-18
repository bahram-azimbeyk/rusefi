# Levin Lite 2.x (2.43)

Four injector and four ignition outputs. SD uses SPI1 on PB3/PB4/PB5 with CS on PD2. VSS uses PB6.

Build with `./build-levin.ps1 -Board levinlite2 -Mode uart` for native USB and CH340/Bluetooth. Select `-Mode native` for USB only. Use the INI in the matching bundle.
