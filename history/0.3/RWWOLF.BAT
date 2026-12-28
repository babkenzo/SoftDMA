@echo off
rem REX-5572 already enabled, IRQ5 D1. Run from the game directory.
rem Requires RWSYNC.COM at C:\ and digital Sound Blaster in game.
if not exist WOLF3D.EXE goto missing
set BLASTER=A220 I5 D1 T4
C:\RWSYNC /W
if errorlevel 1 goto done
WOLF3D.EXE
C:\RWSYNC
C:\RWSYNC /U
goto done
:missing
echo Run from the directory containing WOLF3D.EXE
:done
