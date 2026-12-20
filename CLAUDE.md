# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this repository is

An **Acorn Atom emulator for the ClockworkPi PicoCalc**, in C against the
Raspberry Pi Pico SDK.

**Implementation status: M0–M12 are done** (`docs/design.md` §17); only
M11's check of a recorded `.uef` in another emulator is outstanding. M13, the
300 MHz host clock and a 4 MHz guest, is built (see below).

What exists: the two-target build, `src/core/config.h`, the page-table bus, a
6502 that passes Klaus Dormann's functional test, the 8255 PPI wired to the
keyboard matrix and field sync, MC6847 mode decode, expansion LUT and row
generation for all nine modes, the character ROM, and §15.1's golden images in
`test/golden/`, checked by eye before they were committed.

M3's code exists: the flyback-split field loop (`atom_run_field`), the §4.2
snapshot pool, the §8.4 dirty-band presenter on core 1, and drivers for the
southbridge and LCD. Verified on a Plus 2 W on 2026-09-22: the test pattern's
four corners, colour order and orientation were checked by eye on the panel;
present times are measured and recorded in design.md §8.4 (full redraw
11.5 ms, wire-bound); the southbridge answers with zero I²C errors.

M4 is done: the Atom boots on the board. Verified on a Plus 2 W on
2026-09-22: ROMs load off SD with matching SHA-1s, `PRINT 2+2` typed on the
PicoCalc keyboard answers on the panel, the cursor shows, and `CLEAR 0` +
`PLOT` draws an SG6 element. On the host, `test_boot` runs the real MOS
through the southbridge event path. The keyboard matrix and the VRAM byte
wiring (bit 7 `INV`, bit 6 SG6) were both settled by executing the ROMs
(§16). The 6522 VIA exists and is fitted by default, because the MOS hangs
before its first prompt without it. After `CLEAR 0` the cursor is
invisible over graphics cells; that follows from the wiring, not a bug.

M5 is done: the Atom has sound. PC2 is integrated into PCM by a box filter at
the exact rational sample period (`beeper.c`, design.md §9.3), and core 0
paces the guest on the PCM queue in place of the microsecond timer (§12.2).
On the host, `test_audio` checks every sample against an independent model of
a guest-executed square wave, and measures its pitch. `test_boot` rings the
real MOS bell: 387.64 Hz measured, against 387.60 Hz from the cycle count of
the loop at `#FD18`. On a Plus 2 W on 2026-09-22 a BASIC loop rang the bell
continuously for 10 minutes. Underruns and late refills stayed at zero, and
the consumed sample rate measured against the microsecond timer held at
36,620–36,621 Hz. By ear, the bell was heard on the speaker and read as
~387 Hz on an uncalibrated phone app.

M6 is done: tape phase 1, snapshots and the menu. The trap is on the MOS's
own OSLOAD/OSSAVE handlers, `#F96E` and `#FAE5`, read off the kernel ROM
(§11.2, §16). The CPU stalls there, like a 6502 with RDY low, while the
port serves the request. The trap then leaves page zero, the registers and
port C as the ROM would, and `test_tape` holds that to the ROM's own routines
run over a captured byte stream. Snapshots
(`snapshot.c`, §11.5) carry no ROM bytes, only their hash, and load in two
passes so a bad file changes nothing; `test_snapshot` restores mid-program
and requires the same state 150 fields on. On a Plus 2 W on 2026-09-22
Galaxians loaded off the card as `.atm` and was played, `SAVE`/`LOAD`
round-tripped, snapshots saved and restored from the menu, and a tape
chosen in the menu loaded by `LOAD ""`. REPT is `Tab` (§10.3), not an Alt
chord: a key pressed with Alt down comes from the Alt layer.

M6b is done: game keymaps (design.md §10.5). A layout is an overlay of
canonical codes on the standard map, chosen in the menu's `KEYS` item, read
from `/atom/keymaps/*.map` or built in (Games, for Galaxians and the like).
Built-in layouts name no game; a card file's `tapes` line may select its
layout when that tape loads. `test_keymap` checks the overlay and the parser;
`test_boot` has a BASIC loop read ports B and C while keys are held under a
layout. On a Plus 2 W on 2026-09-23 Galaxians was played with the layout,
moving and firing at once, and Bouncing Babies with a card file chosen by its
tape load.

M7 is done: the perf pass. The heartbeat's `perf` line reports how much of
core 0 the guest takes, the headroom (guest cycles per microsecond inside
`atom_run_field`) and host cycles per guest instruction. `tools/perf-run.sh`
types four workloads at the guest and `tools/perf-summary.sh` reduces the
logs. Measured on a Plus 2 W on 2026-09-23 (design.md §6.3): 158–218 host
cycles per instruction, 35–46 % of core 0, headroom 2.2–2.9×. That is 3–4×
the old estimate. Hot code moves to SRAM in tiers (`src/core/hot.h`), and
tier 2 ships: 1.12–1.19× for 25 KiB. Core 1's `sleep_us` was taking an
alarm IRQ on core 0 every 20 µs; replacing it was worth 1.11× on its own
(hardware-notes.md §9.7).

