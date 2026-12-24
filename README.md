<a href="https://frank2350.com/"><img src="https://raw.githubusercontent.com/rh1tech/frank/master/.github/frank-banner.svg" alt="FRANK: small boards that run old computers and consoles. frank2350.com, rh1.tech, by Mikhail Matveev" width="100%"></a>

<p align="center"><a href="https://frank2350.com/"><b>frank2350.com</b></a> · <a href="https://frank2350.com/firmware">All firmware</a> · <a href="https://rh1.tech/">rh1.tech</a></p>

# frank-xt8086

Firmware for the **xt8086 beta** board. An RP2350B plays the entire
chipset (memory, video, timer, interrupt controller, DMA, floppy, IDE,
serial) for a real Intel 8086 or NEC V20 on the same PCB.

The 8086 is not emulated. It fetches, it drives ALE, RD and WR, and a PIO
state machine on the RP2350B answers every bus cycle within a wait state.
Everything the CPU thinks it is talking to is software.

Written by Mikhail Matveev, <xtreme@rh1.tech>, https://rh1.tech.
Copyright (c) 2026.

![GLaBIOS booting DR-DOS](docs/screenshots/boot.png)

It grew out of the [RP8086](https://github.com/xtremespb/RP8086)
prototype, which ran the same idea on a WeAct RP2350B module wired to a
breadboarded 8086. The logic started there; the structure, the pin map,
the toolchain and the console belong to this board.

## Quick start

```sh
make hooks          # once, per clone
./build.sh          # build
./swd_flash.sh      # flash through the Debug Probe on J6
./capture.sh view   # watch the board's HDMI output
```

## What it provides the 8086

| Part | Model | Notes |
|------|-------|-------|
| RAM | 736 KB | in the external QSPI PSRAM; 640 KB with an EGA/VGA or Hercules card |
| Video | CGA / Tandy, Hercules, EGA/VGA | MC6845 CRTC, 64 colours out of a 6-bit ladder; the EGA/VGA card brings its own video BIOS at 0xC0000 |
| Sound | PC speaker, AdLib (OPL2) | mixed into a stereo PWM DAC |
| RTC | MC146818 CMOS | backed by the board's DS3231 |
| Mouse | Microsoft serial | a USB mouse, on COM1 |
| Card | DOS drive H: | the microSD itself, through a network-redirector driver |
| PIC | 8259A | |
| PIT | 8253 | |
| DMA | 8237A | |
| FDC | 8272A | two floppy images off the microSD |
| HDD | XT-IDE | one image off the microSD |
| UART | 16550 | COM1 at 03F8; carries a Microsoft serial mouse |
| BIOS | GLaBIOS | 8 KB at 0xFE000, plus XTIDE Universal BIOS at 0xC8000 |

Disk images are chosen in SETUP and stored on the card; see
`src/ui/setup_menu.c`.

## Using the board

### Connecting it

- **HDMI** on J12, or **VGA** on J11. Both are live at once; the picture
  is 640x480.
- **Sound** comes out of the 3.5 mm jack, the HDMI audio and the on-board
  speaker, in stereo.
- **microSD** in J4, FAT32. The firmware keeps everything under `/XT/`.
- **USB keyboard and mouse** on the board's USB host port. The mouse
  becomes a Microsoft serial mouse on COM1 (load `CTMOUSE` or any other
  serial-mouse driver in DOS).
- The **Debug Probe** on J6 for flashing and debugging.

### The card

Everything lives in `/XT/` on the card:

| File | What |
|------|------|
| `/XT/fdd0.img`, `/XT/fdd1.img` | floppy images for A: and B: (the defaults; any `.img` can be chosen) |
| `/XT/hdd0.img` | the hard disk image for C: |
| `/XT/xt8086.cfg` | the settings SETUP saves |
| `/XT/SETCLOCK.COM`, `/XT/SETRTC.COM` | written by the firmware at every boot; see below |

With no card, or nothing chosen, drive A: falls back to the built-in
bootOS, so the machine always reaches a prompt of some kind.

### Starting up

The splash screen reports what the firmware found (CPU, RAM, card,
images) and waits four seconds. **DEL** opens SETUP; any other key boots
at once; with no key it boots by itself, so a board with no keyboard
still reaches the BIOS.

### Keys

| Key | What it does |
|-----|--------------|
| DEL on the splash | SETUP |
| Win+F11 | The drive menu: change or eject floppies and the hard disk while the machine runs |
| Win+F12 | SETUP, over the running machine |

The Win key never reaches the guest, so neither chord interferes with
DOS or a program. Everything else goes to the 8086 as XT scancodes.

### SETUP

Up and Down move, Enter picks or changes, Esc leaves without saving.

| Item | What it does |
|------|--------------|
| CPU frequency | 1, 4.77, 6 or 8 MHz |
| Video card | CGA/Tandy, Hercules or EGA/VGA |
| CGA monitor | Auto, RGB or composite colours |
| Sound | PC speaker and AdLib on or off |
| Date and time | Sets the battery-backed clock |
| Floppy A:, Floppy B:, Hard disk C: | Opens a file browser on the card to pick an `.img` |
| Save and exit | Writes `/XT/xt8086.cfg` and restarts the 8086 with the new settings |

In the drive menu (Win+F11), Enter changes an image, DEL ejects it, and
changes take effect immediately without a restart.

## Layout

```
src/
  core/      the bus, the clock, the memory map, the port map, the state
  chipset/   the emulated parts: 8237, 8253, 8259, 8272, 16550, XT-IDE
  drivers/   video, graphics, microSD, FatFs, USB HID host, PSRAM
  ui/        SETUP, the file browser, the serial console
  app/       main.c, the linker script, the top-level CMakeLists
boards/      the SDK board header — console and default SPI live here
roms/        the BIOS images welded into the binary
docs/        the pin map, and the datasheets the models were written from
tools/       the attribution checker the hooks and CI share
```

`boards/` sits outside `src/` because it is configuration the build reads,
not code the firmware compiles: `PICO_BOARD_HEADER_DIRS` points the SDK at
it, and the SDK expects to find it at the repository root. `roms/` is
outside for the same reason — those bytes reach the binary through an
`.incbin` in `src/core/state.c`, resolved against the repository root.

`src/core/` and `src/chipset/` are separated on one line: a chip model is only the
behaviour, and the bytes it acts on live together in `src/core/state.h`. The
port decoder in `src/core/ports.h` dispatches to all of them from one switch,
which is why it needs them all in one place.

Most of `src/core/` is header-only, and deliberately. `memory.h` and `ports.h`
are on the read and write path of every bus cycle and have to inline into
the two PIO interrupt handlers in `cpu_bus.c`; a library boundary between
them would be a function call per cycle at six megahertz.

## Building

```sh
./build.sh
```

`src/app/CMakeLists.txt` is the top of the build — `cmake -S src/app -B build`
if you would rather drive it directly. Options, all settable as
environment variables to `build.sh`:

| Variable | Default | What it does |
|----------|---------|--------------|
| `CPU_SPEED` | `504` | System clock, MHz. **See below.** |
| `PSRAM_SPEED` | `166` | Ceiling for the QSPI PSRAM clock, MHz |
| `UART_CONSOLE` | `OFF` | Console on UART0 (GP44/45); audio drops to mono |
| `SERIAL_CONSOLE` | `OFF` | Mirror the text screen over UART0, accept keys (needs `UART_CONSOLE=ON`) |
| `BUS_TRACE_PIN` | unset | GPIO that goes low on an unmapped access |
| `BEEPER_SWEEP` | `OFF` | Boot sweep for finding a buzzer's resonance |
| `CLEAN` | `0` | Delete the build tree first |

### CPU_SPEED is load-bearing

504 MHz is not an overclock for show. **At 252 MHz this firmware does not
run the 8086 at all**: SETUP draws, autoboot fires, and the screen goes
black. Halting the target there shows PIO0 SM0 with both `TXSTALL` and
`RXSTALL` set and its RX FIFO backed up — the Arm side is not servicing
bus cycles fast enough, and the CPU never gets past its first fetches.
504 MHz boots GLaBIOS, XTIDE and DR-DOS reliably.

This is measured on this board, twice each way. If the bus handlers get
faster, retest before assuming a lower clock is available — a 252 MHz
build needs no `vreg_set_voltage(VREG_VOLTAGE_1_65)` and would be a real
gain in margin and heat.

## The bench toolset

Three things plug into the board, and there is a script for each.

### SWD — flashing and debugging

A Raspberry Pi Debug Probe on **J6** (pin 1 SWDIO, pin 2 GND, pin 3
SWCLK). This is the preferred path and the default:

```sh
./swd_flash.sh                  # program, verify, reset, run
./swd_flash.sh --reset-only     # just restart what is already there
./debug.sh                      # build, flash, break at main, run under GDB
./debug.sh openocd              # server only
```

SWD does not care what the target is doing, so a firmware that has faulted
into lockup still takes a new image without anyone touching the board.
`./flash.sh` is the USB-BOOTSEL fallback for when no probe is attached.

Note that the image is `copy_to_ram`, which confuses software breakpoints
set before the copy runs — `monitor reset halt; load; break main` in that
order, as `debug.sh` does it, rather than breaking on a reset vector.

### UART — the console

**Off by default.** On the current board GP44 is the right audio channel
(PWM_R), and a UART there plays every `printf` as crackle in the right
channel and the speaker. A default build is stereo and `printf` goes
nowhere. `UART_CONSOLE=ON ./build.sh` puts UART0 back on GP44/45 for the
J1 board (or a bodge wire), and the audio drops to mono on GP46.

With it on, stdio is **UART0 on J1** at 115200 8N1: pin 1 TX, pin 2 GND, pin 3 RX.

```sh
./console.sh                    # picocom or screen on the probe's CDC port
./console.sh /dev/cu.usbmodem1234 115200
```

The Debug Probe carries a UART alongside CMSIS-DAP and enumerates it as a
CDC port, so one cable does both jobs — probe UART TX to J1 pin 3, probe
UART RX to J1 pin 1, grounds common.

This is the single biggest thing the new board changes. On the prototype
the console needed the USB controller as a CDC device and a USB keyboard
needed it as a host, so every build was one or the other; here J1 is a
real UART and both are live at once.

A default build prints a boot banner and then only reports events — mode
changes, missing images. `SERIAL_CONSOLE=ON` adds a screen mirror and
keystroke injection on the same line, which is how to drive the machine
with no keyboard attached. It is **off until you turn it on**, by these
single-key commands:

| Key | Does |
|-----|------|
| `` ` `` | toggle the 80x25 screen mirror |
| `C` | toggle CTTY mode — typing goes to the emulated COM1 instead of the keyboard |
| `R` | reset the 8086 |
| `B` | reboot the RP2350 into BOOTSEL |
| `M` | dump memory from a base address you are prompted for |
| `V` | dump video memory from a base address |

Anything else you type is translated to XT scancodes and handed to the
BIOS as a keypress, arrow keys included.

The mirror sends CP437 bytes raw, so a terminal set to UTF-8 renders the
box-drawing characters as replacement glyphs. Set the terminal to CP437
or latin-1 if that matters; the text is legible either way.

### HDMI capture — seeing the screen from a script

The VGA ladder feeds an MS9288A (U16) which drives J12; a MACROSILICON
MS21xx USB capture stick on the far end of that cable enumerates as
`USB Video` and gives **640x480 at 30 fps** in UYVY — enough to read an
80x25 text screen.

```sh
./capture.sh                    # one frame to out/screen.png
./capture.sh shot out/foo.png
./capture.sh clip 10 out/b.mp4  # ten seconds
./capture.sh view               # live preview
./capture.sh modes              # what the stick will give you
```

This makes "did it boot" a question a script can answer. The screenshots
in this README came out of it.

## Console and video, as booted

| | |
|---|---|
| ![splash](docs/screenshots/splash.png) | ![SETUP](docs/screenshots/setup.png) |
| The splash reports what was found, not what was configured | SETUP |
| ![browser](docs/screenshots/browser.png) | ![DR-DOS](docs/screenshots/drdos.png) |
| Picking an image, or ejecting | DR-DOS 8.1 off the microSD |

The splash holds for four seconds and then boots. Pressing a key during
it opens SETUP; nothing else does, so a board with no keyboard attached
always reaches the BIOS. The prototype only auto-booted in its
serial-console build, so a release image on a keyboard-less board sat on
the menu for ever.

`DEL` on a drive row ejects it, and the file browser's first entry does
the same. Before, `ESC` in the browser wrote an empty path into the
setting and returned "cancelled" — so cancelling a browse silently
ejected the drive, and that was the only way to eject at all.

## Toolchain

- Pico SDK 2.2.0 with the TinyUSB submodule checked out. `sdk_env.sh`
  finds it — an exported `PICO_SDK_PATH` wins only if it actually
  contains an SDK, because a stale export onto an unmounted volume is a
  confusing way to fail.
- Arm GNU Toolchain 14.x (`arm-none-eabi-gcc`)
- CMake 3.13+
- OpenOCD with `cmsis-dap` and `target/rp2350.cfg`
- `picotool` for the USB path, `ffmpeg` for capture, `picocom` or `screen`
  for the console

## Known rough edges

Carried over from the prototype and not yet addressed:

- **About 180 compiler warnings.** Two are worth fixing first: `i8259_read()`
  and `i8272_readport()` both reach the end of a non-void function, which
  is undefined behaviour on a path the BIOS can take.
- The chip models have no bounds checks on register indices.
- `settings_s` stores three 256-byte paths and is written to the card as a
  raw struct dump with no checksum.
- Comments and identifiers are a mix of English and Russian.

## The DOS-side tools

`tools/dos/` holds two small `.COM` programs, assembled with NASM and
welded into the firmware, which writes them to `/XT/` on the microSD at
every boot so they always match the CMOS emulation they talk to.

| Tool | Does |
|------|------|
| `SETCLOCK.COM` | reads the CMOS RTC at 70h/71h and sets the DOS clock |
| `SETRTC.COM` | the reverse: stores the DOS date and time into the RTC |

They exist because GLaBIOS is an XT BIOS and an XT had no CMOS clock, so
it does not read one — DOS otherwise starts at midnight on every boot
regardless of the battery-backed DS3231 on the board.

**Installing them.** DOS cannot see `/XT`: the guest only ever sees the
contents of the `.img` files, and `/XT` is the host filesystem those
images live in. So copy them into your boot image — mount the `.img` on
a host machine and copy them in, then add `SETCLOCK` to `AUTOEXEC.BAT`.

The firmware deliberately does not write into the image for you. That
would mean mounting a disk image as a second FatFs volume and modifying
it on every boot, and a firmware that does that will eventually corrupt
one.

**Setting the clock the first time.** A board whose coin cell has gone
flat reports its time as invalid, and `SETCLOCK` will correctly refuse to
act on it. Break the deadlock once, in DOS:

```
DATE            set today's date
TIME            and the time
SETRTC          persist both into the DS3231
```

Writing the clock clears the chip's oscillator-stopped flag, so from then
on the firmware trusts it and `SETCLOCK` restores it on every boot.

## Attribution

This repository's history names the people responsible for it and nobody
else. A co-author trailer naming a tool is not a courtesy — it puts that
tool in GitHub's contributor list, where it stays until the history is
rewritten.

`tools/check-attribution.sh` is the one implementation of that rule, and
everything else calls it. It rejects three things: a credit trailer whose
value names an AI tool, an advertising phrase such as
`Generated with [Claude Code]`, and a machine identity as author,
committer or sign-off.

Tool names are only ever matched **inside** an attribution construct, on
purpose. This is firmware for a machine with a text cursor; a bare word
match would reject `fix: MC6845 cursor blink` while still letting a
hand-written "thanks to my mate Claude" through. `--self-test` covers
both directions and CI runs it before it trusts the patterns.

Four gates, because each one has a hole the next one covers:

| Gate | Catches | Misses |
|------|---------|--------|
| `.githooks/commit-msg` | the message and identity as you commit | `--no-verify`, `git am`, a clone without `make hooks` |
| `.githooks/applypatch-msg` | a mailed patch applied with `git am` | as above |
| `.githooks/pre-push` | every commit about to leave the machine, including ones made with `--no-verify` or before the hooks were installed | a clone without `make hooks` |
| `.github/workflows/ci.yml` | every commit pushed to any branch, and commits authored through GitHub's web surface | nothing — this is the one that applies to everyone |

```sh
make hooks               # once per clone; also runs the self-test
make check-attribution   # scan what this branch adds over the remote
```

`make hooks` is opt-in because git will not let a repository install its
own hooks. That is why CI is the real gate and the hooks are the fast
feedback — and why `build.sh` prints a one-line reminder until they are
installed.

## Author

frank-xt8086 is written by **Mikhail Matveev**, <xtreme@rh1.tech>,
https://rh1.tech. Copyright (c) 2026.

## Credits

- [RP8086](https://github.com/xtremespb/RP8086): the prototype this firmware
  grew from.
- [pico-286](https://github.com/xrip/pico-286) by xrip: the emu8950 OPL2
  port, the AdLib timer approach and the DOS drive redirector's
  filesystem logic.
- [frank-386](https://github.com/rh1tech/frank-386) (formerly murm386),
  built on [Tiny386](https://github.com/hchunhui/tiny386) by Chunhui He:
  the EGA/VGA card and its planar renderer, after QEMU's.
- [emu8950](https://github.com/digital-sound-antiques/emu8950) by Digital
  Sound Antiques: the OPL2 synthesis.
- [VGABios](https://github.com/qemu/vgabios), the LGPL Plex86/Bochs video
  BIOS, rebuilt here for an 8086.
- [GLaBIOS](https://github.com/640-KB/GLaBIOS) by 640KB, the system BIOS.
- [XTIDE Universal BIOS](https://www.xtideuniversalbios.org/), the hard
  disk BIOS.
- [bootOS](https://github.com/nanochess/bootOS) by Óscar Toledo G., the
  fallback boot sector.
- [FatFs](http://elm-chan.org/fsw/ff/) by ChaN and
  [pico_fatfs_test](https://github.com/elehobica/pico_fatfs_test) by
  Elehobica: the file system and the SD card driver.
- [Pico SDK](https://github.com/raspberrypi/pico-sdk) and
  [TinyUSB](https://github.com/hathach/tinyusb).

## Licence

GPL-3.0-or-later. Copyright (c) 2026 Mikhail Matveev.

Third-party code keeps its own terms: FatFs (ChaN, BSD-style), the SD card
and VGA drivers, and the three ROM images in `roms/` — GLaBIOS (GPL-3.0),
XTIDE Universal BIOS (GPL-2.0) and bootOS (MIT). See `roms/README.md` and
the notices in the files themselves.
