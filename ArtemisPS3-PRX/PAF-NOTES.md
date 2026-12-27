# paf on FW 4.92: notes for the menu proof of concept

From vsh.self of FW 4.92 (decrypted with RPCS3), read with objdump and a
small script that names vtable entries from vsh.self's exports and
VirtualShell's demangled names. paf is linked into vsh.self (there is no
separate paf.sprx); its exports are in vsh.self's export table.

## 1. The imports exist

All 13 paf functions the PoC imports (`paf/exports.h`) are exported by
vsh.self:

| NID | function | address |
|---|---|---|
| F21655F3 | View::Find | 0x36555c |
| 794CEACB | View::FindWidget | 0x35da88 |
| D0197A7D | PhPlane::PhPlane | 0x3a47c8 |
| 7F0930C6 | PhText::PhText | 0x3a7590 |
| AFB4ECB9 | PhWidget::SetLayoutPos | 0x399770 |
| 6B2A00C5 | PhWidget::SetLayoutSize | 0x3997e0 |
| 0241B884 | PhWidget::SetText | 0x39a6e4 |
| 04EC636E | PhWidget::SetStyle(int, int) | 0x39ab50 |
| 016A3B00 | PhWidget::DestroyWidget | 0x39ed0c |
| 2CBA5A33 | PhHandler::KillTimerCB | 0x37cb38 |
| 165AD4A6 | PhSText::SetStyle(int, float) | 0x38e574 |
| F476E8AA | pafGuGetDrawSurfW | 0x43034c |
| AC984A12 | pafGuGetDrawSurfH | 0x43035c |

## 2. Vtables

- PhPlane vtable at 0x6c6e60 (81 entries), PhText at 0x6c7250 (82).
  VirtualShell's slot numbers are right for 4.92. The slots the PoC uses on
  a PhPlane are exactly the exported PhWidget functions: 4 DestroyWidget,
  22 SetLayoutPos, 23 SetLayoutSize, 42 SetStyle(int,int), 70 SetText.
- PhText overrides (unexported functions): 0–3 (IsInherit, type,
  destructors), 8, 12, 13 (key/focus events), 37 UpdateState, 41–48 (all
  SetStyle variants), 70 SetText, 76 SetFocus, 79. So text styles and text
  must go through PhText's own vtable, as the PoC does.
- Slot 3 is the deleting destructor: ~PhWidget, then
  `PhHandler::operator delete` (paf_48658F0A).
- Text appearance object (created by PhText's constructor when none is
  given), vtable 0x6c9138: slot 42 is its SetText (calls
  PhSText::SetText), slot 44 GetSText just returns its field at +0x28.

## 3. Sizes and memory

- PhPlane is 0x290 bytes and PhText 0x2A4, from the XMB's own
  `new PhPlane` (7 sites) and `new PhText` (5 sites).
- `PhHandler::operator new` / `operator delete` call through two pointers
  at 0x6fb050 / 0x6fb054, set statically to the allocator library's
  `malloc` (759E0635) and `free` (77A602DD); nothing writes them. These are
  the `malloc`/`free` PSL1GHT's libvsh imports, so a widget allocated with
  `malloc` is freed correctly by paf when it destroys the widget.
- Objects a widget owns (its default appearance object, 56 bytes) are
  allocated through the parent's allocator callbacks at +0xD0/+0xD4.
- The constructors take (this, parent, appear); with no appear they create
  the default one; they call the PhWidget constructor (0x39d0e4), then set
  the vtable and flag 0x100 at +0x24.

## 4. Strings

- `wchar_t` is 2 bytes (UTF-16): `std::wstring::assign` (0xc4708) scales
  indexes by 2.
- `std::wstring` (Dinkumware, 28 bytes): +0 a word, +4 a 16-byte union
  (8 inline characters, or a pointer when capacity > 7), +0x14 length,
  +0x18 capacity. `std::string` is the same with 16 inline bytes.
- PhSText::SetText (0x38dfa4) takes a paf mutex (0x732710) around the
  compare-and-assign, then refreshes the text.

## 5. Threads: running code on paf's UI thread

- `paf::Framework::Run(float)` (85D1D23B, 0x356f94) runs once per frame on
  paf's thread. Its 3rd and 4th calls are two small wrappers:
  `SyncCall::Check(&g_sync)` (0x736200) and `CallQueue::Check(&g_queue)`
  (0x736158).
- `CallQueue::Post(queue, fn, arg)` (CFF699A0, 0x42bf14) is thread-safe:
  it takes the queue's lv2 mutex (id at +0), appends `{fn, arg}` to a
  16-entry array (entries at +0xC, count at +0x8C), and unlocks (syscall
  104). When the queue is full it waits for the UI thread to drain it.
- `CallQueue::Check` (9F58ADCF, 0x42c0f8) takes the same mutex, calls each
  `fn(arg)` (fn is a 32-bit function descriptor), clears the queue and
  unlocks. So a posted function runs at the start of the next frame, on the
  UI thread, before widgets are updated and drawn. It must not post to the
  same queue (the mutex is held).
