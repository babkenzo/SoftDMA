#!/bin/sh
# assemble AUDIGO.COM (same on-box: cd SRC, C:\NASM nasm -f bin AUDIGO.ASM -o ..\AUDIGO.COM)
set -e
cd "$(dirname "$0")/src"
nasm -f bin -o ../AUDIGO.COM AUDIGO.ASM
ls -l ../AUDIGO.COM
