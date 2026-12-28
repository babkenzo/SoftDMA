# RXTEST 0.2

This is a one-shot experiment for a Ratoc REX-5572 with an ES1688. It checks whether CPU writes can advance a Sound Blaster playback command without an ISA DMA controller. It does not install a driver. No physical result is assumed.

## Setup

Use plain DOS with the Ratoc already enabled at 220h, no other sound device decoding that address, no active audio application, and no resident sound emulator. Use the normal DOS idle configuration with the sound IRQ masked. The probe polls the DSP and does not install an interrupt handler. Keep amplifier volume low. The data is close to silence but resets can click.

Run `RXTEST.COM` or redirect to a file with `RXTEST > RX.LOG`. All tests end automatically. The probe checks DSP version 0301 and ESS family ID 6888h through 688Fh. These IDs alone cannot identify a Ratoc card. It resets the audio DSP repeatedly, uses experimental writes while busy, and finishes with an ESS extended playback test. It does not restore prior audio configuration. Reinitialize the card before other audio tests. No changes to the system DMA controller, timer, PIC masks, or interrupt vectors are made.

## Reading the log

All values are hexadecimal. SIZE is the target byte count. ID is the idle 22Ch status. ST is the initial status after the command settles, or immediately after priming for X. OR shows which bits were ever set in the poll loop. AN shows bits that stayed high. EN is the last read before acknowledging. SENT counts CPU data writes, including writes the chip might have ignored.

| Row | Test | What to look for |
|---|---|---|
| I | F2h test interrupt | Bit 2 of 22Ch should appear in OR. This tests internal status visibility, not IRQ delivery through the socket. |
| N | 14h single-cycle, 32 bytes, no data | Establish whether the DSP waits, goes busy or signals completion on its own. |
| F | 14h, writes to 22Fh | Does the extended FIFO port advance a compatibility-mode request? |
| C | 14h, writes to 22Ch only while busy | Does a command-port write get counted as DMA data? This deliberately departs from normal programming rules. |
| X | ESS extended mode, 256 writes to 22Fh | Check for a transition from primed to half empty or empty using bits 3 and 4. No audible tone is intended. |

F and C stop on a processor IRQ flag or after a bounded polling interval. Data writes are capped at 0100h. A promising result would be bit 2 appearing only after feeding and SENT tracking SIZE across different lengths. Confirm it with a recognizable waveform, actual IRQ delivery and repeated 48h/1Ch blocks before treating the result as playback. If I fails, missing bit 2 in other rows is inconclusive. If X fails, investigate card setup first. A negative run tests only this pacing and configuration.

## Basis

- [IBM US5784595A, Fig. 3 and TSR pseudocode](https://patents.google.com/patent/US5784595A/en) describes a card-side command trap and host DMA state handling.
- [ES1688 product brief, pp. 2–3](https://www.alsa-project.org/files/pub/manuals/ess/PB1688B.PDF) shows the FIFO and ISA handshake pins.
- [ES1868 data sheet, pp. 33, 37–38, 41, 45–46](https://www.alsa-project.org/files/pub/manuals/ess/DS1868B.PDF) is a related chip reference. Its shared write buffer, timing behavior and status flags are hypotheses for the ES1688.
- [STEREO88](https://github.com/zikolas/es1688go/blob/main/probes/STEREO88.ASM) and [VSBPCMCIA](https://github.com/zikolas/vsbpcmcia/blob/main/src/hw/sc_es1688.c) document extended-mode settings and playback.

Rebuild with `nasm -f bin RXTEST.ASM -o RXTEST.COM`.
