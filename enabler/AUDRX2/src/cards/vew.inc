;==========================================================================
;  FAMILY VEW - Panasonic CF-VEW211, CF-VEW212 (Sound Card PRO), CF-JSC101
;  (Sound SCSI Card), NEC PC-9801N-J04.  Parent: vew21xgo (VEW21XGO 2.8,
;  lineage VEW21XGO 1.x C).  ASIC detail: the parent's doc/ASIC.md.
;
;  Config registers at attribute 200h: COR + CCSR (+2, only the Audio bit
;  08h latches).  The COR reads back with LevlREQ pinned high and bit4
;  never latching: level-interrupt only, IRQ one of {7, 9, 10, 11}.
;  COR index picks the codec base (211):
;      idx 20h = 530h (default)   21h = E80h   22h = F40h   23h = 604h
;  OPL3 FM at 388h-38Bh in every configuration; CS4231A codec at
;  base+4..+7; the card decodes base..base+9 on 10 address lines.  The
;  codec powers up muted; the 211's FM sums AFTER the codec.
;
;  CF-VEW212 (0032/0501): configured on COR index 23h, which its CIS never
;  declares (the one entry it does declare is dead on real hardware).  23h
;  gives codec 530h + OPL4 FM/wave 388h-38Dh, both windows autosized (PCIC
;  reg 07h = 22h).  The OPL4's analog output enters the codec's LINE input,
;  which powers up muted.  Index numbering is NOT shared with the 211.
;  /MIDI (PCIC): finish on index 26h (MPU-401 at 330h + OPL4) for the
;  vendor OPL4 stack, after the 23h bring-up has opened the line input.
;  CF-JSC101 (0032/0701): codec 530h fixed + OPL3; a SECOND config block
;  at COR base + 20h carries the OPL3 and the codec clock; its CIS reaches
;  CONFIG through a LONGLINK_A; 12 address lines.  SCSI left alone.
;  NEC PC-9801N-J04 (no MANFID; VERS_1 "PC-9801N-J04"): codec at F40h
;  (index 22h), no FM.
;  A dead CIS (the family's failed EEPROM reads 07h everywhere) is enabled
;  only with /FORCE /CARD=VEW /S=n, as a 211; repair is VEWCIS's job.
;  LX (HP 100LX/200LX, parent lxvewgo): codec 16-byte window, FM 4 bytes
;  (212: 8, the OPL4 wave pair at 38Ch/38Dh), IRQ 3/5/6/7 only with /I.
;  /SPKR there drives the palmtop's piezo (the Hornet XORs #SPKR into it);
;  /SPKR=n also sets its drive level.
;==========================================================================
K_FIX530 equ 01h
K_NOFM   equ 04h
K_FIXF40 equ 08h
K_212    equ 10h
K_JSC    equ 20h

FM_BASE  equ 0388h
MPU_BASE equ 0330h
MIDI_IDX equ 26h

vew_fm    equ rfam+0                  ; FM window planned
vew_fmend equ rfam+1                  ; dw last FM port (38Bh / 38Dh)
vew_ioctl equ rfam+3                  ; PCIC reg 07h
vew_lines equ rfam+4                  ; CS IOAddrLines
vew_cor2  equ rfam+5                  ; second COR offset (0 = none)
vew_linin equ rfam+6                  ; open the codec line input
vew_iofix equ rfam+7                  ; /IO overridden by a fixed-base card
vew_cod   equ rfam+8                  ; 1 = codec un-mute verified
vew_cid   equ rfam+9                  ; I12 chip ID
vew_oplv  equ rfam+10                 ; 0 none / 2 OPL2 / 3 OPL3
vew_midi  equ rfam+11                 ; 1 = /MIDI flip done (index 26h)
vew_mcor  equ rfam+12                 ; COR readback after the flip

vew_iotab: dw 0530h
           db 20h
           dw 0E80h
           db 21h
           dw 0F40h
           db 22h
           dw 0604h
           db 23h
           dw 0
vew_irqs:  db 7, 9, 10, 11, 0

vew_setup:
        push si
        mov  byte [vew_lines], 10
        mov  word [vew_fmend], FM_BASE+3
        mov  ax, [o_io1]              ; /IO -> codec base + COR index
        cmp  byte [o_io1gv], 0
        jne  .io
        mov  ax, 0530h
.io:    mov  si, vew_iotab
.t:     cmp  word [si], 0
        jne  .t1
        mov  al, E_IO
        jmp  .bad
.t1:    cmp  ax, [si]
        je   .tok
        add  si, 3
        jmp  .t
.tok:   mov  [k_io1], ax
        mov  al, [si+2]
        mov  [k_cor], al
        mov  al, [k_model]
        test al, K_212
        jz   .n212
        mov  byte [k_cor], 23h        ; not declared in the CIS
        mov  word [vew_fmend], FM_BASE+5   ; OPL4 wave pair 38Ch/38Dh
        mov  byte [vew_ioctl], 22h    ; PCIC: autosize both windows
        mov  byte [vew_linin], 1
        mov  ax, 0530h
        call .fix
.n212:  mov  al, [k_model]
        test al, K_JSC
        jz   .njsc
        mov  byte [vew_linin], 1
        mov  byte [vew_cor2], 20h
        mov  byte [vew_lines], 12
.njsc:  mov  al, [k_model]
        test al, K_FIX530
        jz   .n530
        mov  byte [k_cor], 20h
        mov  ax, 0530h
        call .fix
.n530:  mov  al, [k_model]
        test al, K_FIXF40
        jz   .nf40
        mov  byte [k_cor], 22h
        mov  ax, 0F40h
        call .fix
.nf40:  mov  byte [vew_fm], 1         ; FM unless /NOFM or a card without
        cmp  byte [o_nofm], 0
        jne  .nofm
        test byte [k_model], K_NOFM
        jz   .irq
.nofm:  mov  byte [vew_fm], 0
.irq:   mov  al, [o_irq]              ; IRQ: none by default (FM needs none)
        cmp  al, 0FFh
        je   .noirq
        or   al, al
        jz   .none
        mov  si, vew_irqs
        cmp  byte [cur_mode], MODE_LX
        jne  .il
        mov  si, lx_irqs              ; the palmtop routes 3, 5, 6, 7
.il:    call irq_in
        jnc  .iset
        mov  al, E_IRQ
        jmp  .bad
.noirq: mov  al, 0FFh
        cmp  byte [o_midi], 0         ; /MIDI on the 212 wants IRQ 9
        je   .iset
        test byte [k_model], K_212
        jz   .iset
        cmp  byte [cur_mode], MODE_PCIC
        jne  .iset
        mov  al, 9
        jmp  .iset
.none:  mov  al, 0FFh                 ; /I=0: none, even with /MIDI
.iset:  mov  [k_irq], al
        pop  si
        clc
        ret
.bad:   pop  si
        stc
        ret
.fix:   cmp  ax, [k_io1]              ; AX = the card's only base
        je   .fx
        cmp  byte [o_io1gv], 0
        je   .fx
        mov  byte [vew_iofix], 1
.fx:    mov  [k_io1], ax
        ret

vew_plan:
        push bx
        push cx
        push dx
        push si
        push ax
        call plan_clear
        mov  al, [k_cor]
        mov  [pl_pccor], al           ; PCIC: plain (the card pins LevlREQ)
        mov  [pl_lxcor], al           ; LX: plain too (LXVEWGO)
        or   al, 40h
        mov  [pl_obcor], al
        mov  [pl_cscor], al
        mov  al, 0                    ; CCSR Audio bit = #SPKR
        mov  byte [pl_spk16], 2       ; PCIC reg 16h bit 4 off...
        cmp  byte [o_spkr], 0
        je   .cc0
        mov  al, 08h
        mov  byte [pl_spk16], 1       ; ...or on
        jmp  .cc
.cc0:   cmp  byte [cur_mode], MODE_CS ; CS: COR only unless /SPKR (parent)
        jne  .cc
        mov  al, 0FFh
.cc:    mov  [pl_ccsr], al
        mov  al, [vew_cor2]
        xor  ah, ah
        mov  [pl_cor2], ax
        mov  al, [vew_ioctl]
        mov  [pl_r07], al
        mov  al, [vew_lines]
        mov  [pl_lines], al
        mov  word [pl_irqmsk], 0E80h  ; IRQs 7, 9, 10, 11
        pop  ax
        mov  bx, ax
        mov  cx, [vew_fmend]          ; CX = FM window size
        sub  cx, FM_BASE-1
        cmp  byte [cur_mode], MODE_OB ; OB: 4 ports, as the parent
        jne  .fmsz
        mov  cx, 4
.fmsz:
        cmp  byte [cur_mode], MODE_CS
        jne  .one
        ; CS: [codec + FM (full)], [codec + FM 4] (212 only), [codec]
        cmp  byte [vew_fm], 0
        je   .nofmcs
        or   bx, bx
        jz   .go
        cmp  cx, 4
        je   .try2
        dec  bx
        jz   .fm4
.try2:  dec  bx
        jz   .nofm
        jmp  .end
.fm4:   mov  cx, 4
        jmp  .go
.nofmcs:
        or   bx, bx
        jz   .nofm
        jmp  .end
.one:   or   bx, bx
        jnz  .end
        cmp  byte [vew_fm], 0
        je   .nofm
.go:    call .codec
        mov  si, FM_BASE
        mov  ax, (M_FM << 8) | PA_OPT
        mov  dx, s_fm
        call plan_add
        jmp  .ok
.nofm:  call .codec
.ok:    pop  si
        pop  dx
        pop  cx
        pop  bx
        clc
        ret
.end:   pop  si
        pop  dx
        pop  cx
        pop  bx
        stc
        ret
.codec: push cx
        mov  si, [k_io1]
        mov  cx, 10                   ; the card decodes base..base+9
        mov  ax, (M_B << 8) | PA_A10
        xor  dx, dx
        call plan_add
        pop  cx
        ret

;  Codec un-mute (write-verified, retried ms-paced), OPL detect; the
;  /MIDI flip on the 212 (PCIC); the /TONE ding only on a CS hot-plug
;  (PCIC/OB play it after the summary, so the wait never reads as a hang).
;  CF = the codec never verified.
vew_bring:
        push ax
        push si
        mov  ax, [k_io1]
        add  ax, 4
        mov  [cbase], ax
        call ccwait                   ; cold power-on calibration (~20 ms+)
        mov  byte [cc_slow], 0
        call vew_unmute
        call vew_verify
        jnc  .cok
        mov  byte [cc_slow], 1        ; retry ms-paced (cold-codec quirk)
        call vew_unmute
        call vew_verify
        jc   .cbad
.cok:   mov  byte [vew_cod], 1
.cbad:
        mov  al, 0Ch                  ; I12: chip ID (this family: 8Ah/A0h)
        call ccget
        mov  [vew_cid], al
        test byte [mapflags], M_FM
        jz   .nofm
        call opl_detect
        mov  [vew_oplv], al
.nofm:
        cmp  byte [cur_mode], MODE_PCIC
        jne  .nflip
        cmp  byte [o_midi], 0
        je   .nflip
        test byte [k_model], K_212
        jz   .nflip
        call vew_midiflip             ; (transient: PCIC runs only)
.nflip:
        cmp  byte [cur_mode], MODE_CS
        jne  .done
        cmp  byte [o_tone], 0
        je   .done
        cmp  byte [vew_oplv], 0
        je   .done
        call fm_tone
.done:
        cmp  byte [vew_cod], 1        ; CF = codec never verified
        pop  si
        pop  ax
        ret

; ---- vew_unmute: DAC L/R at [o_vol]; Aux1/Aux2 muted; line-in open on
;      the 212 and JSC101.  On the 212 the OPL4's analog output is wired
;      into the codec's LINE INPUT, which powers up MUTED - digitally alive
;      but silent until I18/I19 are opened.  Those are MODE2-only: I12
;      bit6 makes them reachable.  The vendor sets MODE2, writes them and
;      clears MODE2 again - the un-mute survives (MODE2 gates addressing,
;      not the contents).  02h is the vendor's own value, +9 dB, which
;      compensates for the OPL4's output level - not a nominal 0 dB. ----
vew_unmute:
        push ax
        mov  al, 06h                  ; L DAC out: unmute, -1.5dB * vol
        mov  ah, [o_vol]
        call ccput
        mov  al, 07h                  ; R DAC out
        mov  ah, [o_vol]
        call ccput
        mov  al, 02h                  ; L/R Aux1: MUTED (stray analog only)
        mov  ah, 88h
        call ccput
        mov  al, 03h
        mov  ah, 88h
        call ccput
        mov  al, 04h                  ; L/R Aux2: MUTED (audibly bleeds)
        mov  ah, 88h
        call ccput
        mov  al, 05h
        mov  ah, 88h
        call ccput
        cmp  byte [vew_linin], 0      ; ---- 212 / JSC101: open LINE IN ----
        je   .done
        mov  al, 0Ch                  ; I12 |= MODE2: makes I18/I19 reachable
        call ccget
        or   al, 40h
        mov  ah, al
        mov  al, 0Ch
        call ccput
        mov  al, 12h                  ; I18 L line in: unmute, +9 dB
        mov  ah, 02h
        call ccput
        mov  al, 13h                  ; I19 R line in: unmute, +9 dB
        mov  ah, 02h
        call ccput
        mov  al, 0Ch                  ; I12 &= ~MODE2, as the vendor leaves it
        call ccget
        and  al, 0BFh
        mov  ah, al
        mov  al, 0Ch
        call ccput
.done:  pop  ax
        ret

vew_verify:                           ; CF clear = the Aux1 write landed
        push ax
        mov  al, 02h
        call ccget
        and  al, 9Fh
        cmp  al, 88h
        je   .ok
        pop  ax
        stc
        ret
.ok:    pop  ax
        clc
        ret

; ---- opl_wr: AL = OPL reg, AH = value, at the fixed FM port 388h --------
opl_wr:
        push cx
        push dx
        mov  dx, FM_BASE
        out  dx, al
        mov  cx, 60                   ; >= 3.3 us address settle
        call iodn
        inc  dx
        mov  al, ah
        out  dx, al
        mov  cx, 180                  ; >= 23 us data settle
        call iodn
        pop  dx
        pop  cx
        ret

; ---- opl_detect: classic timer-1 test.  AL = 0 none, 2 = OPL2, 3 = OPL3 -
opl_detect:
        push bx
        push dx
        mov  al, 04h
        mov  ah, 60h                  ; mask both timers
        call opl_wr
        mov  al, 04h
        mov  ah, 80h                  ; reset IRQ flags
        call opl_wr
        mov  dx, FM_BASE
        in   al, dx
        mov  bl, al                   ; status before
        mov  al, 02h
        mov  ah, 0FFh                 ; timer 1 preset
        call opl_wr
        mov  al, 04h
        mov  ah, 21h                  ; unmask + start timer 1
        call opl_wr
        mov  ax, 2
        call ms_delay                 ; >= 80 us tick
        mov  dx, FM_BASE
        in   al, dx
        mov  bh, al                   ; status after
        mov  al, 04h
        mov  ah, 60h                  ; clean up
        call opl_wr
        mov  al, 04h
        mov  ah, 80h
        call opl_wr
        and  bh, 0E0h
        cmp  bh, 0C0h                 ; timer 1 must have fired
        jne  .none
        mov  al, 3
        test bl, 06h                  ; OPL2 keeps timer status bits high
        jz   .r
        mov  al, 2
        jmp  .r
.none:  xor  al, al
.r:     pop  dx
        pop  bx
        ret

; ---- fm_tone: the ES1688GO "ding" on the fixed FM port.  Silent
;      modulator + carrier with a bell envelope (release 7 lets a bare
;      key-off ring out).  C0h carries the OPL3 L+R output-enable bits in
;      case a previous program left the YMF262 in native mode.  The FM
;      sums into the output amp after the codec, and that stage needs a
;      moment to bias up after the socket is powered: wait 2 s unless the
;      socket was already up. ----------------------------------------------
fm_tone:
        push ax
        push cx
        push si
        call fm_hush
        cmp  byte [wasup], 0
        jne  .ready
        mov  ax, 2000
        call ms_delay
        mov  byte [wasup], 1          ; the stage is up now; don't wait again
.ready:
        mov  si, vew_tonetab
        mov  cx, (vew_tonetab_end - vew_tonetab) / 2
.l:     lodsw                         ; AL = reg, AH = value
        call opl_wr
        loop .l
        test byte [k_model], K_212    ; the 212's FM passes the OPL4's own
        jz   .lv                      ; FM mix (-9 dB from power-up) and
        mov  ax, 0043h                ; the codec's line input: carrier at
        call opl_wr                   ; full level, or the ding is lost
.lv:                                  ; (heard on a 200LX, 2026-10-01)
        mov  ax, 1000                 ; ~1 s: strike + quiet sustain ring
        call ms_delay
        mov  al, 0B0h
        mov  ah, 12h                  ; key off; release 7 rings out
        call opl_wr
        mov  ax, 400                  ; let the release finish...
        call ms_delay
        call fm_hush                  ; ...then leave the chip silent
        pop  si
        pop  cx
        pop  ax
        ret

; ---- fm_hush: key every channel off, full attenuation, rhythm off ------
fm_hush:
        push ax
        push bx
        push cx
        mov  bl, 80h                  ; 80h..95h: sustain 0, release 15
        mov  cx, 22
.r:
        mov  al, bl
        mov  ah, 0Fh
        call opl_wr
        inc  bl
        loop .r
        mov  bl, 0B0h                 ; B0h..B8h: key-on lives in bit 5
        mov  cx, 9
.h:
        mov  al, bl
        xor  ah, ah
        call opl_wr
        inc  bl
        loop .h
        mov  bl, 40h                  ; 40h..55h: full attenuation - what
        mov  cx, 22                   ; actually silences the chip
.t:
        mov  al, bl
        mov  ah, 3Fh
        call opl_wr
        inc  bl
        loop .t
        mov  al, 0BDh                 ; rhythm mode off, no drums
        xor  ah, ah
        call opl_wr
        pop  cx
        pop  bx
        pop  ax
        ret

; Carrier TL = 18h (-18 dB): this card HAS no FM volume anywhere, so the
; operator's own Total Level is the only knob that exists.
vew_tonetab: db 0x20,0x01, 0x40,0x3F, 0x60,0xF5, 0x80,0x77   ; modulator
         db 0x23,0x01, 0x43,0x18, 0x63,0xF5, 0x83,0x77       ; carrier -18dB
         db 0xC0,0x31, 0xBD,0x00                              ; additive, L+R
         db 0xA0,0x41, 0xB0,0x32                              ; ~438 Hz key-on
vew_tonetab_end:
