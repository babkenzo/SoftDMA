# REX-5572 compatibility playback bench log

The live card in socket 0 identified as RATOC C015/0001, SOUND/SCSI2 CARD 72. ES1688GO 1.3 did not obtain a reset response. The existing laptop command below worked.

    C:\RXTEST\AUDIGO /PCIC /CARD=ES /NOMPU

AUDIGO 1.1-RX1 reported COR 400h index 20h, DSP 3.01, SB 220h, FM 388h, IRQ 5. PIC mask A8h before and after testing. Use plain DOS, that configuration only, with IRQ 5 free and masked. Keep volume low. Run each .COM separately. These are foreground diagnostics. RXAUTO and the burst variants temporarily replace the IRQ 5 handler and restore it on completion. They assume the correct card is already enabled. Do not run during other playback.

## Hardware output (hexadecimal)

    RXTEST 0.2  ES1688 @220  DSP/ESS 0301 688B
    T SIZE ID ST OR AN EN SENT (hex)
    I 0000 18 1C 1C 1C 1C 0000
    N 0020 18 98 98 98 98 0000
    F 0020 18 98 98 98 98 0100
    F 0080 18 98 98 98 98 0100
    C 0008 18 98 9C 18 1C 0008
    C 0020 18 98 9C 18 1C 0020
    C 0080 18 98 9C 18 1C 0080
    X 0100 18 00 18 00 18 0100

    Program   Sent IRQ5 Poll Ticks Pumps
    RXAUTO    2000 0020 0000 0013
    RXAUTO    2000 0020 0000 0012
    RXAUTO    2000 0020 0000 0013
    RXAUTO    2000 0020 0000 0012
    RXBURST   2000 0020 0000 0013 0413
    RXBURST   2000 0020 0000 0013 0414
    RX11      2000 0020 0000 000E 02F8
    RX22      2000 0020 0000 0007 0179
    RX90      2000 0020 0000 0007 0179

## Interpretation

See RXTEST.md for the initial experiment. With 14h active, 22Fh writes failed to advance playback to completion. A sustained busy indication on 22Ch allowed writes to 22Ch to complete each tested length. The extended mode X control ran separately.

RXAUTO sent a low then high tone at 8 kHz using 48h, block size 256, and 1Ch. The listener confirmed clear playback. Each of the nine streaming runs generated 32 IRQ5 events for 8192 bytes with no fallback acknowledgments. RXBURST used the same format. RX11 used time constant A5h, RX22 used D3h and RX90 used D3h with command 90h instead of 1Ch. The burst programs polled the normal mode-3 DOS PIT to schedule attempts about every 0.976 ms, with at most 32 samples per attempt. They still occupied the foreground CPU. This does not measure TSR overhead or prove tolerance of real game interrupt latency. Higher-rate results are counter and timing observations only.

The tests did not program the 8237 or use a game. A TSR still needs a reliable trigger and stop condition, buffer discovery, coherent DMA progress, and service under game and extender interrupt handling. The busy flag alone is ambiguous. Each program resets the DSP at exit. Rebuild with NASM -f bin using the matching ASM source.
