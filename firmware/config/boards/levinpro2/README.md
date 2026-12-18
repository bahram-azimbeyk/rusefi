# Levin Pro 2.x (2.3)

Eight injector and eight ignition outputs. VSS uses PB6 and Analog In 2 uses PC0. SD uses SPI3 on PC10/PC11/PC12 with CS on PD2.

Build with `./build-levin.ps1 -Board levinpro2 -Mode uart` for native USB and CH340/Bluetooth. Select `-Mode native` for USB only. Use the INI in the matching bundle.
