# Artemis PS3 plugin: the cheat menu

The PSL1GHT plugin has an on-screen menu, drawn with the XMB's own widgets
(paf), see `MENU-OPTIONS.md` for why and `PAF-NOTES.md` for how.

## Use

The GUI works as before: pick the game and its codes, Start (it writes
`/dev_hdd0/tmp/art.txt` and loads the plugin).

- **The Artemis folder** at the top of the XMB's Game column, in the XMB and
  in game (PS button), has four shortcuts:
  - **Cheats**: opens the menu, as L1+R1 does;
  - **Cheat Finder**: opens the menu on the Finder tab;
  - **Trophy Unlocker**: opens the menu on the Trophies tab and loads the
    game's trophies;
  - **About**: opens it on the About tab (version and credits).
- **L1+R1** (XMB or in-game XMB, i.e. after the PS button): opens the menu.
  Circle closes it (L1+R1 only opens it). While it is open the menu has the XMB's input
  focus: the XMB's own page gets no keys, and focus goes back to it when the
  menu closes (or the menu closes by itself if something else takes the
  focus, e.g. the PS button).
- **L1/R1**: the previous or next tab: Cheats, Finder, Trophies, About
  (around the ends). Each keeps its selection while the menu is open. **Circle** closes the
  menu from any of them; from the cheat files, which are part of the Cheats
  tab, it goes back to the cheats. The buttons that opened the menu (L1+R1, or
  Cross on an XMB item) are ignored until they are released.
- **Up/Down**: select (held: repeats). **Cross**: run the selected entry.
- **START** attaches and **SELECT** detaches, as shortcuts while the menu is
  open (as START/SELECT did in game with the original plugin). The footer
  shows the one that applies: "START attach" when a game runs and the
  plugin isn't attached, "SELECT detach" when it is. (paf key codes: START
  0x25, SELECT 0x26; L2 0x21, R2 0x22, L3 0x23, R3 0x24, measured in RPCS3.)