- The XMB itself posts to g_queue through an internal wrapper (about nine
  call sites); no export gives the queue's address. A plugin can find it at
  run time without hardcoding: take `Framework::Run`'s code address from
  its export, follow its first few `bl`s, and pick the target that loads
  `lis r3,HI / addi r3,r3,LO` and then `bl`s to `CallQueue::Check`'s
  exported address. HI:LO is the queue; the match with the export confirms
  it.
- A PSL1GHT function can't be posted directly (its descriptor is 64-bit):
  post a 32-bit descriptor `{entry, toc}` built from the low halves of the
  plugin function's own descriptor.
- `RegistUpdateDisplayCB` (7902DF28) is not a per-frame hook: its callbacks
  run only when the display configuration changes.
- `PhSText::SetText` also takes a paf mutex (0x732710), but widget
  creation, layout and destruction don't lock; doing all widget work in a
  posted function avoids racing the renderer.

## 6. Input

- vsh.self never calls `cellPadGetData` (sys_io 8B72CDA1) itself; its only
  reference is the export table. paf reads the pad through its own
  InputDevice code. So a plugin polling `cellPadGetData` doesn't take input
  away from the XMB (other plugins polling it, e.g. webMAN's combos, do
  compete with each other for "pad changed" reports).
- `InputDevice_Lock()` (55EE69A7, 0x427010) and `InputDevice_Unlock()`
  (E26BBDE4, 0x426fbc), no arguments, keep a nesting counter (0x6fd618,
  -1 = unlocked) under a mutex. paf's pad processing (0x4273ec) only turns
  pad data into XMB key events while the counter is -1; when Unlock brings
  it to 0, the next poll sets it back to -1. So Lock while the menu is
  open, Unlock when it closes: the XMB ignores the pad meanwhile, and the
  plugin still reads it with `cellPadGetData`. Every Lock needs its Unlock
  (on close, on detach, on unload), or the XMB stays deaf.
- `InputDevice_IsOwner`/`GetOwnership`/`ReleaseOwnership` also exist
  (ownership of the input devices between paf users); not needed for the
  menu.

## Consequences for the menu

1. Do all widget work (create, place, colour, text, destroy) in functions
   posted to g_queue; the plugin thread only reads the pad and decides.
2. Open: `InputDevice_Lock()`, post "create". Close: post "destroy",
   `InputDevice_Unlock()`.
3. Read the pad with `cellPadGetData` as now; keep combos distinct from
   other plugins' (webMAN uses SELECT/START/L/R combos too).

## 7. Key events (for a menu that takes input from paf)

From the official 4.92 vsh.self.

- **Sharing the pad:** `cellPadGetData` reports each change once, and the
  XMB's input code reads the same reports, so a plugin polling it while the
  XMB runs misses presses and releases at random (RPCS3 log: Circle pressed
  6 times, seen once; Up then Down with no release between). Locking paf's
  input (`InputDevice_Lock`) doesn't stop paf reading.
