# Artemis PS3 PRX: PSL1GHT port and review

The plugin now builds with PSL1GHT (PRX support) instead of Sony's Cell SDK.
It stays a drop-in replacement for the GUI: module name `ART`, file
`artemis_ps3.sprx`, codes from `/dev_hdd0/tmp/art.txt`, START to attach and
apply, SELECT to detach.

The port is of the source in this repository (`main.c`, "artemis r4" in its
version string). That source is what dnawrkshp's original r5 plugin was built
from: the GUI's default `artemis_ps3.sprx` and its `artemis_r5.sprx` are both
that 2015 build, and its machine code matches this source. That plugin is the
reference for this port's behaviour. The haxxxen "vr5" plugin (in this
repository's history, 2020) is not a reference: it was broken in many ways.
The GUI's `artemis_joker.sprx` has no source here; its changes are not in this
port.

## Build

Needs a PSL1GHT with PRX support (`prxgen`, `lv2-prx.ld`, `libvsh`) and
[ps3mapi-lib](https://github.com/bucanero/ps3mapi-lib) installed in portlibs.

```bash
make            # artemis_ps3.sprx (signed, padded) and artemis_ps3.prx
make test       # the code engine's tests, on this computer
```

The Cell SDK build is kept as `Makefile.cellsdk`; its old sources (`main.c`,
`libc.c`, `printf.c`, the local ps3mapi copy, `inc/`, `lib/`) are not used
by the PSL1GHT build.

| file | what |
|---|---|
| `source/main.c` | the plugin: thread, pads, attach/detach, loading the code list |
| `source/ncl.c`, `ncl.h` | the code engine, with no PS3 dependency (memory access through two callbacks) |
| `tests/` | the engine's tests (`make test`; AddressSanitizer and UBSan) |

Imports (checked against firmware 4.92's `vsh.self` exports, all present):
`sys_io` (pads), `stdc`, `allocator`, `vshmain`, `vshtask` (libvsh),
`sysPrxForUser`.

Build note: PSL1GHT's GCC 13 crashes (internal compiler error in the PowerPC
out-of-line register save/restore code) building this with `-Os`; the
Makefile uses `-O2`.

## Review: what was wrong, and what the port does

### Code engine (`ParseLine` / `ConvertCodes`)

| # | problem in the original | effect | port |
|---|---|---|---|
| 1 | values parsed into variable-length stack arrays sized from other fields | stack overflows on ordinary codes; with a large count field the original overflowed its whole stack | bounded buffers |
| 2 | `0x` OR/AND/XOR read value-sized data into an arg-sized array | stack overflow for any value longer than 1-3 bytes | fixed |
| 3 | type 1/2 copied the text into half its length | stack overflow | fixed |
| 4 | type 2 wrote (digits − 1) bytes of the float | `2 … 100` wrote 3 bytes; `2 … 1.5` wrote 2 | writes the 4-byte float |
| 5 | 32-bit values built from `(unsigned char) << 24` are signed `int`, then cast to 64 bits | every address or pointer ≥ 0x80000000 became 0xFFFFFFFF_xxxxxxxx: pointer codes into the 0xD0000000 region wrote nowhere | 32-bit arithmetic, pointer offsets wrap at 32 bits |
| 6 | hex digits converted with `c - 0x37` | lowercase a-f (accepted by the validity check) read wrong: `004c4383` became `006c4383` | fixed |
| 7 | type 4 with no increment digit read a stale buffer | the value was increased by the line's address each step | increment 0 |
| 8 | type 4 incremented a 1-byte value in the wrong byte | wrong values | big-endian add over the value |
| 9 | type A copied 4 bytes into a zero-size block, then pasted "count" bytes from it | garbage pasted | copies "count" bytes (up to 4 KB) |
| 10 | type B: patterns < 4 bytes never matched; replacement longer than the pattern overflowed; the match limit shared a variable with the swapped start address; without a forced write its second line ran as a code | wrong/no replacements, overflow | fixed; second line always belongs to the code |
| 11 | trailing spaces on a line | find/replace wrote one byte too many (0x22) or shifted by one | trailing blanks ignored |
| 12 | 100-byte line buffer | longer lines (long patterns, text) overflowed it | 1 KB lines |
| 13 | after a code line, the validity check kept using the previous line's text | an invalid line following a valid one was executed | each line checked |
| 14 | a `#` anywhere started a new code | names or text with `#` broke the list | only a line starting with `#` |
| 15 | a type 6 pointer left at the end of a code applied to the next code | wrote into another code's address | reset per code |
| 16 | `memBuf` is `const` and written to | undefined behaviour | normal buffer |

Compatibility kept on purpose: an address field longer than 8 digits uses
its first 8 (as the original); address 0 is never written; type B runs only
on a forced write.

### Plugin (`main.c`, `mem.c`)

| problem | port |
|---|---|
| `module_start` created the thread, then called `sys_ppu_thread_exit` (killing the loader's thread); `module_stop` busy-waited on a flag; the thread was joinable and never joined | PSL1GHT's VSH plugin thread (`vshPluginThreadStart/Stop`); RPCS3: stop takes 19 ms, even during the start-up wait |
| the code list went into a bump allocator over a 64 KB block taken from the game's memory container, with no size check, and with no check that the block was allocated (address 0 + offset otherwise) | XMB heap block of the list's size (up to 1 MB) |
| constant-write codes ran only when the pad state changed (`data.len > 0`) | every 100 ms while attached |
| DEX/CCAPI detection compared with the SDK's `ENOSYS` | lv2's 0x80010003 |
| XMB functions found at run time by walking a hard-coded VSH export table address (`0x1008C + 0x984`) | import stubs (libvsh) |
| 10 s waits not interruptible | every wait checks the stop flag |

### GUI (not changed here; see IMPROVEMENTS.md)

- `ParseActivatedGameList` writes all activated codes into a fixed
  5000-byte `calloc` with no bounds check (overflow with many codes).
- `AppendCode` leaks its buffer.
- The plugin is loaded into hard-coded VSH slot 5, whatever is there.
- Choosing a plugin variant hard-links `artemis_<name>.sprx` over
  `artemis_ps3.sprx`.

## Tests

- `make test`: 32 cases, one or more per code type, including each fix above
  (AddressSanitizer and UBSan).
- Side-by-side with the original engine (scratch harness, not in the repo):
  every code list in `docs/codes` (2541 files) converted as the GUI does,
  all codes forced, against a fake game memory; writes compared.
  - The original engine crashed (stack overflow) on 647 files and hung on
    6; AddressSanitizer reported memory errors in it on 2274 files. The
    port ran all 2541 with no sanitizer report.
  - Where both ran (1888 files), 1612 gave identical writes. The 500 codes
    that differ all have a known cause: 299 addresses ≥ 0x80000000 (#5),
    94 trailing spaces (#11), 21 lines over 99 characters (#12), 19 type 4
    without increment (#7), 17 type A (#9), 10 lowercase hex (#6), 9
    odd-length hex values, 2 invalid lines (#13), 1 type B overflow (#10),
    7 typos in the lists (address fields not 8 digits, a double space), and
    22 lines with `/* */` comments, which the GUI strips before writing
    `art.txt`.
- RPCS3: the plugin loads, starts, stops and unloads (against stand-ins for
  the XMB's exports); pads and game memory need a console.
