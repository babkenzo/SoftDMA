# SoftDMA

**Sound Blaster digital effects over PCMCIA in DOS.** SoftDMA is a 912-byte resident driver for the RATOC REX-5572 with an ESS ES1688. Its DOS executable is called **RDMA.COM**. Version 0.4 combines circular playback, single-cycle playback and a Wolfenstein 3-D compatibility mode.

A DOS game programs the motherboard's DMA controller as usual. The PC Card has no ISA DMA connection, but the programmed buffer address and count are still there. SoftDMA reads them, copies samples through the ESS command port and advances the DMA counters. The sound chip clocks the samples and raises real playback interrupts.

[Download RDMA 0.4](downloads/RDMA04.zip) · [Download the AUDRX2 enabler](downloads/AUDRX2.zip) · [Checksums](downloads/SHA256SUMS) · [Assembly source](driver/RDMA.ASM) · [Hardware results](driver/RESULTS.TXT)

## What works

Tests used an IBM ThinkPad 560, a REX-5572 in socket 0, DSP version 3.01 and ESS ID `688Bh`. The built-in audio device was disabled. Other cards and ESS revisions are unverified.

| Game or test | Mode | Evidence |
|---|---|---|
| FastDoom 1.0.4, DOS/32A | `/A` | 0.4 finished demo 1 with 600,468 bytes transferred, 146 wraps, zero rejected snapshots and zero stalls. A listener confirmed effects on an earlier build. |
| Wolfenstein 3-D | `/W` | Clear digital effects and normal exit on 0.4 with MPU enabled. Five waits needed help, zero timed out. Requires the supported EXE and `-NOSS` with the default enabler settings. |
| Warcraft 1.20, DOS/4GW | `/A` | Digital sound confirmed on 0.2. [Earlier test log](history/0.2/RDLOG.TXT). No 0.4 retest yet. |
| Single-cycle bench | `/S` | One 1,024-byte block, one IRQ5 and final count `FFFFh`. General game compatibility is open. |
| PCM plus MPU-401 output | `/A` | 32 DSP interrupts while writing six bytes to the MIDI UART. No external module was available to verify audible MIDI. |

These are individual hardware sessions. A successful benchmark cannot establish glitch-free playback in every game.

## Try it on DOS

Use a 386 or newer machine running real DOS. You need the tested card enabled at **220h, IRQ 5, DMA 1**, with IRQ5 and DMA1 free of other devices. This build uses RTC IRQ8. Avoid other periodic RTC users, recording, or physical DMA on channel 1. Save work before testing. An incompatible device or game can hang the machine.

