# Changelog

All notable changes to the `ArtemisPS3` project will be documented in this file.

Releases `r1` to `r5` are the original ones by [Dnawrkshp](https://github.com/Dnawrkshp/ArtemisPS3). Development continues in [this fork](https://github.com/bucanero/ArtemisPS3) since `r6.net`.

## [r7](https://github.com/bucanero/ArtemisPS3/releases/tag/r7) - 2027-01-01

### Added

* New Artemis plugin, rewritten for the open source [PSL1GHT](https://github.com/ps3dev/PSL1GHT) SDK
  - **Artemis** folder in the XMB's Game column, also in game (PS button): `Cheats`, `Cheat Finder`, `Trophy Unlocker` and `About`
  - Cheat menu drawn with the XMB's own widgets, with Cheats, Finder, Trophies and About tabs. It can also be opened with `L1 + R1` in the XMB
  - Attach to the game or detach from it, and switch each cheat between `OFF`, `ON` (written once) and `CONST` (written every 100 ms)
  - Turning a cheat `OFF` while attached restores the game's own values
  - Load any of the cheat files for the running game, without going back to the app
  - Find new cheats: search the running game's memory for a number, narrow it down, change it and save it as a cheat
  - List the running game's trophies, and unlock them
  - The Joker Select codes (code type 5) work without a separate plugin
* GUI themes: change the images and the text color of the app (see [GUI themes](./docs/THEMES.md))
  - New `Theme` option, applied at once
  - Includes a `dark` theme
* UTF-8 support in game names and cheat codes, with Japanese, Chinese and other characters (#73)
* Rename a cheat or edit its code lines in the app, for example to change its value. The changes are saved in a copy of the cheat list
* New `Enable Legacy Hotkeys` option (off by default): hold `START` in game to attach and `SELECT` to detach, as in older versions
* New `In-Game Start Notification` option (on by default): turn it off to skip the plugin's message when a game starts

### Changed

* The app uses the full screen
* The options are grouped by app and plugin
* Settings are stored as PS3 save data, so each user has their own. The settings of older versions are not carried over
* The `Plugin Version` option is now `Use Artemis Cheat Plugin`. Turn it off to use the cheats with webMAN MOD
* HTTPS connections use mbedTLS instead of polarSSL
* The Artemis plugin is now licensed under the GPLv3

### Fixed

* Fixed black boxes around text and icons when switching between menu screens
* Fixed cheat codes with option tags of different lengths, and with long lines
* Fixed the first option of the cheats with options: its code line was left out
* Fixed crashes when many or long cheats are enabled, and with some cheat comments
* Fixed code lines left out when they end with a space, or with a space and a comment
* Fixed cheats missing from the plugin's list, or listed as "#", after a heading or a repeated `#`
* Fixed several bugs of the original code engine in the plugin
  - Memory overflows with long values and lines
  - Float write (type 2) didn't write the 4 bytes of the value
  - Copy/paste (type A) didn't copy the requested size
  - Condensed write (type 4) increased 1-byte values in the wrong byte
  - Find/replace (type B) ignored patterns shorter than 4 bytes, and miscounted the replacement limit

### Removed

* Removed the `Horizontal Margin` and `Vertical Margin` options
* Removed the alternative `Joker Select` plugin

### Misc

* Updated the offline cheat database (2,539 cheat files)
  - Merged codes from [RPCS3toArtemisPatches](https://github.com/DoSpamu/RPCS3toArtemisPatches) (#109)
  - Added cheats for Jak and Daxter (#106) and Ace Combat Infinity (#116)
  - Fixed invalid codes, hidden characters and wrong title IDs in many files (#118)
  - Fixed typos that stopped about 40 cheats from working, and cleaned up the file format (131 files)
* New `tools/check_codes.py` script to check the cheat files
* The package is built with the ps3dev GCC 13 toolchain

---

## [r6.4](https://github.com/bucanero/ArtemisPS3/releases/tag/r6.4) - 2025-02-23

### Added

* Upgraded networking code to use the cURL library + polarSSL (HTTPS support with TLS 1.2)
* Added a webMAN MOD plugin option (it doesn't load the Artemis plugin, and relies on webMAN MOD)
* Create the application folders if needed

### Fixed

* Fixed a crash when sorting `.ncl` cheat files with invalid codes

### Removed

* Removed the `mod/Haxxxen` plugin

### Misc

* Updated the offline cheat database with the latest codes
* Removed illegal characters from `.ncl` cheat files
* The package is built with GitHub Actions

---

## [r6.3](https://github.com/bucanero/ArtemisPS3/releases/tag/r6.3) - 2022-02-04

### Added

* Added the alternative `Joker Select` plugin, with support for code type 5 (#22)

### Fixed

* Fixed the online database URL (#48)

### Misc

* Updated the offline cheat database with the latest codes

---

## [r6.2](https://github.com/bucanero/ArtemisPS3/releases/tag/r6.2) - 2020-12-31

### Added

* Analog stick support
* Plugin management with PS3MAPI
  - Detects if an internal or external plugin is loaded
  - An external plugin can be loaded with `boot_plugins.txt`, webMAN MOD, etc.
* Added a filter for the installed games (`TRIANGLE` on the game lists)

### Changed

* The original `Artemis r5` plugin is the default one
* Faster sorting of the game lists

### Removed

* Removed the MAMBA/PRX Loader

### Misc

* New and updated cheat codes
* Added the MIT license

---

## [r6.1](https://github.com/bucanero/ArtemisPS3/releases/tag/r6.1) - 2020-04-12

### Added

* Install the local cheat database on first run
* New version check and auto-update
* New `Clear Local Cache` option
* New `Plugin Version` option (r6/CFW or r5/HEN)
* New loading screen transitions
* Go back to the main menu from the Cheats screen by pressing `START`
* Jump to the previous or next letter in the game lists with `L2`/`R2`

### Fixed

* Improved game list parsing (detects title IDs and versions)

---

## [r6.net](https://github.com/bucanero/ArtemisPS3/releases/tag/r6.net) - 2020-01-05

First release of this fork.

### Added

* **Online Cheat Database**: online access to the latest cheats for over 2,300 games
* **Local Database Update**: download and update the local cheat database with the latest codes
* Use `L1`/`R1` to browse the game lists faster
* Ask for confirmation when unloading the plugin (`SQUARE` on the main menu)
* Exit to the XMB without changes (`CIRCLE` on the main menu)

### Changed

* Updated to [MAMBA PRX Loader 4.84.2](https://github.com/nekromantos77/MAMBA_PRX_Loader)
* Updated the Artemis plugin to the [vr5 version](https://store.brewology.com/ahomebrew.php?brewid=291) by @haxxxen

---

## [r5](https://github.com/bucanero/ArtemisPS3/releases/tag/r5) - 2016-07-13

### Added

* Added support for 4.76 CEX/DEX and 4.78 CEX/DEX (thanks to @Ps3itaTeam)

### Misc

* Updated the code database to Bungholio's April 28th, 2016 update

---

## [r4](https://github.com/bucanero/ArtemisPS3/releases/tag/r4) - 2015-11-30

### Added

* Added vertical and horizontal margin settings, to fit the screen
* Added button icons to the font
* Compatible `.ncl` file names are shown in columns (name, version and title ID)
* Detects if the Artemis plugin is already loaded

### Changed

* Smaller font size
* The plugin uses less memory (64 KB)
* The plugin checks the turn off flag

### Fixed

* Corrected the alpha blending
* Fixed a few typos in the cheat files

---

## [r3](https://github.com/bucanero/ArtemisPS3/releases/tag/r3) - 2015-11-26

### Added

* The plugin can be unloaded

### Changed

* The plugin uses a memory container instead of `malloc`
* Updated MAMBA (4.60D, 4.70D, 4.75, 4.75D, 4.76, 4.76D)

### Fixed

* Fixed a crash in the plugin at the end of the code list
* The plugin is loaded correctly on Start

---

## [r2](https://github.com/bucanero/ArtemisPS3/releases/tag/r2) - 2015-06-06

### Added

* Added a prebuilt cheat list to the package (over 1,000 files)
* Added Berion's new GUI (incomplete)
* Added support for CFW with Cobra and PS3MAPI (thanks to @NzV)
* Added support for 4.75 CEX (thanks to @NzV and @aldostools)

### Changed

* The attach button is now `START` instead of `L3 + R3`
* Somewhat faster loading of the cheats
* Updated MAMBA, and improved the plugin loading when it is already running (thanks to @NzV)

### Fixed

* Fixed Start crashing the PS3
* Fixed Artemis unloading itself when a game is exited
* Fixed the notification popup not being displayed

---

## [r1](https://github.com/bucanero/ArtemisPS3/releases/tag/r1) - 2015-05-25

First public release by Dnawrkshp.

### Added

* Pick cheat codes from `.ncl` files, on the HDD or on a USB drive (`USERLIST` folder)
* Artemis plugin that writes the codes to the running game (NetCheat code types 0, 1, 2, 4, 6, A, B, D, E and F)
* Installs the MAMBA and PS3MAPI payload if needed, on CFW 3.55 to 4.70
* Codes and games sorted alphabetically
