# ArtemisPS3
An Open Source Playstation 3 Hacking System created under the [Project Artemis initiative](http://www.gamehacking.org/artemis)

ArtemisPS3-PRX
--------------

This is the PS3 PRX that is loaded into the VSH and executes NetCheat PS3 formatted codes onto the attached game.

License
-------

The PSL1GHT plugin in this folder, with its XMB menu, cheat engine,
cheat backups and trophy unlocker, is licensed under the
[GNU General Public License v3.0 or later](LICENSE) (GPL-3.0-or-later).
That covers:

    source/          the plugin: menu, XMB widgets, cheats, backups, trophies
    agent/           the trophy agent loaded into the running game
    paf/             the XMB's paf import table
    tests/           the host tests
    Makefile         the PSL1GHT build

Each of those files starts with an `SPDX-License-Identifier: GPL-3.0-or-later`
line.

The original Cell SDK plugin by Dnawrkshp (the `.c`/`.h` files at the top of
this folder, `Makefile.cellsdk`, and the rest of this repository, including
ArtemisPS3-GUI) stays under the [MIT License](../LICENSE). The new plugin keeps
the original's code types and its interface with ArtemisPS3-GUI; the MIT
notice for that original work is in [../LICENSE](../LICENSE).