- Entries of the Cheats tab:
  - **Attach to the game / Detach from the game**: attaching writes every
    cheat that is on.
  - **Source: …**: the list in use (the GUI's selection, or a cheat file,
    shown by name and version: the title IDs are left out, the files were
    found by the game's) and, on the right, how many cheat files there are
    for the running game. File names are cut at 44 characters. Cross opens the file screen: "GUI selection (art.txt)" first, then
    the game's files; the one in use says `IN USE`. Cross loads one and goes
    back to the cheats, Circle goes back without loading.
  - one row per cheat: its name (cut at 52 characters) and, in a column on
    the right, `OFF`, `ON` or `CONST`. Cross
    cycles OFF → ON → CONST → OFF; Left/Right step down/up.
- Code type 5 (Joker Select's "(OFF) ..." codes, issue #22) is written like
  type 0. With restore on OFF they're seldom needed, but they still work:
  turn the cheat OFF and its "(OFF) ..." twin on.
- States:
  - **ON** (`CHEAT_ONCE` in the code): written when attaching, or at once when switched on while
    attached;
  - **CONST**: the same, then written again every 100 ms;
  - **OFF**: not written. Switched OFF while attached, a cheat that was
    written gets the game's own bytes back (`source/backup.h`): each write
    keeps what was there before, and turning OFF puts it back, newest
    first, wherever the game still holds what the cheat wrote (a value the
    game changed since, such as health that went down, is left alone).
    Detaching changes nothing in the game, and the backups stay while the
    list does; a new game, or another list, forgets them. A cheat whose
    backup would pass 16 KB (or all of them 64 KB) isn't restored at all:
    "Too big to restore". Over all `docs/codes` cheats (tests/backup_test):
    20421 of the 20422 that write are put back exactly.
    Checked on a PS3 (4.84, HEN): After Burner Climax's infinite aircraft
    ON (999), then OFF: back to the game's 4.
  - Initial state from `art.txt`: flag `1`/`T` → CONST, else ON. From a
    cheat file every cheat starts OFF (the file has all of the game's
    cheats, not a selection).
- The line under the title shows the running game's title ID and name
  ("BLUS30287 After Burner Climax - attached, 11 cheats"). They come from
  the XMB's game_plugin (interface 1, slot 8: title ID at +0x04, name at
  +0x14, as the XMB's own code and webMAN MOD read them), loaded only
  while a game runs; without it the line is just "Attached, 11 cheats".
- Opening the menu while not attached re-reads `art.txt` (what the GUI
  wrote last), unless a cheat file was picked; while attached the states
  set in the menu are kept. When the game changes, the list goes back to
  the GUI's selection.
- Cheat files for the running game: the GUI writes
  `/dev_hdd0/game/ARTPS3001/USRDIR/cheats.idx` when it unpacks the cheat
  database (first run, Update Local Cheats) and when it reads its game list
  (Cheats menu): a line `<title ID> <path>` for each title
  ID in each `.ncl` file's name (the folder is `USERLIST` on the HDD, or
  `/dev_usb000/USERLIST`). The plugin reads the lines for the running game
  (up to 16 files; a game with more: use the GUI) and loads a file as the GUI would: comments removed,
  option lists dropped and each `Z` placeholder filled with its list's first
  value, author lines ignored (they aren't code lines), trailing spaces
  trimmed. Files over 256 KB (the two Kingdom Hearts 2.5 BLUS31460 files,
  845 KB of option lists) are refused with a notification: use the GUI.
  `tests/cheats_test.c` loads every file of `docs/codes` this way on a PC.
- Attaching and detaching is done in the menu; START/SELECT in game, as in
  the original plugin, are left to the game unless the GUI's "Enable Legacy
  Hotkeys" setting is on (off by default), `hotkeys=1` in the GUI's file
  (below; `hotkeys=0` too if "Use Artemis Cheat Plugin" is off). With it on:
  - **START** held for 1 s (alone) reads `art.txt` again, attaches and writes
    the cheats; if already attached, it writes the current cheats again;
  - **SELECT** held for 1 s (alone) detaches;
  - the notification below says "Hold [START] To Attach" (the glyph) instead.
  The buttons also reach the game. Without the menu (XMB widgets not found)
  they work with the setting off too.
- The GUI's settings for the plugin are in
  `/dev_hdd0/game/ARTPS3001/USRDIR/plugin.cfg`, three lines: `hotkeys=0` or `1`,
  `silent=0` or `1`, and `log=0` or `1`. The GUI writes it when leaving the
  Options menu and on Start. The plugin reads the first two when a game starts
  and when a button has been held, so a change needs no restart; `log` only when
  the plugin starts. Without the file all are off.
- `log=1` turns on the debug logs, for bug reports. It has no option in the GUI
  (which keeps the line as it is): edit the file and restart the PS3. The logs
  are `/dev_hdd0/tmp/artemis_plugin.log`, new on each start, and
  `/dev_hdd0/tmp/artemis_trophy.log`, new each time the trophy agent is loaded.
- In game, after 10 s, a notification shows "Artemis [PS3] / Open XMB [PS] then L1 + R1: menu"
  with the glyphs (PS3 logo U+F897, PS U+F892, L1 U+F888, R1 U+F88B;
  checked in RPCS3): the combo only works in the XMB, not in the game
  itself. Turning off the GUI's "In-Game Start
  Notification" setting (`silent=1`) skips this one; those
  about something the user did (attached, detached, errors) are still shown.
  Every notification starts with "Artemis [PS3]" (`NOTIFY_TITLE`).
  Warnings use the default notification too.  A notification with another
  icon (e.g. system_plugin's `tex_notification_caution`) is possible and was
  tested on a PS3: `vshcommon_A20E43DB` with that texture
  (`paf::View::GetTexture`), on paf's UI thread, as VirtualShell_PS3's
  `ShowNotificationBySurfaceTexture` does (vshtask's notify is the same call
  with `tex_notification_info`); its 12 arguments need the stub that copies
  stack arguments (`EXPORT_VA`).  The code is kept in xmbui.c behind
  `-DXMBUI_NOTIFY_ICON`; it calls `vshNotifyIcon`, which needs a PSL1GHT
  whose libvsh has vshcommon.

## Finder

Finds where the running game keeps a number, to make a cheat of it.

1. **Number to find**: Cross types it (Left/Right pick the digit, Up/Down
   change it, Cross is ok, Circle cancels); Left/Right alone take one off or
   add one. **Size**: 4 bytes (most games), 2 or 1.
2. **Search** reads the game's whole memory. Back in the game, make the number
   change (lose a life), open the menu, set the new number and **Search in the
   matches**. Repeat until few are left. If a number isn't found, the matches
   before it are kept. **New search** forgets them (**Cancel** while
   searching).
3. With 200 matches or fewer they are listed: the address, and what the game
   has there now. **Cross** changes it in the game; **Triangle** saves it as a
   cheat, with the number to write.

Saved cheats go to `<game's name> (found) <title ID>.ncl` in the GUI's cheat
folder (`/dev_usb000/USERLIST` if it exists, else the HDD's), named
`Found <address> = <number>`, and the file is added to `cheats.idx`: it is in
the Cheats tab's Source list at once. The GUI can rename them (View Code,
Triangle) and edit them, in that same file.

How it works (`source/finder.c`, tested on a PC by `tests/finder_test.c`):

- Memory is read with PS3MAPI from the XMB, no module in the game. Block size
  matters: on a 4.84 HEN console, 2 KB blocks gave 54 to 77 MB/s and 64 KB
  blocks 379 to 522 MB/s (After Burner Climax, BlazBlue Central Fiction,
  Lightning Returns, Persona 5; 127 to 215 MB of memory each).
- PS3MAPI doesn't say what memory a game has, so the first search probes for
  it: each 64 KB page up to 0x20000000, then each 1 MB (the blocks up there
  start on those in the games measured; the main one was at 0x30000000 or
  0x50000000) up to 0xC0000000. Above that are the graphics memory and the
  threads' stacks, which aren't searched.
- Numbers are searched aligned to their size, as games keep them.
- A search runs in slices of 80 ms, so the menu shows its progress.
- Up to 4096 matches are kept in memory, more in
  `/dev_hdd0/tmp/artemis_find0` and `1` (removed with the search). A search
  with over 2,000,000 is given up. The buffers (96 KB) are only there during a
  search, then 16 KB for the matches.
- Limits: only whole numbers whose value is known (no floats, no "it went
  down"). A game that keeps its data in another place each time needs a
  pointer code, which the finder can't make.
- The log has the time and speed of each search.
- Checked on a PS3 (4.84, HEN) with After Burner Climax: 205 MB searched in
  0.7 s, after 0.3 s to find the memory; two searches (5 aircraft, then 4) left
  one match, 014976D8, the address of the "Infinite Aircraft Count" cheat in
  `docs/codes`.

## Trophies

Reading the trophies loads a small module into the game, so passing through
the tab doesn't do it: the tab first shows "Load this game's trophies" (Cross).
The XMB's Trophy Unlocker loads them at once.

The Trophies tab lists the running game's trophies: the grade icon
(platinum, gold, silver, bronze glyphs), the name, and a star (U+2605) on
the right for an unlocked one; locked ones are dim.  The status line shows
the title, "n/m unlocked" and the percentage the system shows (points by
grade: bronze 15, silver 30, gold 90, platinum 180).

- **Cross** on a locked trophy asks ("Cross again to unlock: ..."); a
  second Cross unlocks it.  Moving the selection cancels.  On success the
  system shows its own trophy pop-up; Artemis notifies only failures ("Not
  unlocked (0x...)", "Already unlocked").  The platinum can't be selected:
  the system awards it with the last trophy.
- **Triangle**: the trophy's description in the status line (cut to fit).
- **Circle**: closes the menu.
- Locking a trophy again isn't possible from the game (there is no call for
  it); Apollo can edit the trophy set offline.

How it works (TROPHY-MENU.md has the details and the measurements):

- The trophy calls must run in the game's process (the trophy context and
  handle are the game's), so the plugin loads the **trophy agent**
  (`agent/`, `artemis_trophy.sprx`, installed by the GUI next to the
  plugin) into the game with PS3MAPI the first time the screen opens.  It
  stays loaded until the game exits; later openings find it again.  It must
  be signed as a game module (game auth ID): PS3HEN hangs loading a
  VSH-signed module into a game.
- The agent finds the game's trophy context and handle (1 and 1 so far),
  reads every trophy's state in one call, and runs the plugin's commands
  (refresh, unlock).  Plugin and agent talk through the agent's **mailbox**
  (`source/trophy_mailbox.h`), read and written with PS3MAPI's process
  memory calls; the agent writes its address to
  `/dev_hdd0/tmp/artemis_trophy.addr`.
- Names, grades and hidden flags come from the trophy set's
  **TROPCONF.SFM** (`source/tropconf.c`), read by the plugin: the game's
  `TROPDIR` (`/dev_hdd0/game/<title ID>/TROPDIR/` or
  `/dev_bdvd/PS3_GAME/TROPDIR/`) names the set, the file is in
  `/dev_hdd0/home/<user>/trophy/<NP comm ID>/`.  Each trophy call costs the
  game's time (up to 2.4 s in some games), and GetTrophyInfo refuses hidden
  locked trophies, so the agent reads names itself only when no file is
  found.  Hidden trophies show their real names, locked or not (on
  purpose: the screen is for picking the trophy to unlock).
- Logs: the plugin's ("trophies: ..."), and the agent's
  `/dev_hdd0/tmp/artemis_trophy.log`, both only with `log=1` (above). The agent
  never creates its log: the plugin makes an empty one before loading it.

## Code

- `source/xmbui.c`: paf widgets, posting work to paf's UI thread, taking
  and returning the input focus and receiving paf's key events; run-time
  checks of the reverse-engineered parts.
- `source/xmbitems.c`: the Artemis folder in the XMB (below);
  `source/hook.c`: finds the XMB's modules and swaps their import slots.
- `icons/*.svg`: the items' icons, drawn for Artemis. The package has them as
  128x128 PNG: `ArtemisPS3-GUI/pkgfiles/USRDIR/icon_*.png`.
- `source/xmbcall.S`: calls through the XMB's 32-bit function descriptors.
- `paf/exports.h`: the paf functions imported (own import record).
- `source/cheats.c`: `art.txt` split into cheats; each is kept as a code
  list of its own, so the engine (`ncl.c`) runs cheats one by one.
- `source/menu.c`: the menu (view built on the plugin thread, drawn on the
  UI thread).
- `source/finder.c`: the Finder's searches, matches and saving.
- `source/trophies.c`: the Trophies screen's data: the agent (found or
  loaded), its mailbox, TROPCONF.SFM (`source/tropconf.c`), unlocking.
- `agent/`: the trophy agent, a module for the game's process (no libc:
  lv2 syscalls, sysPrxForUser, and sceNpTrophy through PSL1GHT's
  libsystrophy, in master since 2026-12).
- `source/main.c`: the plugin thread: game tracking, attach, constant
  writes; the pad (cellPadGetData) only while the menu is closed (L1+R1,
  START, SELECT). While the menu is open it doesn't read the pad: the
  XMB's input code reads the same reports, and reading them too loses
  presses on both sides.
- The footer uses the button glyphs: Sony's private-use characters
  U+F880..U+F887 (`GLYPH_*` in `menu.c`), which paf's font draws. The
  selected row's mark (U+F8B3) is in a column of its own, so the names
  don't move.
- Size: positions are pixels of a 1280x720 screen. On the home screen
  they are scaled to the draw surface (x1.5 at 1080p); over a running game
  they aren't: the in-game XMB lays out in 720p units whatever the game's
  surface (1280x720, 1280x1080 for 1080p games, 1920x1080). Checked on a
  PS3 at 720p and 1080p, home screen and in game.
- Log: `/dev_hdd0/tmp/artemis_plugin.log`, with `log=1` or in test builds.
- Size: built with the current PSL1GHT, the stubs of every function of
  each imported library are linked (248 imports, ~100 KB in memory). With
  the gc-stubs PSL1GHT branch only the 35 functions it calls are imported
  (same source, no Makefile change), and the module is ~54 KB in memory.
  The cheat table is allocated on load (16 bytes a cheat, up to 1024); a cheat's name is the
  first line of its code list (`CHEAT_NAME(c)` for `%.*s`), and the menu
  shows the first 80 characters.

## The Artemis folder in the XMB

No file in dev_flash changes and no code is patched: the plugin swaps
pointers in the XMB's data (import slots, one interface entry), and puts them
back when it stops.

- `xmb_plugin` asks `explore_plugin` for its columns before they read
  anything (paf::View::GetInterface, `CAT0`). The plugin has that import slot,
  and so gets to explore_plugin's file calls in time to add its folder to
  `category_game.xml` as it is read.
- The column's file depends on the console type: `category_game.xml` on retail
  consoles, `category_game_tool2.xml` on debug ones and on CFW in DEX mode
  (which also reads parts of the first). Both get the folder. The log has the
  one in use: `column category_game.xml#root`.
- The items are `module-action` items for `explore_plugin` itself; the plugin
  has the entry of its `ACT0` interface that runs them, and handles
  `artemis:...` actions.
- During a game the XMB uses other modules (`xmb_ingame`,
  `explore_category_game`), loaded again each time it opens. The plugin
  attaches to each one the same way.
- If the plugin is loaded when the Game column was already read, the normal
  XMB is made to read it again (once, 6 s later; the cursor may move). In game
  that isn't possible, the column would end up empty: the folder is there the
  next time the XMB opens.
- An item is pressed with Cross, which may still be held when the menu opens:
  the menu ignores it until it is released, or it would run its first entry.
- Icons: in the normal XMB they are the theme's (`icon_notation`). During a
  game each column only has its own textures (`explore_category_*.rco`), so
  the items have our own there, `icon_*.png` in
  `/dev_hdd0/game/ARTPS3001/USRDIR` (the item's `icon` is a path; the XMB takes
  PNG there, not GIM). If one isn't there, the item has a texture of the Game
  column instead.
- The Cheats icon is Game Settings'. The theme has it (`icon_game_setting`,
  number 14), but explore_plugin's table of names doesn't. The plugin gives that
  number to `WNT_XmbItemPlaylist`, a name in the table that none of the XMB's
  files use, and puts it back when it stops. If the table isn't as expected, the
  item has the PNG.
- If the plugin is unloaded, the folder stays until the XMB reads the column
  again; its items then do nothing.
- Checked in RPCS3 (4.92) with both modules; the technique, with PSL1GHT's
  xmb-inject prototype, also on a PS3 (4.84, HEN), in game and after it.

## Not done

- Unloading the plugin from the menu (it can be done safely: a helper
  thread calls `sys_prx_unload_module` with its return address pointing at
  `sys_ppu_thread_exit`, so it never returns into the unloaded code).
- Checked on FW 4.92 (vsh.self, RPCS3) and on a 4.84 HEN console (every
  paf import used, in the XMB and in game).
