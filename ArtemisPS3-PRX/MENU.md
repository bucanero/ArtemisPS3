# Artemis PS3 plugin: the cheat menu

The PSL1GHT plugin has an on-screen menu, drawn with the XMB's own widgets
(paf), see `MENU-OPTIONS.md` for why and `../menu-poc/PAF-NOTES.md` for how.

## Use

The GUI works as before: pick the game and its codes, Start (it writes
`/dev_hdd0/tmp/art.txt` and loads the plugin).

- **L1+R1** (XMB or in-game XMB, i.e. after the PS button): opens the menu.
  Circle closes it (L1+R1 only opens it). While it is open the menu has the XMB's input
  focus: the XMB's own page gets no keys, and focus goes back to it when the
  menu closes (or the menu closes by itself if something else takes the
  focus, e.g. the PS button).
- **Up/Down**: select (held: repeats). **Cross**: run the selected entry.
- Entries:
  - **Attach to the game / Detach from the game**: attaching writes every
    cheat that is on.
  - one row per cheat: its name (cut at 52 characters) and, in a column on
    the right, `OFF`, `ON` or `CONST`. Cross
    cycles OFF → ON → CONST → OFF; Left/Right step down/up.
- States:
  - **ON** (`CHEAT_ONCE` in the code): written when attaching, or at once when switched on while
    attached;
  - **CONST**: the same, then written again every 100 ms;
  - **OFF**: not written. Turning a cheat off doesn't restore the game's
    original values (the engine doesn't keep them).
  - Initial state from `art.txt`: flag `1`/`T` → CONST, else ON.
- The line under the title shows the running game's title ID and name
  ("BLUS30287 After Burner Climax - attached, 11 cheats"). They come from
  the XMB's game_plugin (interface 1, slot 8: title ID at +0x04, name at
  +0x14, as the XMB's own code and webMAN MOD read them), loaded only
  while a game runs; without it the line is just "Attached, 11 cheats".
- Opening the menu while not attached re-reads `art.txt` (what the GUI
  wrote last); while attached the states set in the menu are kept.
- Attaching and detaching is done in the menu only. START/SELECT (attach,
  detach in game, as in the original plugin) are left to the game; they
  work only if the menu can't be shown (XMB widgets not found).
- In game, after 10 s, a notification shows "Artemis [PS3] / Open XMB [PS] then L1 + R1: menu"
  with the glyphs (PS3 logo U+F897, PS U+F892, L1 U+F888, R1 U+F88B;
  checked in RPCS3): the combo only works in the XMB, not in the game
  itself. Every notification starts with "Artemis [PS3]" (`NOTIFY_TITLE`).

## Code

- `source/xmbui.c`: paf widgets, posting work to paf's UI thread, taking
  and returning the input focus and receiving paf's key events; run-time
  checks of the reverse-engineered parts.
- `source/xmbcall.S`: calls through the XMB's 32-bit function descriptors.
- `paf/exports.h`: the paf functions imported (own import record).
- `source/cheats.c`: `art.txt` split into cheats; each is kept as a code
  list of its own, so the engine (`ncl.c`) runs cheats one by one.
- `source/menu.c`: the menu (view built on the plugin thread, drawn on the
  UI thread).
- `source/main.c`: the plugin thread: game tracking, attach, constant
  writes; the pad (cellPadGetData) only while the menu is closed (L1+R1,
  START, SELECT). While the menu is open it doesn't read the pad: the
  XMB's input code reads the same reports, and reading them too loses
  presses on both sides.
- The footer uses the button glyphs: Sony's private-use characters
  U+F880..U+F887 (`GLYPH_*` in `menu.c`), which paf's font draws. The
  selected row's mark (U+F8B3) is in a column of its own, so the names
  don't move.
- Log: `/dev_hdd0/tmp/artemis_plugin.log`.
- Test build without a pad: `-DART_MENU_AUTO` plays a scripted session
  (used in RPCS3, see `../menu-poc/rpcs3/`).
- Size: built with the current PSL1GHT, the stubs of every function of
  each imported library are linked (248 imports, ~100 KB in memory). With
  the gc-stubs PSL1GHT branch only the 35 functions it calls are imported
  (same source, no Makefile change), and the module is ~54 KB in memory.
  The cheat table is allocated on load (16 bytes a cheat, up to 1024); a cheat's name is the
  first line of its code list (`CHEAT_NAME(c)` for `%.*s`), and the menu
  shows the first 80 characters.

## Not done

- Unloading the plugin from the menu (it can be done safely: a helper
  thread calls `sys_prx_unload_module` with its return address pointing at
  `sys_ppu_thread_exit`, so it never returns into the unloaded code).
- Checked on FW 4.92 (vsh.self) and in RPCS3; paf NIDs not yet checked on
  4.84. If one is missing there the plugin won't load at all.