M8 is done: tape at signal level. A `.uef` (gzipped or not, `inflate.c`) is
walked into half-cycles (`uef.c`) and played onto port C bit 5 in guest
cycles (`cassette.c`), with bit 4's 2.4 kHz reference beside it. Both are
brought up to date when port C is read, not per instruction. While a UEF is
in the deck the OSLOAD trap stands aside, and the deck follows the stock
kernel's cues: it stops at `PLAY TAPE`, starts on the key that answers it,
and stops when OSLOAD returns, unless the load was a `*RUN`. While the tape
plays, core 0 runs the guest unpaced (turbo, 2.7–2.8×) and feeds the PCM
queue silence. `test_cassette` records the ROM's own `SAVE` off port C,
decodes it into a UEF and loads it back through the ROM's `LOAD`. On a
Plus 2 W on 2026-09-23 Chuckie Egg's two-part UEF loaded through its own
BASIC loader and was played. Two findings: **`LOAD ""` is the ROM's nameless
format, not "the next file"** (the menu names a UEF's first file), and games
want RAM at `#4000`–`#7FFF`, now fitted by default (design.md §7.2). The port
C hook costs 3.5 % on scrolling, measured against a control build (§6.3).
M9 is done: AtomDOS and the 8271 (`i8271.c`, design.md §11.4). The
registers were read off the DOS ROM, not the old doc: `#0A00`–`#0A02`, data at
`#0A04`, and INT on **NMI** through `#0200` (`#E87B`). The chip knows each
drive's geometry and asks the port only for bytes, a track at a time. Core 1
serves that off `/atom/discs/` in the tape call's park/handoff (`discio.c`).
`atom_run` stops its slice at the chip's next event, so the FDC costs nothing
per instruction. READY follows the head load, and that is how the DOS knows to
re-read a catalogue after a disc change (`#E731`). `test_disc` runs the real
DOS: `*DOS`, `*CAT`, `*LOAD` across tracks, `*RUN`, `*SAVE`,
`DISK PROT`, drives 1 and 2, disc changes, and a snapshot restored mid-session.
`PICO_ATOM_DISC=path PICO_ATOM_DISC_RUN=NAME` also loads and runs a BASIC
program off a real image. The DOS is dormant until `*DOS`, the kernel's own command for `#E000`, as on
the real machine; commands follow the Acornsoft Atom Disc Pack manual
(`*LOAD GALAXI`, no quotes needed). Verified on a Plus 2 W on 2026-09-23:
`*CAT`, `LOAD`/`RUN` of a game off an image, `*SAVE` listed afterwards, a disc
changed from the menu noticed, Galaxians played off `games1.dsk`. A track takes
17–19 ms to read off the card and 25–27 ms to write, with zero underruns.
`PICO_ATOM_BOOT_DISC` puts an image in drive 0 for a UART-driven run.

M10 is done: the whole 6522 (`via6522.c`, design.md §7.4) and
the display's look (§8.7). The VIA gained both ports' input latches, CA1/CA2/
CB1/CB2 in every PCR mode, T1's PB7 output, T2 counting PB6 pulses, and the
shift register in all eight modes. None of that is wired to anything on an
Atom: the archive's 5,610 files never enable it, and the AGD games' ACR `#E0`
only needs the T1 frame clock M4 already had. The outside world is
`via6522_set_ca1()` and its kind. The new state is in bytes the snapshot had
reserved, encoded so that zero means reset. The menu's Display page switches a
mono palette (the VDG's luminance levels, off the datasheet's figure 10) and the
VDG border (black in text modes, green or buff in graphics). A third
setting, off by default, puts text on the datasheet's dark green or dark
orange instead of black; its level is a guess (§16). The presenter
fills the border only when its colour changes; with the border off it never
fills it. Verified on a Plus 2 W on 2026-09-23: both settings were switched from
the menu and seen on the panel. As first built, the VIA cost 2.5–4 % on every
perf workload against an M9 control. Its tick now counts T1 and one countdown
to T2's or the shift register's next event, so `t2` and `sr_timer` lag between
events; call `via6522_sync()` before reading them from outside. M10 now runs
3.6–6.2 % faster than M9 (§6.3).

M11 is built (design.md §17). Verified on a Plus 2 W on 2026-09-26: a
new tape made from the menu, a BASIC program `SAVE`d onto it and after a power
cycle `LOAD`ed and `RUN`; the status line's deck state, position and `D0`,
cleared at once by BREAK (a reset now unloads the 8271's head); settings
saved from the menu, the tape among them, back after a power cycle.
**Recording at signal level** (§11.3): with a UEF in the deck the OSSAVE trap
stands aside too, and `cassette.c`'s recorder reads port C bits 0–1 back as
half-cycles, on port C writes only, and decodes them into &0110/&0100/&0112
chunks appended to the deck's buffer. The cues are `RECORD TAPE` (`#FC40`,
A = 6), its key (`#FC79`), and OSSAVE's exits `#FB39` and `#FAB9`, **not**
`#FB78`, which runs after every block. At the exit the CPU stalls on
`TAPE_RECORDED` while core 1 writes the image through `<tape>.new` and a
rename. A read-only or gzipped UEF is protected. The writer's pause between
bytes is left out of the image rather than written as &0110. **The status
line** (§8.2): `atom_status_t`, six bytes in each snapshot, formatted by
`status_format()` and drawn by `display_status()` only when its text changes.
**Save settings** (§11.6): `settings_rewrite()` edits the user's text,
refuses a duplicate key, and parses its own output back before `settingsio`
writes it through `/atom/pico-atom.new`. Settings go to the card, not to
internal flash; the emulator writes no flash at all. On the host,
`test_cassette` records the ROM's `SAVE`, appends a second file, loads both
back by name, and refuses a protected tape; `test_settings` and
`test_status` hold the rest. Also verified on the board: the status line
with the border on and off and in mono, a read-only tape refusing, the saved
file keeping the user's comments, and the recorder's hook costing nothing
measurable, M11 within 1 % of the tree before it (§6.3). Not checked: the
recorded `.uef` in another Atom emulator.
`-DPICO_ATOM_BOOT_NEW_TAPE=ON` boots with a new tape in the deck, so a
recording can be driven over the UART.
`-DPICO_ATOM_BOOT_CLOCK=2` and `-DPICO_ATOM_BOOT_PERF=ON` set the clock and
the perf line over the settings file, for the same reason (M12).

The settings file (design.md §11.7): `/atom/pico-atom.cfg` sets what the
machine powers up with: screen, border, background, status line, perf line, backlight, volume, keys, tape, turbo,
drives 0 and 1, upper RAM, AtomDOS, the clock, the utility ROM, the host clock and the time zone. `settings_default()` is
where every default lives. Core 1 reads the file once, before the ROMs, and
re-runs `atom_init` with its machine configuration while core 0 waits. A wrong
line is skipped, and the first problem goes to the menu's status row. The
emulator writes the file only from the menu's *Save settings*, which edits it
in place, keeping the user's comments and lines (§11.6). On a Plus 2 W on 2026-09-24 a card without the
file booted on the defaults; by 2026-09-26 a card with one had been tried on
the board, and its settings took.

The field follows the VDG's 262 lines and ends where the next active line
begins, and BASIC's `RND` is seeded from the board (design.md §12.1, §7.2).
On a Plus 2 W on 2026-09-24 ASTEROI showed its rocks, which it had not with
a zero seed and a snapshot at `FS`'s rise, and `RND` differed across power
cycles.

M12 is built (design.md §13.1, §12.1, §17), and checked on the host on
2026-09-26. On a Plus 2 W the same day the four perf workloads ran at 2 MHz
with zero underruns and zero late refills (design.md §6.3), and M12 at 1 MHz
was within 0.7 % of M11. The Machine page, the About page, Pause and the
perf line were then checked by hand on the board, and about ten minutes paused
left zero I²C errors. It adds the Machine page
(RAM, a 1 or 2 MHz clock, AtomDOS and the utility ROM, applied by
`machine_power_on()`, a power-on restart that checks the card's ROMs first
and refuses rather than leave a broken machine), the About page, a perf line
in the top band (`display_perf`, `status_perf_format`), and Pause on
`Alt`+`P` (`HANDOFF_PAUSE`), which dims the backlight. `|`, BASIC's OR, and
the other shifted `@ [ \ ] ^` are mapped (§10.3): `PRINT 5|3` answers 7.
**A 2 MHz guest** is `atom_config_t.clock_mhz`: what is fixed in wall time
(the field, the beeper's period, port C bit 4, a UEF's half-cycles, the
8271) is worked out from it in `atom_init`, and the VIA and software loops
simply run faster. **The MOS cannot read a tape at 2 MHz** and can write
one, settled by executing it (`test_cassette_2mhz`, §16), so the deck plays
only at 1 MHz and says `NEEDS 1 MHZ`. A snapshot records the clock in bit 7
of its configuration byte and refuses the other clock (`SNAP_OTHER_CLOCK`).
Snow and the scaled display are dropped.

M13 is built (design.md §3.2, §6.3, §12.1). **The host clock is a
setting**: `host_clock = 150 | 300` in the settings file, and *Pico clock* on
the Machine page. `main()` sets 150 MHz, reads the file on core 0 before
stdio or any peripheral is up, and only then moves to 300. `board_init_clocks()`
raises the rail to 1.20 V, then **doubles the flash's QMI clkdiv and RX delay
from SRAM**, so flash stays at the bootrom's 50 MHz (clkdiv 3 → 6), then moves
the PLL. Audio's PWM divider is `clk_sys / 150 MHz`, so the sample rate does
not move. The Machine page cannot change the clock under running peripherals:
*Apply* with the Pico clock changed writes the staged machine and
`host_clock` into the settings file and restarts with the watchdog. **A 4 MHz
guest** (`clock = 4`) runs only on a 300 MHz host; on 150 it runs at 2 and the
status row says so. A 4 MHz snapshot sets byte 89 and says version 2, and a
1 or 2 MHz one is still M12's version 1 byte for byte. The tape deck plays at
1 MHz only, as before. Measured on a Plus 2 W on 2026-09-27: the four perf
workloads at 4 MHz on 300 took 62–85 % of core 0 with zero underruns, the
same as 2 MHz on 150 (§6.3), and §15.3's soak passed there on USB and on
battery. The Machine page's clocks were checked by hand the same day.
`-DPICO_ATOM_BOOT_HOST_MHZ=300` sets the host
clock over the settings file, for a UART-driven run. Each heartbeat ends with
the battery gauge and the die temperature (`battery 100% charging, 23 C`).
**Charging proves USB power; its absence does not**: the bit clears once a
full battery has finished charging with USB still in (hardware-notes.md §6).
**The build says `pico2` (RP2350A) but the board is an RP2350B**, so the
temperature's ADC input is chosen from `SYSINFO_PACKAGE_SEL` at run time,
not from the SDK's `ADC_TEMPERATURE_CHANNEL_NUM` (hardware-notes.md §8.1).

**VIA port B on the GPIOs** (design.md §7.4, `portb.c`): the user port on
the free pins, set up from the Setup page. It is push-pull like the
6522, with pulled-up inputs. It is off by default in the development build and
on in the build that ships, `-DPICO_ATOM_UART=OFF`, which has no UART. On a
Plus 2 W on 2026-09-28, in both builds, an LED was switched from BASIC, and
GP2 grounded read as PB0 low.

**Menu keys** (design.md §13): `F1`–`F5` open Tapes, Discs, Snapshots,
Setup (was Input/Output) and Machine straight from the Atom or Pause, and
closing the page goes back to the Atom; `Alt`+`H` opens a page of the keys
and `F10` the About page. They are `KM_MENU` entries whose row is the page
(`KM_PAGE_HELP` for the keys, `KM_PAGE_ABOUT` for About). Inside the menu they do nothing. The About page shows the
die's temperature on the chip line. Verified on a Plus 2 W on 2026-09-28;
`F10` to About on a Pico 2 W and a Plus 2 W on 2026-09-30.

**Two key fixes and a tape fix** (design.md §10.2): Insert is `Enter` or
`I` by whether Alt was down when it arrived, so an `Alt`+`I` let go Alt
first no longer eats the next `Enter`; Shift and Ctrl releases wait
`ATOM_KEY_MIN_FIELDS`, so a tap reaches the guest; and a rewind leaves the
tape stopped. Verified in the release build on a Pico 2 W on 2026-10-04:
`Alt`+`I` then `Enter`, and a rewind while playing. The Shift tap is
checked on the host only.

**The PicoCalc shell** (`third_party/picocalc-shell/picocalc_shell.h`):
the menu's *Exit to shell* reboots into it through UF2 Loader's stage3
(design.md §13), and files on the card are stamped with the time it keeps
in the always-on timer, at its local offset (`get_fattime()` in `rtc.c`,
§11.1). With no clock set the time is a DS3231's on GP4/GP5, in the
settings file's `timezone` (a POSIX TZ string, `tz.c`; UTC by default), and
without one 2026-01-01 00:00. The chip is read **once, at boot, before
`portb_set`**, because port B has its pins by default in the build that ships;
the development build has UART1 there and never reads it. The emulator never
sets either clock. Verified on a Plus 2 on 2026-10-27: settings saved, *Exit to shell*,
and the file's time correct in the shell; and on 2026-12-19 the same from a
DS3231, powered on without the shell, with `timezone` set and port B off.

**The `.uf2` describes itself** (`info.c`, design.md §14): name, version,
description and build date as binary info, for `picotool info` and the shell's
`uf2info`. The version and date come from `cmake/version.cmake` at build time.
Keep the description in `CMakeLists.txt` to 30 characters. Verified with
`UF2INFO` on a Plus 2 on 2026-12-19.

## The two documents

| File | Authority on |
|---|---|
| `docs/hardware-notes.md` | The **host** — PicoCalc wiring, peripheral protocols, timing, measured costs, observed quirks |
| `docs/design.md` | The **guest** and the shape of the code — Atom hardware model, architecture, memory budget, milestones |
| `docs/emulator-lessons.md` | What this project taught about writing **any** emulator on the PicoCalc; standalone, carried to other projects with `hardware-notes.md` |

`hardware-notes.md` and `emulator-lessons.md` are portable: they may cite
each other (`HW §N` in the lessons) but never `design.md` or a source file.

`docs/design.md` uses `§N` to reference `hardware-notes.md` unless it says
otherwise. Preserve that convention when editing; cross-references between the
two documents are load-bearing and there are many of them.

Address notation: **`#XXXX` is a guest (Atom) address, `0x` is a host value.**
The design document is deliberate about this because it discusses two machines
at once.

## Build and test

One CMake source tree, two targets, both under `-Wall -Wextra -Werror`
(`docs/design.md` §14).

```sh
# host: src/core/ with the system compiler, no Pico SDK, under CTest
cmake -S . -B build/host -DPICO_ATOM_HOST=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build build/host -j
ctest --test-dir build/host --output-on-failure

# firmware: needs PICO_SDK_PATH and arm-none-eabi-gcc on PATH
cmake -S . -B build/pico -DPICO_BOARD=pico2 -DCMAKE_BUILD_TYPE=Release
cmake --build build/pico -j          # -> build/pico/pico-atom.uf2

tools/build.sh                       # the same, finding the SDK and toolchain itself
tools/build.sh -DPICO_ATOM_UART=OFF build/pico-release   # the build that ships
```

**Two firmware builds.** The default is the development build: stdio, the
log and typed keys on UART1 (GP4/GP5), which `uart-log.sh`,
`uart-type.sh`, the perf runs and the soak all need.
`-DPICO_ATOM_UART=OFF` is the build that ships. It has no UART: `log_printf`
discards, stdio has no driver, UART keys are compiled out, and VIA port B is on
the GPIOs by default (`PICO_ATOM_PORT_B_DEFAULT`, design.md §7.4). It says
nothing on the UART, so check it on the panel, or read its counters over SWD.

On hardware, with the Debug Probe's SWD and UART both connected:

```sh
tools/uart-log.sh 30 out/run.log &   # capture UART1 first, so the banner is in it
tools/flash.sh                       # program, verify, reset both cores together
tools/uart-type.sh 'PRINT 2+2\r'     # type at the guest over the same UART
```

Characters sent to UART1 are typed at the guest as PicoCalc key events
(`PICO_ATOM_UART_KEYS` in `main.c`). That is how a hardware run is driven
without anyone at the keyboard. Byte `0x1E` is not a key: it plays or stops
the deck. A build configured with `-DPICO_ATOM_BOOT_TAPE=/atom/tapes/x.uef`,
in its own build directory, boots with that tape in the deck, because the
menu cannot be reached over the UART; `-DPICO_ATOM_BOOT_DISC=/atom/discs/x.ssd`
does the same for drive 0. Send slowly: `uart-type.sh` paces at 0.25 s a
character because the MOS takes about eight fields a key.

**Core 0 never calls `printf` after the guest starts.** Its lines go through
`log_printf` into a ring that core 1 drains into the UART FIFO. A blocking
heartbeat costs ~30 ms, and the PCM queue's low-water slack is ~11 ms.

`flash.sh` resets with `reset halt` + `resume`, never `reset run`; the reason is
in the script and in hardware-notes.md §2.7. `uart-log.sh` refuses to open a
port something else is reading — two readers split the byte stream and both
logs come out scrambled. `out/` is ignored scratch space for logs.

Tests whose subject has a clock run twice: `test_field`, `test_audio`,
`test_i8271`, `test_boot`, `test_disc`, `test_tape`, `test_snapshot` and
`test_cassette` are registered again as `<name>_2mhz` and `<name>_4mhz`
with `PICO_ATOM_TEST_MHZ=2` or `4`, which `test_mhz()` (`test_util.h`) and
`guest_boot` read. `guest_boot_at(g, mhz)` builds a machine at a given clock whatever the
variable says.

`test_m6502_functional` runs Klaus Dormann's suite and Bruce Clark's decimal
test, and reports as **skipped** unless the binaries are present.
`./tools/fetch-test-suites.sh` downloads Dormann's into `test/suites/` and
assembles Clark's there from `test/asm/6502_decimal_test.s` (public domain, so
its source is in the tree) with cc65's `ca65`/`ld65` (`brew install cc65`; CI
installs it). The directory is gitignored — the tree ships no binaries it did
not build — and the test finds it without any environment variable. A skip is
not a pass: treat a skipped functional test as an unverified CPU. Clark's test
checks every flag (Dormann's copy checks only A and C), invalid BCD included.

**The trace-diff harness** (design.md §15.1) runs the same ROMs and keys under
our core and under Atomulator, instruction by instruction, and diffs them:

```sh
cmake --build build/host --target atom-trace
tools/trace/build-atomulator.sh ~/Source/hobby/pico/Atomulator   # hoglet67's
tools/trace-diff.py run --keys 'PRINT 2+2\n'
```

It is a tool, not a CTest, because it needs an Atomulator checkout; nothing of
Atomulator is copied into the tree. The two machines' fields differ in length,
so divergences after a keyboard or FS read are expected and counted. `values`,
`path` or an unexplained cycle difference fails it. **Atomulator's timing is
wrong** for zero page,X reads and read-modify-writes, `INC`/`DEC abs,X`,
`CPX #`, `CPX abs` and `TAY` (`ATOMULATOR_ERRATA`): when it disagrees with us on
cycles, check the MCS6500 table before believing it. Keep a key script's lines
under the MOS's line length, and give a command time to finish after RETURN:
the Atom has no type-ahead.

**The soak** (design.md §15.3) is `tools/soak.sh ELF [MINUTES]` on battery,
then `tools/soak-check.py` over the log. It passed on a Plus 2 W on battery
on 2026-09-26: 31 minutes, every counter zero, `rt` never below 0.999; and
again at 300 MHz with a 4 MHz guest on 2026-09-27. Don't
press `R` during a run: while the program has column 9 selected, BASIC's
Escape test (`#C504`) reads `R` as Escape. The shell's `grep` is ugrep, which can
print nothing on these UART logs (CR line endings, a UTF-8 dash in the banner);
read them with Python if a `grep` comes back empty.

## Where things are

`docs/design.md` §14 has the full intended tree. What is built so far:

| Path | Holds |
|---|---|
| `src/core/config.h` | every fixed capacity; §5's budget lives or dies here |
| `src/core/hot.h` | `ATOM_HOT1`/`ATOM_HOT2`: which functions go to SRAM at `PICO_ATOM_RAM_TIER`, with no SDK include |
| `src/core/m6502.*` | the interpreter — switch dispatch, explicit cycle accounting |
| `src/core/bus.*` | `bus_read`/`bus_write` inline fast path, slow path in the `.c` |
| `src/core/i8255.*` | the PPI; generic Intel part, Atom wiring as accessors |
| `src/core/mc6847.*` | mode decode, palette, expansion LUT, row generation |
| `src/core/atom.*` | `atom_t`, the page table, config, the run loop, §4.1's API |
| `src/core/beeper.*` | PC2 → PCM: box filter at the rational sample period, DC blocker (§9.3) |
| `src/core/snappool.*` | §4.2's three-buffer handoff; state machine only, the port holds the lock |
| `src/core/tape.*` | §11.2's OSLOAD/OSSAVE trap, the stall, ATM headers, and the ROM's page-zero leavings; §11.3's deck cues (`tape_at`), found by one table lookup in `atom_run` |
| `src/core/uef.*` | §11.3's walker: a UEF image as half-cycles, in quarters of the base period |
| `src/core/cassette.*` | the half-cycles on port C bit 5 in guest cycles, and bit 4's 2.4 kHz reference; brought up to date on a port C read, not per instruction; the recorder, bits 0–1 decoded into UEF chunks on port C writes |
| `src/core/inflate.*` | gzip into a flat buffer, for UEF images; static tables, not reentrant |
| `src/core/i8271.*` | §11.4's FDC: command/parameter/result, seek against the track register, non-DMA bytes on INT (NMI), READY from the head load; asks the port for sectors, never holds a disc |
| `src/core/snapshot.*` | §11.5's format: explicit fields, CRC, ROM hash, two-pass load |
| `src/core/via6522.*` | the whole VIA (§7.4); fitted by default because the MOS reads its PCR on every character; the lines and PB6 are driven by `via6522_set_*` calls |
| `src/core/keymatrix.*` | held-key set, paced replay of southbridge events into the matrix (§10.2) |
| `src/core/keymap_picocalc.c` | PicoCalc code -> Atom cell; the cells are the kernel ROM's, by execution; the built-in game layouts and the names a `.map` file may use |
| `src/core/keylayout.c` | §10.5's `.map` parser and tape matching |
| `src/core/settings.*` | every default, host and guest, §11.7's parser for `/atom/pico-atom.cfg`, and §11.6's `settings_rewrite` |
| `src/core/status.*` | §8.2's status line: the bytes core 0 puts in each snapshot, and the text; §13.1's perf line (`perf_line_t`) and `PAUSED` |
| `src/core/sha1.*`, `romset.*` | identify ROM images by hash; the slot table from §11.1 |
| `src/port/board.*` | clocks and board identification; 150 or 300 MHz with the rail and the flash's QMI timing moved first (§3.2) |
| `src/port/southbridge.*` | i2c1 register layer; refuses to read `RST` (`0x08`), which resets the MCU |
| `src/port/lcd.*` | panel init, windows, fills, polled-DMA ping-pong blit |
| `src/port/display.*` | the §8.4 presenter; owns the renderer, its LUT, the shadow and line buffers; §8.7's mono palette and border, which it fills only when its colour changes; §8.2's status line, drawn only when its text changes |
| `src/port/sd.*`, `diskio.c` | spi0 SD driver and FatFs's disk layer; FatFs itself is copied from the SDK at configure time |
| `src/port/rtc.*` | `get_fattime()`: the PicoCalc shell's time, or a DS3231's read once at boot (design.md §11.1) |
| `src/port/info.c` | the version and build date in the `.uf2`'s binary info (design.md §14) |
| `src/core/ds3231.*` | a DS3231's registers decoded to seconds since 1970, or refused |
| `src/core/tz.*` | the `timezone` setting: POSIX TZ strings, daylight-saving rules included |
| `src/core/calendar.*` | days to dates and back, for `fattime`, `ds3231` and `tz` |
| `src/core/fattime.*` | local seconds since 1970 packed as a FAT timestamp, clamped to 1980–2107 |
| `src/port/roms.*` | loads `/atom/roms/` into the machine, the utility socket from the settings, keeping each slot's SHA-1; `roms_check`, a restart's first pass; the utility ROM list; the no-ROMs page |
| `src/port/kbd.*` | core 1 drains the southbridge FIFO into an SPSC ring for core 0 |
| `src/port/audio.*` | PWM slice, chained ping-pong DMA, PCM queue; the throttle (§9.4, §12.2) |
| `src/port/log.*` | core 0's UART lines, formatted into a ring that core 1 drains |
| `src/port/storage.*` | mount and unmount the card, once per piece of card work |
| `src/port/tapeio.*` | serves a stalled tape call from `/atom/tapes/`; the tape list and the inserted tape; a `.uef` decompressed into the deck's 64 KiB buffer; a recording written back through `<tape>.new`; *New tape* |
| `src/port/discio.*` | serves the FDC's sector requests from `/atom/discs/` images (`.ssd`, `.dsk`, `.40t`, `.dsd`); the menu's disc list; the image in each drive |
| `src/port/snapio.*` | snapshot slots in `/atom/snaps/`: temp file, publish, recovery on load |
| `src/port/settingsio.*` | reads `/atom/pico-atom.cfg` at boot; the first problem for the menu's status row; *Save settings*, through `/atom/pico-atom.new` |
| `src/port/keymapio.*` | the layouts the menu offers: built-in, then `/atom/keymaps/`; the first parse error for the status row |
| `src/port/portb.*` | VIA port B, the user port, on the free GPIOs (design.md §7.4): push-pull outputs and pulled-up inputs, as the 6522's, the `atom_t.port_b` hook on core 0, and GP4/GP5 taken from UART1 and handed back |
| `src/port/menu.*`, `textpage.*` | the Alt+M menu (§13), drawn as a text page through the renderer; the Machine and About pages (§13.1); *Exit to shell* |
| `third_party/picocalc-shell/` | `picocalc_shell.h`, verbatim from picocalc-shell (`THIRD-PARTY.md`): the reboot into the PicoCalc shell under UF2 Loader, and the time it keeps |
| `src/port/main.c` | core 0's field loop, turbo while a tape plays, core 1's bring-up and live present; `machine_power_on()`, for boot and the Machine page's restart; Pause; the perf line's counters; the park/handoff that gives core 1 the machine for tape calls, the menu and Pause; M3 measurement behind `PICO_ATOM_MEASURE_PRESENT`; `PICO_ATOM_AUDIO=0` for timer pacing |
| `test/host/` | CTest binaries, one per area, plus `test_util.h`; `test_boot`, `test_tape` and `test_snapshot` run the real MOS when `roms/` holds the images |
| `test/host/test_uef.c`, `test_cassette.c` | inflate against the system's `gzip`; the waveform to the cycle; the ROM's own SAVE recorded off port C, decoded, and loaded back by its own LOAD; the same SAVE through the core's recorder, compared with the test's decoder. `test_cassette` writes `m8-two-part.uef`, the hardware check's tape |
| `test/host/test_disc.c`, `test_i8271.c` | the real DOS against an in-memory image, served as `main.c` serves one; the chip's timing and the commands the DOS does not use |
| `test/host/guest.*` | the real machine on the host for those tests: ROMs found by SHA-1, keys typed through keymatrix |
| `test/host/vdg_scenes.*` | the VRAM behind the golden images, shared by the test and `vdg-ppm` |
| `test/golden/` | §15.1's reference PPMs, all nine modes, both colour sets |
| `tools/fetch-test-suites.sh` | pulls the Dormann binary into `test/suites/` and assembles Clark's there |
| `test/asm/6502_decimal_test.s` | Bruce Clark's decimal test, public domain, in ca65 syntax, every flag checked |
| `tools/trace-diff.py`, `tools/trace/` | §15.1's harness: `atom-trace.c` (ours), `atomulator-trace.c` and `build-atomulator.sh` (the reference, built from a checkout), `keyscript.h` (one key script for both), a stub `allegro/allegro.h` |
| `tools/soak.sh`, `soak-check.py` | §15.3's soak: flash, type the program, keep typing, capture; then the verdict from the log |
| `tools/mkfont.py` | character ROM -> `mc6847_font.h`, and `--dump` to proof it |
| `tools/vdg-ppm.c` | renders the scenes to PPM; `vdg-ppm test/golden` regenerates the goldens |
| `cmake/version.cmake` | `pico_atom_version.h` from `git describe` and the day's date, at build time, for the banner, the About page and `info.c` |
| `tools/build.sh`, `flash.sh` | build the firmware with the newest SDK and toolchain under `~/.pico-sdk/` when `PICO_SDK_PATH` is stale; program it over SWD |
| `tools/uart-log.sh`, `uart-type.sh` | capture UART1 to a file; type at the guest over it |
| `tools/perf-run.sh`, `perf-summary.sh` | M7's measurement: one boot per workload, then one line per workload from the heartbeats |

**Device hooks that do not exist yet are marked in place**, as comments
naming a milestone (`/* M6+: ... */` for the expansion port) at the point in
`src/core/bus.c` where the call belongs. Grep for `M[0-9]:` before assuming a device is missing entirely — the
decode is already written and only the device is absent. Keep that convention
when you stub something.

## Conventions

- **A golden image proves nothing until someone has looked at it.** It is
  generated by the code it checks. After `vdg-ppm test/golden`, view every
  image that changed before committing it. On a mismatch
  `test_mc6847_golden` writes `<name>.actual.ppm` to its working directory.

- **Comments cite the document, not the reasoning they replace.** `(§7.1)` or
  `(hardware-notes.md §5.3)` next to a decision that looks arbitrary. The
  cross-references are load-bearing in the docs and they are load-bearing here.
- **Guest addresses are `#XXXX` in comments and `0x` in code**, the same split
  the design document uses.
- **No dynamic allocation in `src/core/`.** State lives in `atom_t` or in
  statically sized buffers from `config.h`.
- **`atom_run` is the seam.** It executes whole instructions until at least the
  requested cycles have elapsed and returns the true count; the caller carries
  the overshoot as debt (`atom_t.budget`). Do not add a "run exactly N cycles"
  variant — the debt-carry pattern is what keeps long-run timing from drifting.
- **Tests use no framework.** `test_util.h` has `CHECK` and `TEST_DONE`; a test
  returning `77` is reported as skipped, which is how a missing third-party
  binary is handled. One binary per area, registered in
  `test/host/CMakeLists.txt`.
- Prefer asserting behaviour by **executing** it over comparing two tables in
  the same repository. `test_m6502_cycles.c` does both, and only the first
  catches an addressing-mode bug.

## Architecture: the parts that are easy to violate

Read `docs/design.md` before writing emulator code. These are the decisions that
a plausible-looking change silently breaks:

- **`src/core/` must not depend on the Pico SDK.** The 6502, bus, 8255, MC6847,
  tape and keymap are portable C with no dynamic allocation, validated on a
  workstation before any hardware exists — the 6502 passes Dormann's functional
  test today. The core building clean on both toolchains is the mechanism that
  keeps SDK dependencies from leaking down, so run the host build too, not just
  the firmware one. `src/port/` is the only place SDK headers belong.
- **The SPI wire is the bottleneck, not the 6502.** A 1 MHz Atom costs a
  measured 35–46% of core 0, about 2× headroom (§6.3); a full-screen redraw measures 11.5 ms against a
  16.7 ms field. Optimisation effort belongs on pixels transmitted, not on the
  interpreter.
- **There is no decoded framebuffer, by design.** The MC6847 image is a pure
  function of 6 KiB of guest VRAM plus five mode bits, so bands are generated
  from a snapshot through a mode LUT straight into DMA line buffers. Adding a
  framebuffer would reintroduce the second copy of the screen this design exists
  to avoid.
- **Power-on RAM is zero-filled and the checkerboard is not modelled.** Real
  hardware comes up with uninitialised RAM showing a checkerboard of `0x00`
  and `0xFF` whose pattern depends on the RAM chips fitted. That is
  per-machine noise no software can depend on, so `atom_init` zero-fills and
  leaves it there. **The exception is BASIC's `RND` seed** at `#08`–`#0C`: a
  shift register that never leaves zero, so the firmware seeds it from
  `get_rand_64()` with `atom_seed_rnd` and `guest_boot` seeds a constant
  (design.md §7.2). Without it `RND` is 0 for ever.
- **Core 0 owns the 6502, 8255 and audio; core 1 owns the LCD, I²C and SD.**
  Handoff is an immutable snapshot with explicit ownership — core 1 never reads
  guest RAM while the 6502 runs.
- **Fixed capacities live in one header** (`src/core/config.h`). SRAM is the
  scarce resource; the budget in §5 is only a link-time fact if capacities stay
  in one place. Check growth with `arm-none-eabi-size build/pico/pico-atom.elf`;
  at M12 `.bss` is 234,348 bytes (~229 KiB), of which 64 KiB is the UEF deck, and `.data`
  ~27 KiB (the SRAM-resident interpreter) of the 520 KiB budget.
- **Copy a machine with `atom_copy`, never `=`.** The page table points into
  `ram[]`, so a struct assignment leaves the copy reading and writing the
  original's memory.
- **`page_t` is exactly two pointers**, with `atom_t.page_flags[]` alongside it.
  Adding a third field pads the descriptor to twelve bytes and puts the page
  table 1 KiB over §5's line for it; the flags are slow-path only, so they do
  not belong in the hot struct.
- **The renderer is not part of `atom_t`.** `mc6847_t` and its 8 KiB LUT live
  in `src/port/display.c` on core 1; core 0 carries VRAM and the port latches,
  and the mode byte is read with `atom_vdg_mode()` at snapshot time. Putting a
  `mc6847_t` back in `atom_t`, or rebuilding a LUT from a bus write, makes
  core 0 rewrite a table core 1 is expanding through — a cross-core race —
  and costs a second 8 KiB LUT (design.md §4.2).

## Hardware invariants that are not negotiable

These come from `hardware-notes.md` §10 and each one cost someone real debugging
time. They apply to every driver in `src/port/`:

- `spi_set_format()` and the `D/CX` write go **before** CS low (the 40 ns
  CS-high rule). Getting this wrong looks like a wiring or clock fault.
- **Never touch the LCD from an interrupt handler.** Timers set flags; drawing
  happens in thread context.
- **Never mask interrupts around a blit.** Audio has a ~3.5 ms refill deadline.
- Audio DMA ring: power-of-two **and aligned**, with the hardware read wrap. On
  re-arm from the IRQ, reset **both** read address and transfer count.
- `DMA_IRQ_0` at priority `0x40`; every function on the refill path behind
  `__not_in_flash_func`.
- Drain the SPI RX FIFO and clear the overrun flag after every DMA blit; restore
  8-bit format.
- **Re-apply the SPI baud rate and the audio carrier after any `clk_sys`
  change.** `clk_peri` does not follow `clk_sys` by default.
- Poll the keyboard from the frame loop, never a timer IRQ; build held-key state
  from press/release events, not from a character stream.
- Count PCM producer underruns **separately** from late DMA refills — one
  counter cannot substitute for the other.
- Prefer `float` over `double`; a stray `2.0` literal promotes a whole
  expression and RP2040 has no FPU at all.
- **Core 1 never calls `sleep_us`/`sleep_ms` in its live loop.** They set an
  alarm whose IRQ runs on core 0, in the middle of the guest
  (hardware-notes.md §9.7); use `busy_wait_us_32`.
- **Build each `PICO_ATOM_RAM_TIER` in its own build directory**, and check
  the image with `arm-none-eabi-nm`: a reconfigure in the same second as the
  last compile leaves stale objects (hardware-notes.md §9.8).

## Two things to be careful about

- **`docs/design.md` §16 is a list of unverified constants.** Rows marked
  low or medium were written from secondary knowledge. Transcribe them from
  primary sources before they become `#define`s; do not treat the document
  as authoritative for them. The keyboard matrix and the `OSLOAD`/`OSSAVE`
  entry points were settled that way, by executing the kernel ROM.
- **The field is the VDG's 262 lines, and it ends where the next active line
  begins**: 192 active, `FS` low for 32, 38 blank (`config.h`, design.md
  §12.1). The snapshot is taken there, not at `FS`'s rising edge; games
  redraw after `FS` falls, and a snapshot at the rise catches them half done.
- **The field rate is settled: 60 Hz, `ATOM_FIELD_HZ`.** Every Atom, UK ones
  included, sent 60 Hz; owners adjusted their TV's vertical hold to lock to
  it, and BASIC's `WAIT` is one field, 1/60 s. It was `atom_config_t.field_hz`
  while unverified and is a constant now, like the port A bits below. Do not
  make it configurable again.
- **The port A mode bits are settled: `A/G` is bit 4**, `GM0`–`GM2` are bits
  5–7, read off the Atom circuit diagram. §2.3 had this right and §2.4 had it
  backwards; §2.4 has been corrected and §16's row now records the answer. The
  constants are `VDG_PORT_A_*_BIT` in `mc6847.h`. This was runtime
  configuration while it was unverified and is a constant now that it is not —
  that is the intended lifecycle for a §16 item, not an exception to it.
- **No ROM binaries in the tree.** Acorn's ROMs are copyrighted; the user
  supplies them on SD card under `/atom/roms/`. `README.md` says which five
  files, where to get them (hoglet67's Atomulator) and their SHA-1s;
  `design.md` §11.1 maps them onto the §2.2 address map. The repo-root
  `roms/` is a workstation staging area — ignored except for its `README.md`,
  and nothing reads it at run time.
- **The MC6847 character ROM has a layout that is easy to get wrong.** It is
  `src/core/mc6847_font.c`, a flat `const uint8_t font_6847[768]` with an
  `extern` in the matching `.h`. It is **XRoar's `src/mc6847/font-6847.c`
  taken verbatim**, byte-identical bar the comment header, under the
  GPL-3.0-or-later — keep the attribution in that header and in
  `THIRD-PARTY.md` if you ever regenerate it, since `mkfont.py` emits its own
  banner and would drop it. Three things about the layout:

  - A glyph is **5 px wide in bits 5..1**, and the byte is drawn as it
    stands, bit 7 leftmost: the glyph lands in columns 2..6, with two spacing
    columns on the left and one on the right. Bits 7, 6 and 0 are unused. Do
    not shift it — that puts every character against the left edge of its
    cell, which is how the shift was found and removed.
  - The 7 glyph rows sit at **rows 3..9** of the 12-row cell.
  - Glyph order is the **MC6847's own, not ASCII**: index 0–31 are `$40`–`$5F`
    (`@A`–`Z[\]^_`), index 32–63 are `$20`–`$3F` (space onwards). Use
    `mc6847_glyph_ascii()` rather than open-coding it.

  `test_mc6847.c` asserts all three against the data itself, so a differently
  laid-out ROM fails loudly instead of rendering plausible-but-wrong glyphs.

  **A screen of `@` is correct, not a bug.** Glyph 0 is `@`, so zeroed VRAM
  renders as `@` throughout until the MOS clears the screen by writing spaces.
  Do not make the renderer substitute blanks — that would hide a ROM that
  never cleared the screen, and there is a test pinning the behaviour.
  `MC6847_GLYPH_SPACE` exists for tooling that wants a legible blank page,
  such as the `vdg-ppm` font sheets; the emulator never uses it.

  Both builds detect `src/core/mc6847_font.c` by existence, compile it in, and
  define `PICO_ATOM_HAVE_FONT`. Without it alpha mode draws a hollow box per
  cell and says so at boot. **Do not fabricate a font**; §16 wants it
  transcribed and then verified by image:

  ```sh
  ./tools/mkfont.py src/core/mc6847_font.c --dump   # proof glyphs as text
  ./build/host/test/host/vdg-ppm out/               # render sheets to PPM
  ```

## Measurement discipline

Most performance figures in `docs/design.md` are now measured on a Plus 2 W
(§5's SRAM, §6.3's interpreter, §8.4's presents, §9.4's audio), and each says
when and on what. Any that are still arithmetic estimates from
`hardware-notes.md` are labelled as such. When replacing one with a real number (`hardware-notes.md` §9.1): profile in the
mode you ship, carry a control quantity that should not change, expect ~2 %
run-to-run spread, compare on one board, and write results to a file — a number
on a 320×320 panel cannot be copied off it.