1. Extract `RDMA.COM` from the driver ZIP and `AUDRX2.COM` from the enabler ZIP to `C:\`. The other programs are optional diagnostics.
2. Boot cleanly with the card inserted. The tested setup uses direct PCIC access without Socket Services or Card Services. Load any mouse driver before RDMA.
3. Enable the card once and set the Sound Blaster environment.

```bat
C:\AUDRX2
SET BLASTER=A220 I5 D1 T4 P330
```

Check the enabler report for the correct card, SB 220, FM 388, MPU 330 and IRQ 5. Skip the enabler command if the card is already active. No EMM386, JEMM, HDPMI or I/O port trapping is required.

### FastDoom and continuously mixed audio

Select Sound Blaster effects in game setup. Use your own game directory.

```bat
CD \GAMES\FDOOM
C:\RDMA /A
FDOOM
C:\RDMA
C:\RDMA /U
```

The last two commands display statistics and unload the resident driver. To reproduce the timed demo, copy [RDFD.CFG](history/0.2/RDFD.CFG) to `C:\` and use `FDOOM -config C:\RDFD.CFG -timedemo demo1 -nomusic`.

### Wolfenstein 3-D

Run `/W` **from the game directory**. Select Sound Blaster for digitized sounds and AdLib/Sound Blaster for music and effects.

```bat
CD \GAMES\WOLF3D
C:\RDMA /W
WOLF3D -NOSS
C:\RDMA
C:\RDMA /U
```

Two separate problems can freeze Wolf3D.

* **Startup.** The PCMCIA controller has two I/O windows. AUDRX2 maps `220h–22Fh` and `330h–38Bh`. The latter includes the printer port at `378h`. Wolf's Disney Sound Source probe froze the test laptop, even as an isolated experiment. `-NOSS` skips that probe and leaves FM, Sound Blaster and MPU available. Avoid other printer-port probes while this window is active. If you do not need MIDI, `AUDRX2 /NOMPU` narrows the second window to `388h–38Bh`.
* **During effects.** Wolf can disable interrupts and wait for the DSP before issuing pause or continue commands. If the DSP needs another sample, IRQ8 cannot help. `/W` checks the EXE length (110,715 bytes) and CRC32 (`FBE11EB3`), then validates the sound handler and both polling loops in RAM. It replaces two eight-byte waits with calls into RDMA so samples can still move. The EXE on disk stays unchanged. Use one launch per install. **Do not use plain `/S` for Wolf3D.**

### Commands

| Command | Action |
|---|---|
| `RDMA /A` | Reload the saved circular buffer at the end of each pass. |
| `RDMA /S` | Stop at the end of one DMA buffer and wait for reprogramming. Experimental. |
| `RDMA /W` | Single-cycle playback plus the version-specific Wolf3D fix. |
| `RDMA` | Show mode and counters, or help when unloaded. |
| `RDMA /U` | Restore IRQ8 and release the resident driver after quitting the game. |

Choose one mode per game. Unload before switching. Do not stack versions or install another resident over RDMA. Leave the card inserted. Reboot if the game leaves the DSP or interrupt system in an unknown state.

## The 22Ch experiment

At SB base 220h, `226h` resets the DSP. Software normally reads `22Ch` to check write readiness and writes commands and parameters there. Direct DAC playback uses command `10h` before each sample and requires the CPU to pace each sample.

On our ES1688 we observed an apparently undocumented behavior. After starting ordinary SB DMA playback, **raw sample writes to `22Ch` while the DSP indicated sustained busy advanced playback**. The same compatibility-mode test using `22Fh` did not complete. With command `14h`, requests for 8, 32 and 128 bytes reached completion after the corresponding number of writes. A streaming test then produced two distinct audible tones and 32 real IRQ5 events for 8,192 bytes.

This establishes useful behavior on the tested chip. We have not established the internal FIFO path, its depth in this mode or whether another revision accepts the same writes. See the [original probe](bench/RXTEST.md) and [measured results](bench/RESULTS.md).

## How RDMA works

```text
Game programs DMA1 address/count        Game sends normal SB commands
               |                                     |
               v                                     v
        8237 registers <---- RDMA reads/updates     ESS DSP
                               ^                     ^   |
Game's PCM buffer in RAM ------+----- CPU OUT 22Ch --+   +--> IRQ5 to game
                               |
                         RTC IRQ8, 1024 Hz
