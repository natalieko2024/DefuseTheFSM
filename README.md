# E155 Final Project
# Natalie Ko and Rai Wandeler

This repository includes code to implement the DefuseTheFSM game on the Lattice iCE40UP5K FPGA and STM32L432KC MCU.

All MCU code is stored under [mcu](./mcu/), with the main code loop under [src](./mcu/src/), and all libraries under [lib](./mcu/lib/). Additional files within this folder are necessary to open the project in SEGGER Embedded Studio.

All FPGA code is stored under [fpga](./fpga/), with the flashed files under [src](./fpga/src/) and the simulation files under [sim](./fpga/sim/). Additional files within this folder are necessary to open the project in Lattice Radiant.

Additional folders include:
- [sprites](./sprites/), where .BIN files of display sprites are stored for reference. These were only used when the SD card was functioning and is not in the final design.
- [KiCAD](./KiCAD/), where files for a KiCAD project outlining our full schematic is stored.
- [CAD](./CAD/), where some of the CAD files are stored. Some of them (ex. OpenSCAD file for parametrized whistles) are not in here because we forgot to save them.