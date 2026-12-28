@echo off
rem REX-5572 only. Enable the card first. Does not install a memory manager.
if not exist C:\GAMES\FDOOM\FDOOM.EXE goto missing
if not exist C:\RDFD.CFG goto missing
if not exist C:\RDMA.COM goto missing
C:
cd \GAMES\FDOOM
set BLASTER=A220 I5 D1 T4
C:\RDMA /A
if errorlevel 1 goto done
FDOOM -config C:\RDFD.CFG -timedemo demo1 -nomusic
C:\RDMA
C:\RDMA /U
goto done
:missing
echo Need C:\RDMA.COM, C:\RDFD.CFG and C:\GAMES\FDOOM\FDOOM.EXE
:done
cd \