```

1. The interrupt handler checks `22Ch` for bit 7 set and bit 6 clear, then repeats the check 24 times to filter out brief command activity.
2. It reads DMA1's page, address and remaining count. A changed position can indicate that the game programmed a new buffer. It rejects exhausted counts, buffers crossing a 64 KiB boundary and addresses outside the supported conventional memory range.
3. It attempts up to 40 samples per tick, checking status between writes. The DSP controls playback timing. The game retains its IRQ5 handler.
4. RDMA masks channel 1 briefly to write back progress. In `/A` it reloads the saved start and count on wrap. In `/S` and `/W` it leaves the finished channel masked with count `FFFFh`.

IBM's [DMA emulation patent US5784595A](https://patents.google.com/patent/US5784595A/en) describes a host copying data using addresses taken from the DMA controller. Its example has card-side command detection. SoftDMA infers demand from status and DMA state. This is why mode selection is manual and short sounds, abrupt stops, pauses or long interrupt-disabled sections can still cause trouble.

RDMA does not synthesize the hardware terminal-count bit, translate virtual addresses or emulate an entire Sound Blaster. Progress occurs in bursts. The 8237 byte flip-flop is shared across channels. Concurrent DMA programming can interfere. Protected-mode games need to allow enough RTC service. The driver targets 8-bit playback.

## Build and test

Use NASM (tested with 2.16.03) from [driver](driver/).

```text
nasm -f bin RDMA.ASM -o RDMA.COM
nasm -f bin RDTEST.ASM -o RDTEST.COM
nasm -f bin -DSINGLE RDTEST.ASM -o RDSINGLE.COM
nasm -f bin RDCOOP.ASM -o RDCOOP.COM
nasm -f bin RXMTEST.ASM -o RXMTEST.COM
```

The tested COM is 3,234 bytes on disk. It retains 57 paragraphs (912 bytes including the PSP). The installer and executable verification code are discarded.

**Bench tests drive real hardware.** Keep volume low, check IRQ5 is free and masked, and quit all audio software first. Install the mode shown, run one test and unload with `RDMA /U`.

| Program | Mode | Expected result in hex |
|---|---|---|
| `RDTEST` | `/A` | Count `03FF`, IRQ5 `0020` |
| `RDSINGLE` | `/S` | Count `FFFF`, IRQ5 `0001` |
| `RDCOOP` | `/S` | `0020` cycles, `0018` stops, `0008` completions, zero timeouts. Calls the wait helper explicitly. |
| `RXMTEST` | `/A` | `0020` DSP interrupts, `0006` MIDI bytes. Sends one note on/off at 330h. |

See [RDMA.TXT](driver/RDMA.TXT) for counter definitions. For a compatibility report, include the card, ESS ID, laptop, DOS version, enabler output, game version, mode, audible result and the counters before unloading.

## Licensing

* **SoftDMA** © 2026 babkenzo. The RDMA driver, original diagnostics, earlier SoftDMA drivers and accompanying documentation are available under the [MIT License](LICENSE). The driver ZIP includes this notice as `LICENSE.TXT`.
* **AUDRX2** is a separate derivative of zikolas's AUDIGO. The enabler source and binaries in [enabler](enabler/), [AUDRX2.zip](downloads/AUDRX2.zip) and [RX2W.zip](history/RX2W.zip) remain under the [GNU General Public License version 2](enabler/AUDRX2/LICENSE). Both enabler archives include the corresponding source and GPL text. The root MIT license does not apply to AUDRX2 or its derivatives.

## Contributors

* [babkenzo](https://github.com/babkenzo) — project direction, hardware experiments and listening tests on the ThinkPad 560.
* [OpenAI Codex](https://github.com/apps/chatgpt-codex-connector) — AI assistance with the assembly driver, diagnostic tools, hardware testing and documentation.

## Files and credits

* [driver](driver/) contains the current source, binaries, DOS instructions and test results.
* [enabler](enabler/) contains AUDRX2, a separate modification of zikolas's AUDIGO 1.1. The [RX2 notes](enabler/AUDRX2.TXT) explain the mixer IRQ selection. Follow the instructions above for RDMA 0.4. The enabler retains its [GPL v2 license](enabler/AUDRX2/LICENSE). Rebuild from `enabler/AUDRX2/src` with `nasm -f bin AUDIGO.ASM -o AUDRX2.COM`.
* [bench](bench/) contains the original playback experiments. The mixer probes change hardware settings. Reinitialize the card after testing.
* [history](history/) preserves earlier releases and their contemporary notes. Some old launchers omit `-NOSS`. Use the current commands above. RX2W is an optional experimental enabler with a Wolf launcher, tested offline only.
* Further reading includes the [ESS ES1688 product brief](https://www.alsa-project.org/files/pub/manuals/ess/PB1688B.PDF), the related [ES1868 data sheet](https://www.alsa-project.org/files/pub/manuals/ess/DS1868B.PDF), [Creative's DSP programming reference](https://pdos.csail.mit.edu/6.828/2018/readings/hardware/SoundBlaster.pdf#page=24) and [id Software's Wolf3D sound manager](https://github.com/id-Software/wolf3d/blob/master/WOLFSRC/ID_SD.C).
