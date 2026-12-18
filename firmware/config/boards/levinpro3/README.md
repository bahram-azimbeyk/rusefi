# Levin Pro 3.x (3.0)

Eight injector and eight ignition outputs. VSS uses PB4, Analog In 2 uses PC4 and Analog In 4 uses PC5. Knock channels use PC3 and PC0. SD uses SPI3 on PC10/PC11/PC12 with CS on PD2.

Build with `./build-levin.ps1 -Board levinpro3 -Mode uart` for native USB and CH340/Bluetooth. Select `-Mode native` for USB only. Use the INI in the matching bundle.