- **Dispatch:** `PhHandler::HandlerProc` (0x37bd3c) reads the event type
  at +4. If bit 0x20000 is set, the event is ignored. The class is
  `type & 0xFFFF & widget[+0x24]` (the widget's handler mask):
  - 0x10: keycode (slot 8)
  - 0x20: analog (slot 9)
  - 0x40: point (slot 10)
  - 0x80: focus (slot 11)
  - 0x100: state (slot 15)
  - 0x200: command (slot 16)
  - 0x400: system (slot 17)
- **Key events:** type low half 0x11 = key down, 0x12 = key up.
  `PhHandler::HandleKeycodeEvent` (0x37e478) calls `DoCallBack(0x10001)`
  or `DoCallBack(0x10002)`. Callbacks are set with
  `PhHandler::SetCallBack(id, void (*)(PhWidget*, PhEvent*, void*), void*)`
  (986427A7); the XMB registers 0x10001 in 7 places. The keycode is the
  byte at event+11 (the low byte of the word at +8). An XMB callback that
  doesn't use a key sets bit 0x40000 in the type (passes it on).
- **Keycodes delivered to widgets** (measured in RPCS3, FW 4.92, by
  logging the events). The word at event+8 is just the keycode; the word at
  +12 is 0. paf did not repeat key-down while a key was held.

  | button | keycode |
  |---|---|
  | Up | 0x01 |
  | Down | 0x02 |
  | Left | 0x03 |
  | Right | 0x04 |
  | Cross (enter) | 0x1B |
  | Circle (back) | 0x1C |
  | Triangle | 0x1D |
  | Square | 0x1E |
  | L1 | 0x1F |
  | R1 | 0x20 |

  Cross/Circle are probably paf's "enter"/"back" after its key assignment
  (they would swap on a console set to Circle-as-enter). The table at
  0x6fd640 (pad bit → Up 0x02, Down 0x03, Left 0x04, Circle 0x1C, Cross
  0x1D, ...) holds paf's internal key ids, before that assignment; they
  are not what widgets get.
  Key events are posted by `PhiPostKeycodeEvent` (385FAD55, 0x38a9d8) from
  paf's pad code (0x428de0).
- **Focus state:** a global table at 0x7318a0, 8-byte entries
  `{focused widget, active scene}`, indexed by a "current port" at
  0x7318c8. Two exported getters: paf_9A482757 (0x37066c) returns the
  focused widget, paf_48ED55DE (0x3706a4) the active scene.
- **Taking focus:** `PhWidget::SetFocus(PhEvent*, mode)` (D2649242,
  slot 76). The XMB calls it as `SetFocus(NULL, 0)` (14 of the call sites
  whose arguments are visible), so that's the normal way to take focus.
  - It needs the widget's mask bit 0x80 (else returns -2) and state <= 0
    at +0x28 (else -1).
  - If the widget has a focusable child (0x37592c walks the children at
    +0xB8), focus goes to the child through a focus-switch event (0x81).
  - Otherwise it calls `SetDispatch(0)` (slot 78: asks the parents), then
    0x37e574: a focus-out event (0x82) goes to the widget that had focus
    and the widget becomes the focused one. Then 0x3745f8 makes the
    widget's scene (+0xDC) the active one: it deactivates the old scene,
    activates the new one and notifies listeners.
- **Giving it back:** `ReleaseFocus(bool)` (6846D51A, slot 77) only sends a
  focus-out (0x82) to the focused widget; it doesn't restore anything. So
  the menu has to save the focused widget (paf_9A482757) before taking
  focus and call `SetFocus(NULL, 0)` on it when it closes, after checking
  it is still alive (vtable unchanged, state at +0x28 <= 0).
- **Delivery:** `PhiPostKeycodeEvent` builds the event and calls
  `PhApplication::PostEvent` (1ED44FDD), which queues it (key-down has a
  special case, 0x370618). It is delivered in the frame to the focused
  widget, whose `HandlerProc` runs the 0x10001/0x10002 callbacks. Whether
  paf repeats key-down while a key is held: it doesn't (measured).

### Plan for the menu (paf focus)

All on the UI thread (posted with `xmbui_run`):

1. **Open:**
   - set the panel's mask `+0x24 |= 0x80 | 0x10`, after checking that the
     PhPlane constructor's bit 0x100 is there;
   - `SetCallBack(0x10001, key_down)` and `SetCallBack(0x10002, key_up)`
     through 32-bit descriptors to plugin functions;
   - save `prev = paf_9A482757()`;
   - `panel->SetFocus(NULL, 0)` and check the result and that
     `paf_9A482757()` is now the panel.
2. **Keys:** the callbacks only read the keycode (`event+11`) and the type,
   put them in a small ring buffer for the plugin thread, and leave the
   event consumed (no 0x40000). The menu logic stays on the plugin thread.
   No pad polling and no input lock.
3. **Close:** if prev is still alive, `prev->SetFocus(NULL, 0)`, then
   destroy the widgets. If focus can't be given back, unlock as a last
   resort: the user can still press PS to reset the XMB's focus.
4. **Checks:** log every key event (type, keycode) in a test build. In
   RPCS3 check Up/Down/Left/Right/Cross/Circle codes, key repeat, focus
   back to the XMB after closing, and the in-game XMB.
- **Alternative (contributor demo, `System/Utils.cpp`):** keep the XMB's pad
  library marked uninitialized while the menu is open, so the XMB's reads
  fail. Set it back to initialized just around the plugin's own
  `cellPadGetData`. The flag is the byte at the TOC-relative address in the
  first instruction of `sys_io_3733EA3C` (`lwz rX, off(r2)`).

## 8. Button glyphs in text

- paf text renders Sony's private-use glyphs for the pad buttons (UTF-8
  `EF A2 8x`); circle and cross verified in RPCS3 (official 4.92):

  | U+F880 circle | U+F881 cross | U+F882 square | U+F883 triangle |
  | U+F884 up | U+F885 down | U+F886 left | U+F887 right |

  Also arrows U+F69F (`EF 9A 9F`) and U+F8A6 (`EF A2 A6`): they render,
  but didn't look right as a row selector; the menu uses U+F8B3
  (`EF A2 B3`). The plugin's UTF-8 → UTF-16 conversion passes them through.
- XMB notifications (`vshtask_notify`, UTF-8) draw the same glyphs: L1
  U+F888 (`EF A2 88`) and R1 U+F88B (`EF A2 8B`) verified in RPCS3.

The full glyph list (333): `GLYPHS.md`; pictures on the
[PS3 Dev Wiki](https://www.psdevwiki.com/ps3/XMB_Fonts#imagefont.bin).

## 9. The running game (game_plugin)

- `paf::View::Find("game_plugin")`, `paf::View::GetInterface(view, 1)`
  (NID 23AFB290): a table of 32-bit function descriptors. Slot 8 (offset
  0x20) fills a 0x114-byte block: title ID at +0x04 (9 chars), name at
  +0x14. The XMB calls it the same way (official 4.92 vsh.self, e.g. at
  0xe6b08: memset 0x114, slot 8, strncpy 9 from +4); 24 call sites use the
  interface, slot 8 most often.
- game_plugin is built into vsh.self (no game_plugin.sprx) and is loaded
  only while a game runs: on the home screen View::Find returns NULL.
- Works on a 4.84 HEN console: title ID and name shown in the menu.
