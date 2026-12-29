# Artemis PS3

[![Downloads][img_downloads]][artemis_downloads] [![Release][img_latest]][artemis_latest] [![License][img_license]][app_license]
[![Build package](https://github.com/bucanero/ArtemisPS3/actions/workflows/build.yml/badge.svg)](https://github.com/bucanero/ArtemisPS3/actions/workflows/build.yml)
![PS3](https://img.shields.io/badge/-PS3-003791?style=flat&logo=PlayStation)
[![Twitter](https://img.shields.io/twitter/follow/dparrino?label=Follow)](https://x.com/dparrino)
[![Ask DeepWiki](https://img.shields.io/badge/Ask-DeepWiki-blue)](https://deepwiki.com/bucanero/ArtemisPS3)

An Open Source PlayStation 3 Hacking System created under the [Project Artemis initiative](http://www.gamehacking.org/artemis).

Notes
-----------
This is a fork of [Dnawrkshp](https://github.com/Dnawrkshp/)'s [ArtemisPS3](https://github.com/Dnawrkshp/ArtemisPS3), that includes the following network features:

 - **Online Cheat Database:** access to the latest cheats for over +2000 games online.
 - **Local Database Update:** download and update your local cheat database with the latest codes.

It also comes with a new Artemis plugin, rewritten for the [PSL1GHT](https://github.com/ps3dev/PSL1GHT) SDK:

 - **In-game cheat menu:** open the XMB in game (PS button) and pick **Artemis** in the Game column, or press **L1+R1**. The menu is drawn
   with the XMB's own widgets. From it you can attach to the game or detach, and switch each
   cheat between `OFF`, `ON` (written once) and `CONST` (written every 100 ms).
 - **Cheat restore:** turning a cheat `OFF` while attached puts the game's own values back.
 - **Cheat files in game:** besides the codes picked in the GUI, the menu can load any of the
   cheat files for the running game.
 - **Trophies:** a Trophies tab in the menu lists the running game's trophies and their state, and can
   unlock a trophy. A small agent (`artemis_trophy.sprx`) is loaded into the game for this.
 - **Settings:** the GUI's options are saved as save data, so each PS3 user keeps their own.
 - **Themes:** change the images and the text color of the app, and pick a theme in the Options. See [GUI themes](./docs/THEMES.md).

See [the menu notes](ArtemisPS3-PRX/MENU.md) for details on the menu and its Trophies tab.

Download
----------
Get a `.pkg` installer for the [latest version here][artemis_latest].

See the [changelog](./CHANGELOG.md) for what is new in each version.

How To Use
----------
Please refer to the [Installation](./docs/INSTALLATION.md) file for installation and use instructions.

Submitting cheat codes
----------

To share new games and cheat codes with the community:

 1. Fork the repository and add your changes to [this folder](https://github.com/bucanero/ArtemisPS3/tree/master/docs/codes).
 2. Submit a pull request so the updated cheats are available to every Artemis user.

Screenshots
----------
### App

![main](./docs/screenshots/main.png "Main Menu")

<details>
<summary>Screenshots Gallery (Click to Expand)</summary>

![games](./docs/screenshots/games.png "Games List")
![cheats](./docs/screenshots/cheats.png "Cheats List")
![options](./docs/screenshots/options.png "Options")
![about](./docs/screenshots/about.png "About")

</details>

### Plugin

![plugin-cheats](./docs/screenshots/plugin-cheats.png "Cheat menu")

<details>
<summary>Screenshots Gallery (Click to Expand)</summary>

![plugin-xmb](./docs/screenshots/plugin-xmb.png "Artemis folder in the XMB")
![plugin-finder](./docs/screenshots/plugin-finder.png "Finder tab")
![plugin-about](./docs/screenshots/plugin-about.png "About tab")

</details>

Status
-------

- [X] Load artemis_ps3.sprx into VSH
- [X] Access codes from an online database
- [X] Access user codes
- [x] Allow for users to enter their own codes from Artemis
- [X] Sorts codes and games alphabetically
- [X] In-game cheat menu (XMB, L1+R1)
- [X] Restore the game's values when a cheat is turned off
- [X] Load cheat files for the running game from the menu
- [X] Trophy list and unlocker
- [X] Cheat finder: search the running game's memory


Credits
-------

    Lazy Bastard    -   Project Founder
    Berion          -   GUI Graphic Designer
    Dnawrkshp       -   Creator of ArtemisPS3-GUI and ArtemisPS3-PRX
    NzV             -   PS3MAPI (on which Artemis is dependant upon)
    PS2Dragon       -   Artemis Logo
    Bucanero        -   Network code, PSL1GHT plugin, in-game menu, trophy unlocker
	

License
-------

ArtemisPS3 is under the [MIT License](LICENSE), except the PSL1GHT plugin in
[ArtemisPS3-PRX](ArtemisPS3-PRX) (XMB menu, cheats and trophy unlocker), which
is under the [GPL-3.0-or-later](ArtemisPS3-PRX/LICENSE); see
[its README](ArtemisPS3-PRX/README.md#license).

Dependencies
------------

    ArtemisPS3-GUI    -   PSL1GHT SDK, tiny3d, spu_soundlib, dbglogger, ps3mapi-lib
    ArtemisPS3-PRX    -   PSL1GHT SDK with PRX support (libvsh, libsystrophy), ps3mapi-lib

All of these except [ps3mapi-lib](https://github.com/bucanero/ps3mapi-lib) come with the
[ps3dev](https://github.com/ps3dev/ps3dev) SDK; the plugin needs the nightly of 2026-12-18
or later. The original Cell SDK plugin can still be built with `ArtemisPS3-PRX/Makefile.cellsdk`.

Compiling
-------

With `PS3DEV` and `PSL1GHT` set, and ps3mapi-lib installed:

    ArtemisPS3-PRX
      make            -   the plugin (out/artemis_ps3.sprx) and the trophy agent
                          (agent/out/artemis_trophy.sprx)
      make test       -   the cheat engine's tests, on the host computer
    ArtemisPS3-GUI
      make            -   the app (ArtemisPS3-GUI.self)
      make createzip  -   the cheat database (cheatdb.zip) from docs/codes
      make pkg        -   the installer package, with the plugin and the agent

[.github/workflows/build.yml](.github/workflows/build.yml) builds the package the same way.

[artemis_downloads]: https://github.com/bucanero/ArtemisPS3/releases
[artemis_latest]: https://github.com/bucanero/ArtemisPS3/releases/latest
[img_downloads]: https://img.shields.io/github/downloads/bucanero/ArtemisPS3/total.svg?maxAge=3600
[img_latest]: https://img.shields.io/github/release/bucanero/ArtemisPS3.svg?maxAge=3600
[app_license]: https://github.com/bucanero/ArtemisPS3/blob/master/LICENSE
[img_license]: https://img.shields.io/github/license/bucanero/ArtemisPS3.svg?maxAge=2592000
