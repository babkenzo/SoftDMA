#!/bin/sh
# Recreate commit 1: ES1688GO 1.8 split into %include modules, byte-identical.
# usage: tools/split-es1688go.sh <es1688go checkout> <out dir>
set -e
S="$1/ES1688GO.ASM"; O="$2"
mkdir -p "$O/core" "$O/be" "$O/cards"
x(){ sed -n "$1,$2p" "$S" > "$O/$3"; }
x 108 262 core/resdata.inc;  x 263 312 cards/es1688_tab.inc
x 313 407 core/ident.inc;    x 408 939 core/csres.inc
x 940 1365 cards/es1688.inc; x 1367 1498 core/init.inc
x 1499 1851 be/cs.inc;       x 1852 2408 be/ob.inc
x 2409 3164 be/pcic.inc;     x 3165 3436 core/cis.inc
x 3437 3631 core/report.inc; x 3632 3947 core/cmdline.inc
x 3948 4076 core/util.inc;   x 4077 4190 core/msgs.inc
x 4191 4266 core/tdata.inc
{ sed -n 1,107p "$S"
  for f in core/resdata cards/es1688_tab core/ident core/csres cards/es1688; do
    echo "%include \"$f.inc\""; done
  echo 'RESEND:                               ; end of resident image'; echo
  for f in core/init be/cs be/ob be/pcic core/cis core/report core/cmdline core/util core/msgs core/tdata; do
    echo "%include \"$f.inc\""; done; } > "$O/AUDIGO.ASM"
(cd "$O" && nasm -f bin -o split.com AUDIGO.ASM)
cmp "$O/split.com" "$1/ES1688GO.COM" && echo "byte-identical to ES1688GO.COM"
rm -f "$O/split.com"
