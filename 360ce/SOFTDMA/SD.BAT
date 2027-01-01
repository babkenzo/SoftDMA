@echo off
if not "%2"=="" goto help
if "%1"=="/?" goto help
if not exist C:\SOFTDMA\SDMODE.COM goto missing
C:\SOFTDMA\SDMODE.COM
if errorlevel 3 goto other
if errorlevel 2 goto g2
if errorlevel 1 goto old
if "%1"=="/u" goto off
if "%1"=="/U" goto off
if "%1"=="/i" goto off
if "%1"=="/I" goto off
if "%1"=="" goto init
if "%1"=="/A" goto init
if "%1"=="/a" goto init
if "%1"=="/W" goto init
if "%1"=="/w" goto init
if "%1"=="/S" goto init
if "%1"=="/s" goto init
if "%1"=="WOLF" goto check
if "%1"=="wolf" goto check
goto help
:check
if not exist C:\GAMES\WOLF3D\WOLF3D.EXE goto nogame
:init
if not exist C:\SOFTDMA\AUDIGO.COM goto missing
if not exist C:\SOFTDMA\SD360.COM goto missing
if not exist C:\SOFTDMA\SDG2.COM goto missing
C:\SOFTDMA\AUDIGO.COM /PCIC /CARD=ES /NOMPU
if errorlevel 1 goto fail
set BLASTER=A220 I5 D1 T4
if not "%BLASTER%"=="A220 I5 D1 T4" goto fail
if "%1"=="WOLF" goto play
if "%1"=="wolf" goto play
if "%1"=="/W" goto wolfmode
if "%1"=="/w" goto wolfmode
if "%1"=="/S" goto single
if "%1"=="/s" goto single
C:\SOFTDMA\SD360.COM /A
if errorlevel 1 goto fail
goto end
:single
C:\SOFTDMA\SD360.COM /S
if errorlevel 1 goto fail
goto end
:wolfmode
C:\SOFTDMA\SDG2.COM /W
if errorlevel 1 goto fail
echo Start WOLF3D -NOSS from the game directory.
goto end
:play
C:\SOFTDMA\SDG2.COM /W
if errorlevel 1 goto fail
C:
cd \games\wolf3d
WOLF3D.EXE -NOSS
C:\SOFTDMA\SDG2.COM
goto g2off
:old
if "%1"=="/U" goto oldoff
if "%1"=="/u" goto oldoff
C:\SOFTDMA\SD360.COM
goto active
:g2
if "%1"=="/U" goto g2off
if "%1"=="/u" goto g2off
C:\SOFTDMA\SDG2.COM
:active
if "%1"=="/I" goto end
if "%1"=="/i" goto end
echo Already loaded. Exit the game and use C:\SOFTDMA\SD /U before switching.
goto end
:oldoff
C:\SOFTDMA\SD360.COM /U
goto end
:g2off
C:\SOFTDMA\SDG2.COM /U
goto end
:other
echo Different SoftDMA driver found. Unload with its original program first.
goto end
:off
echo SoftDMA is not loaded.
goto end
:nogame
echo Cannot find C:\GAMES\WOLF3D\WOLF3D.EXE. Use SD /W for manual start.
goto end
:missing
echo Missing files. Install the complete folder at C:\SOFTDMA.
goto end
:fail
echo Setup failed. Check the messages above before starting a game.
goto end
:help
echo SD [/A]   Circular playback for FastDoom and other mixing games
echo SD /W     G2 single-cycle playback for Wolf3D, manual launch
echo SD WOLF   Run Wolf3D -NOSS with G2 and unload on exit
echo SD /S     Experimental single-cycle playback without breakpoints
echo SD /I     Status and counters
echo SD /U     Unload the active driver
:end
