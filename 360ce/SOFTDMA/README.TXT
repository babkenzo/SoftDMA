SoftDMA for the ThinkPad 360CE and Ratoc REX-5572
=================================================

Put this folder at C:\SOFTDMA. Start real DOS with the card inserted,
onboard audio disabled, and IRQ5, DMA1 and the periodic RTC free.
Load a mouse driver first if needed. No Comrade or old test folders
are required. Run the launcher from the DOS prompt in any directory.

Quick start
-----------
  C:\SOFTDMA\SD           Enable the card and load circular playback.
  C:\SOFTDMA\SD /I        Check the current driver and its counters.
  C:\SOFTDMA\SD /U        Unload after quitting the game.
  C:\SOFTDMA\SD WOLF      Load G2, run Wolf3D -NOSS and unload on exit.

For FastDoom run the first command, then start FDOOM from its own
directory as usual. Exit the game and use /U before switching modes.
WOLF expects C:\GAMES\WOLF3D\WOLF3D.EXE. It leaves the DOS prompt in
that directory. For a different game path, use /W as described below.

In game setup select Sound Blaster or Sound Blaster Pro digital effects,
address 220h, IRQ 5 and DMA 1. Choose AdLib or Sound Blaster FM music
at 388h. The launcher sets BLASTER=A220 I5 D1 T4. T4 means SB Pro.
External MPU-401 MIDI is disabled in this tested configuration.

SD.BAT switches
---------------
  /A   Default. SD360 0.5 circular (auto-init) playback. Use for
       FastDoom and games that continuously mix into a DMA buffer.
       Includes protected-mode games. Uses 944 bytes resident on
       this 486. Mode depends on the game's sound engine.
  /W   Load SDG2 for single-cycle playback with automatic detection
       of DSP busy waits. Launch WOLF3D -NOSS yourself, then use /U.
       Select Sound Blaster for digitized sounds. -NOSS skips the
       parallel-port Sound Source probe. G2 uses 2368 resident bytes.
       Real mode only. Do not use debuggers, EMM386 or DOS extenders
       with G2. Duke II can freeze. G2 is experimental.
  WOLF Same as /W, plus automatic Wolf3D launch, statistics and unload.
  /S   Experimental SD360 single-cycle playback without breakpoints.
       Stops at terminal count. A game waiting with interrupts off
       may hang. Use /W for Wolf3D.
  /I   Status only. Hex counters include bytes (bLo and Hi), transfer
       starts, ends, stalls and timeouts. G2 also reports the number
       of detected loops (found) and hits for up to four breakpoints.
  /U   Remove the active SD360 or SDG2 after exiting a game. The card
       stays enabled and BLASTER stays set. Safe if already unloaded.
  /?   Short help. Use all uppercase or all lowercase for WOLF.

One driver at a time. A second load request only displays status.
If called from another batch file, use CALL C:\SOFTDMA\SD /A etc.
If a game hangs or changes interrupt ownership, reboot before retrying.

Files and manual use
--------------------
SDMODE.COM checks the top IRQ8 handler and exits. It is not resident.
SD.BAT calls AUDIGO.COM /PCIC /CARD=ES /NOMPU on a fresh install.
 /PCIC     Direct PC Card controller setup.
 /CARD=ES  Look for ESS AudioDrive cards.
 /NOMPU    Leave the MIDI interface off. Keep FM and SB playback.
 /?        Show AUDIGO's own help. Do not change the SB or IRQ settings
           for these drivers.

If already enabled manually, set BLASTER as above and run exactly one
of C:\SOFTDMA\SD360 /A, C:\SOFTDMA\SD360 /S or C:\SOFTDMA\SDG2 /W.
Each driver without switches shows status. Use the same driver with /U
to unload. Avoid SD360's legacy direct /W switch, which patches a
specific Wolf3D version in RAM. SD.BAT /W always uses the generic G2
driver and leaves game code intact. No port trapping or NMI is used.

SD360 /A was play-tested in FastDoom. SDG2 /W completed Wolf3D level
one on the 360CE. Other games and laptops may need different timing.
SoftDMA is MIT licensed. AUDIGO is separate, licensed under GPLv2.
See the accompanying source archive for both licenses and source.
