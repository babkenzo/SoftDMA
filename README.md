# SoftDMA

Play Sound Blaster digital effects in DOS on a **RATOC REX-5572** PC Card. The latest experimental package pairs **SD360 0.5** for continuous playback with **SDG2** for real-mode games such as Wolfenstein 3-D. One DOS batch file selects the driver and enables the card.

[Download the DOS package](https://github.com/babkenzo/SoftDMA/raw/main/downloads/SoftDMA-360CE.zip) · [Matching source and licenses](https://github.com/babkenzo/SoftDMA/raw/main/downloads/SoftDMA-360CE-source.zip) · [SHA-256](downloads/SHA256SUMS) · [Browse source](360ce/SOFTDMA/) · [RDMA 0.4 and ThinkPad 560 guide](RDMA04.md)

## Quick start

The test machine was an IBM ThinkPad 360CE (486DX2-50) with a REX-5572 in socket 0, DSP 3.01 and ESS ID `688Bh`. Timing depends on the CPU and PC Card controller. Save work before trying another system.

1. Extract the DOS package so that `C:\SOFTDMA\SD.BAT` exists. Boot real DOS with the card inserted and onboard audio disabled. Keep IRQ5, DMA1 and the RTC periodic interrupt free. Avoid other sound TSRs, recording and concurrent DMA users. Load your mouse driver first if needed.
2. Choose **Sound Blaster Pro**, 8-bit digital playback, base **220h**, **IRQ 5**, **DMA 1**. Use FM at **388h** for music. The launcher runs `AUDIGO /PCIC /CARD=ES /NOMPU` and sets `BLASTER=A220 I5 D1 T4`. This directly configures the controller for an ESS card with MIDI disabled. No Comrade, JEMM or HDPMI setup is required.
3. Run one mode at a time. For FastDoom, type `C:\SOFTDMA\SD`, change to the game directory and run `FDOOM`. Quit to DOS, check counters with `C:\SOFTDMA\SD /I` and unload with `C:\SOFTDMA\SD /U`.

For Wolf3D installed at `C:\GAMES\WOLF3D\WOLF3D.EXE`, type **`C:\SOFTDMA\SD WOLF`**. Select Sound Blaster for digitized effects. For another path, load `C:\SOFTDMA\SD /W`, run `WOLF3D -NOSS` in its own directory and unload afterward. The game switch skips the parallel-port Sound Source probe, which hung on a previous setup with MIDI enabled.

| SD argument | Behavior |
|---|---|
| none or `/A` | SD360 circular playback for continuously mixed audio, including protected-mode games. 944 resident bytes. |
| `/W` | SDG2 single-cycle playback with automatic wait detection. 2,368 resident bytes. Real mode only. Avoid EMM386, debuggers and DOS extenders. |
| `WOLF` | Load G2, start Wolf3D with `-NOSS`, show statistics and unload on normal exit. |
| `/S` | Experimental SD360 single-cycle playback. A game that waits with interrupts disabled can hang. |
| `/I` | Display the active driver and hexadecimal counters. |
| `/U` | Remove the driver after quitting. The card remains enabled and BLASTER stays set. |
| `/?` | Show help. Use CALL when invoking SD from another batch file. |

**Use the launcher for /W.** Directly running `SD360 /W` still selects the old version-specific RAM patch. The [launcher](360ce/SOFTDMA/SD.BAT) uses `SDG2 /W`, which leaves game instructions intact. SDMODE checks the IRQ8 handler and exits. A second load displays status. Unload before changing modes. Reboot if a game hangs or takes over the interrupt vector. See the [DOS reference](360ce/SOFTDMA/README.TXT) for manual commands.

## ThinkPad 360CE results

| Test | Observed result |
|---|---|
| FastDoom, SD360 /A | Playable with effects. The player reported 25–27 fps with occasional drops to 18. No paired frame-rate baseline was recorded. |
| Wolfenstein 3-D, G2 /W, -NOSS | Completed level one with clear effects. Two waits detected in one scan. 219 and 147 breakpoint hits, 72 busy waits assisted, zero stalls and zero timeouts. |
| G2 diagnostic | All four breakpoint slots fired. 24 early stops and eight full transfers, zero timeouts. |
| Launcher | Load, status, conflict protection and removal checked on hardware across /A, /S and /W. The games used test launchers. The WOLF shortcut did not get a separate full playthrough. |
| Duke Nukem II | **Freezes.** G2 hung at level start. A diagnostic build played several effects before freezing with repeated wait timeouts. Cause unresolved. |
| Tyrian and Cannon Fodder | Failed in earlier testing. No successful retest with this package. |

Wolf3D (EXE CRC32 `FBE11EB3`) started 153 transfers and wrote 354,891 sample bytes. 72 transfers reached terminal count. Effects can end early when another sound interrupts them. G2 stayed armed through 187 brief IRQ5 vector changes and released the breakpoints on exit. Both wait loops read back unchanged during play. One completed level gives limited evidence about long sessions.

[Wolf3D results](360ce/tests/RESULTS.TXT) · [Exit counters](360ce/tests/G2WRUN.LOG) · [Live samples](360ce/tests/watch.csv) · [Four-slot probe](360ce/tests/G2PROBE.LOG)

Earlier player reports include Abuse, Heretic, Doom, Rise of the Triad, Earthworm Jim 2, Prince of Persia and Virtual Pool. These games still need confirmation with this exact package. The [560 results](RDMA04.md) cover earlier builds, including Warcraft under DOS/4GW.

### Foreground work lost during 8-bit mono playback

Each run measured how many iterations of a foreground loop could execute with the driver idle and during playback. Loss is 100 × (1 − active / idle). The table averages two runs per build and rate. Lower is better.

| Bytes/s | RDMA 0.4 | SD360 | Relative reduction in loss |
|---:|---:|---:|---:|
| 8,000 | 20.6% | 14.7% | 28.5% |
| 10,989 | 26.1% | 19.1% | 27.0% |
| 16,129 | 35.6% | 26.3% | 26.0% |
| 22,222 | 46.8% | 35.0% | 25.2% |

Both builds counted 888 IRQ5 events across their timed intervals and zero block mismatches. The percentages describe this synthetic workload. Actual frame rates depend on the game. [Raw measurements](360ce/tests/POST.CSV) · [Test sources and notes](360ce/tests/)

## How it works

The game programs the motherboard's 8237 DMA controller even though the PC Card lacks an ISA DMA connection. Following the current-address and count approach in [IBM US5784595A](https://patents.google.com/patent/US5784595A/en), SoftDMA reads the programmed buffer, copies samples with the CPU and updates the controller's visible position. It does not synthesize every 8237 status bit.

The key hardware observation was that this ESS revision accepts sample writes through the DSP command port at **22Ch** during playback. The game still programs the real DSP. The card clocks samples and raises IRQ5. The TSR feeds it from RTC IRQ8 at 1,024 Hz without trapping I/O. This behavior was measured on the tested card and may differ on other chips.

SD360 limits each interrupt to 40 bytes. It checks status 24 times at startup, six on subsequent auto-init bursts and nine per byte. Shorter delays sometimes stalled sustained playback. It also checks bit 0 at **226h** to avoid feeding the chip during reset. [Reset test](360ce/tests/GUARD.LOG)

A game can disable interrupts while waiting for the DSP, preventing IRQ8 from feeding it. G2 scans an 8 KiB window near the game's IRQ5 handler in chunks of up to 256 bytes per tick. It places up to four 486 execution breakpoints on matching conditional branches. The debug exception can run with interrupts disabled. G2 checks the instruction and interrupt context before helping the transfer and resuming the branch.

G1 froze during extended play. G2 tolerates brief IRQ5 changes, releasing the breakpoints after eight ticks away and rechecking cached sites on return. The exact cause of the earlier freeze remains unknown. Unrecognized loops, early waits and code outside the scan window can still hang. We found no usable periodic NMI route on this laptop. [NMI investigation](360ce/tests/NMI.md)

## Build and licensing

Use NASM 2.16.03. From [360ce/SOFTDMA](360ce/SOFTDMA/) run

~~~bat
nasm -f bin SD360.ASM -o SD360.COM
nasm -f bin SDG2.ASM -o SDG2.COM
nasm -f bin SDMODE.ASM -o SDMODE.COM
~~~

From [360ce/AUDIGO/src](360ce/AUDIGO/src/) run `nasm -f bin AUDIGO.ASM -o AUDIGO.COM`. Place all four COM files beside SD.BAT and README.TXT. The test sources are optional laboratory tools and may change hardware settings.

SoftDMA and its original diagnostics use the [MIT license](LICENSE). The package includes [AUDIGO 1.1-RX1](360ce/AUDIGO/RX5572.TXT), a separate modification of zikolas's AUDIGO under [GPL v2](360ce/AUDIGO/LICENSE). Its full corresponding source is in the source download. The earlier [AUDRX2](enabler/AUDRX2.TXT) remains available under [GPL v2](enabler/AUDRX2/LICENSE) for the previous MIDI setup. The 360CE results cover RX1 with MIDI off.

## Contributors

* [babkenzo](https://github.com/babkenzo) — project direction, hardware experiments, gameplay and listening tests on the ThinkPad 560 and 360CE.
* [Codex](https://github.com/openai/codex) — AI assistance with assembly programming, diagnostics, hardware testing and documentation.

For compatibility reports, include the laptop, card and ESS ID, DOS and game versions, enabler switches, driver mode, audible result and `SD /I` output before unloading.
