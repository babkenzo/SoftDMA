;==========================================================================
;  AUDIGO 1.1 - one clean-room DOS enabler for our PCMCIA sound, synth and
;             MIDI cards, with four host backends in one .COM:
;
;    /PCIC  Intel 82365-class point enabler (direct PCIC programming).
;    /CS    PCMCIA Card Services 2.1 client, stays TSR (hot-plug, live
;           reconfigure via resident handoff).
;    /OB    HP OmniBook 300/425/430 Socket Services v1.00 direct, with the
;           polite I/O window allocator.  Offered only to cards that can
;           work there (see doc/DESIGN.md: the adapter steers both byte
;           lanes, so an 8-bit card's odd registers are unreachable).
;    /LX    HP 100LX/200LX palmtop: the ROM's Socket Services 1.01 and
;           CardBIOS.  Offered to the four families proven there.
;
;  With no mode switch the host is auto-detected: the HP palmtop check
;  first (its ROM's Socket Services would pass for an OmniBook's), then
;  Card Services (if a CS arbiter is loaded we must go through it), then
;  the 'SS' Socket Services signature (OmniBook ROM), then an 82365 probe
;  at 3E0h.
;
;  Cards (identified by CISTPL_MANFID, or by a CISTPL_VERS_1 substring
;  where the card has no MANFID or models share one):
;    ES1688   RATOC REX-5571/5572, Panasonic/KME KXL-C101, Eiger EPX-AA2000,
;             IBM Portable CD-ROM                              PCIC CS OB LX
;    SCP      Roland SCP-55                                    PCIC CS LX
;    VEW      Panasonic CF-VEW211, CF-VEW212, CF-JSC101,
;             NEC PC-9801N-J04                                 PCIC CS OB LX
;    IBM      IBM PCMCIA Audio Adapter (non-DSP)               PCIC CS
;    TDK      TDK MC-8000, DMC-9000                            PCIC CS OB
;    EXP      EXP GAME/MIDI G3 (and gameport-only siblings)    PCIC CS
;    XG       Yamaha PCC10XG                                   PCIC CS
;    JOY      I-O DATA PCJOY2                                  PCIC CS LX
;
;  Parents (same author): es1688go, scp55-enabler, vew21xgo, ibmaudgo,
;  mc8kgo, expgx-enabler, pcc10xgo, pcjoy2-enabler, lx1688go, lxvewgo.  doc/DESIGN.md has the
;  card-driver interface and the rules taken from each.
;
;  Build (host or on-box):  nasm -f bin AUDIGO.ASM -o AUDIGO.COM
;
;  (C) 2026 zikolas.  GNU General Public License v2 - see LICENSE.
;  Clean-room provenance: each card's own CIS read off the hardware, the
;  public Intel 82365SL register set, the PCMCIA CS/SS specs via RBIL61 +
;  the SystemSoft CardSoft technical guide (API binding), OmniBook 425
;  Socket Services behavior probed live, the HP 100LX/200LX Developer's
;  Guide with HP's CICDEMO example (CardBIOS packets as in Stefan Peichl's
;  free CARD.ASM), and the public ESS ES1688, Sound
;  Blaster, AdLib, Crystal CS4231A, NS16550 and MPU-401 register models.
;  No vendor driver was disassembled.  Two exceptions are stated where they
;  apply: the PCC10XG tone-generator wake-up and DIN UART sequence came from
;  analysing Yamaha's Windows drivers (no vendor code is reproduced), and
;  the IBM Audio Adapter's I/O pairs come from IBM's own configuration tool.
;==========================================================================
        cpu  8086
        org  100h

%include "core/equ.inc"

start:  jmp  init                     ; 3 bytes: sig block lands at 103h

;------------------------------ resident ----------------------------------
%include "core/resdata.inc"
%include "core/ident.inc"
%include "core/csres.inc"
%include "core/resutil.inc"
%include "cards/codec.inc"
%include "cards/es1688.inc"
%include "cards/scp55.inc"
%include "cards/vew.inc"
%include "cards/ibmaud.inc"
%include "cards/tdk.inc"
%include "cards/exp.inc"
%include "cards/xg.inc"
%include "cards/joy.inc"
RESEND:                               ; end of resident image

;------------------------------ transient ---------------------------------
%include "core/init.inc"
%include "be/cs.inc"
%include "be/ob.inc"
%include "be/pcic.inc"
%include "be/lx.inc"
%include "core/cis.inc"
%include "core/report.inc"
%include "core/smf.inc"
%include "cards/es1688_t.inc"
%include "cards/scp55_t.inc"
%include "cards/vew_t.inc"
%include "cards/ibmaud_t.inc"
%include "cards/tdk_t.inc"
%include "cards/exp_t.inc"
%include "cards/xg_t.inc"
%include "cards/joy_t.inc"
%include "core/cmdline.inc"
%include "core/util.inc"
%include "core/msgs.inc"
%include "core/tdata.inc"
