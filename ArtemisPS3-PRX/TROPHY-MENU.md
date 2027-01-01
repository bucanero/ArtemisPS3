## Parts

### The agent: `artemis_trophy.sprx` (in the game)

A PSL1GHT PRX without libc (`agent/source/agent.c`; the signed file is about
30 KB): lv2 syscalls, sysPrxForUser (threads) and sceNpTrophy, which every
game with trophies has loaded.

1. `module_start` writes the game's process ID and the mailbox's address to
   `/dev_hdd0/tmp/artemis_trophy.addr`, starts a thread and returns.
2. Finds the game's context and handle: `GetGameInfo(ctx, handle)` for
   ctx, handle in 1..16; the first pair that answers.  If none does (the game
   hasn't registered its trophies yet), tries again every second, up to 60
   times.
3. Fills the **mailbox** (below): the title and counts from that answer, then
   every trophy's state with one `GetTrophyUnlockState`.  No names: the plugin
   has them from TROPCONF.SFM.
4. Waits for commands from the plugin (looks at the mailbox every 50 ms):
   - REFRESH: reads the states again;
   - UNLOCK id: `UnlockTrophy`, then reads the states again (a platinum may
     have come with it);
   - DETAILS: `GetTrophyInfo` for each trophy (ID, grade, hidden, name), only
     when the plugin found no TROPCONF.SFM;
   - QUIT: ends its thread.  The plugin doesn't send it: the agent stays
     loaded until the game exits.
5. Writes each command's result (0 or the error code), then sets `done_seq` to
   the command's number, which the plugin waits for.

Nothing is allocated: the mailbox and buffers are the module's own data.

It keeps a log only if `/dev_hdd0/tmp/artemis_trophy.log` exists when it
starts.  The plugin makes that file, empty, before loading the agent when
`plugin.cfg` has `log=1`, and removes an old one otherwise (MENU.md).

### The mailbox (in the agent's data)

`source/trophy_mailbox.h`, version 3, shared by both sides: fixed-size fields,
no pointers.  A header of 260 bytes, read on every poll, then the table
(17 KB), read only for DETAILS.

```
magic "ARTTRPH1", version, the game's process ID
state: STARTING / SEARCHING / READING / READY / NOT_FOUND / STOPPED
error: the last trophy call's
context, handle
seq (+1 on every change), count (trophies in the table, DETAILS)
total[5], unlocked[5]: all, platinum, gold, silver, bronze
flags[4]: one bit per trophy, unlocked; states_seq: when they were read
title[128]
cmd, arg, cmd_seq                <- written by the plugin
done_seq, result, platinum       <- written by the agent
trophy[128]: name[128], id, grade, hidden, unlocked, info_ok
```

### The plugin (XMB)

`source/trophies.c`; the work is done on the plugin's thread, after the
screen is drawn.

- Names first: the game's `TROPDIR` (HDD game, else the disc) names the trophy
  set, and its `TROPCONF.SFM` in any user's trophy folder has the names, grades,
  hidden flags and descriptions (`source/tropconf.c`).  They show before the
  agent answers.  No TROPDIR: once the agent has the title, the set with the
  same title.  Not found either: DETAILS.
- Finds the agent through the address file: used only if the process ID is the
  running game's and that address holds the magic, version and process ID.  So
  a file left by an earlier game is ignored, and a second copy isn't loaded.
- Otherwise loads it: `ps3mapi_load_process_modules(pid,
  ".../USRDIR/artemis_trophy.sprx")` (or the one in `/dev_hdd0/tmp`, for
  tests).
- Reads the mailbox with the process memory calls the cheats use
  (`get_process_mem`, 2 KB at a time): every 250 ms while the menu is open,
  every 100 ms while the agent is busy.  Writes commands with
  `set_process_mem`: cmd and arg, then `cmd_seq` + 1.
- The copy of the mailbox (18 KB) is in XMB memory from the first time the
  trophies are loaded until the game exits or changes.
- Loading the trophies again (reopening the tab) sends REFRESH: the states may
  have changed in the game.

### The screen

The **Trophies** tab of the menu, also opened by "Trophy Unlocker" in the
XMB's Artemis folder:

```
Zuma  -  1/10 unlocked (4%)
  [gold]   Some gold trophy                        *
  [bronze] Some other trophy
  ...
up/down select   X unlock   /\ details   O close
```

- Loading the agent changes the game's process, so passing through the tab
  doesn't do it: the tab shows "Load this game's trophies" until Cross.  The
  XMB's item loads them at once.
- A row per trophy: grade icon (imagefont glyphs) and name, cut like cheat
  names.  Unlocked ones are bright with a star on the right, locked ones dim.
- The status line has the title, the count and the percentage, computed as the
  system does (points: bronze 15, silver 30, gold 90, platinum 180).
- Cross on a locked trophy: "Cross again to unlock: ...", and the second press
  unlocks it; moving cancels.  The platinum can't be unlocked (the system
  awards it with the last trophy).  One at a time: there is no "unlock all".
- Triangle: the trophy's description in the status line, cut to fit (only with
  a TROPCONF.SFM).
- After unlocking, the system shows its own pop-up; Artemis notifies only
  failures.
- Locking a trophy again is not possible from the game (there is no API for
  it); that's an offline edit of TROPUSR.DAT, which Apollo can do.

## What it needs

- PSL1GHT with libsystrophy, `sysutil/trophy.h` and `make_sprx --game`
  (the ps3dev nightly of 2026-12-18 or later).
- PS3MAPI's process module loading (0x44) on the target.  Checked on PS3HEN
  4.84; Cobra/Mamba CFW has the call too, the trophies are still to be checked
  there.
- The grade glyphs (menu.h): bronze EFA2AC, silver EFA2AD, gold EFA2AE,
  platinum EFA2AF (firmware 2.50 or later); the star is U+2605.
- The GUI's package ships `artemis_trophy.sprx` next to `artemis_ps3.sprx`.
