;==========================================================================
;  FAMILY XG - Yamaha PCC10XG (an MU10-class XG tone generator behind an
;  8-byte I/O window, plus a DIN MIDI UART).  Parent: pcc10xgo (PCC10XGO
;  0.3).  No OB backend: see the note below.
;
;  No MANFID: VERS_1 "YAMAHA Corp." / "YAMAHA PCC10XG".  CISTPL_CONFIG:
;  registers at attribute 200h (COR, CCSR at 202h, PRR at 204h).  The COR
;  index picks the base: 390h idx 5 (default), 3A0h 6, 3B0h 7, 0D0h 2,
;  1D0h 3, 2D0h 4.  One 8-byte 8-bit window:
;      base+0..+3  AWM2 tone-generator bus (addr lo/hi, data, control)
;      base+4..+7  DIN MIDI UART (data at +5, status at +6, ctrl at +7)
;  Vcc 5V only: the CIS asks for Vpp1 5V and the vendor drives both Vpp
;  rails, but the card plays with 0V on both, so neither is driven.  No
;  IRQ is needed for playback; /I=n steers IREQ# for the DIN UART's
;  receive side.
;  The direct path leaves the socket the way IBM's Socket Services 1.37
;  leaves it on a ThinkPad 755 (RF5C266), register for register: power
;  bit 6, 03h bit 7 (ring indicate), 06h bit 5 (MEMCS16 full decode), 07h
;  = 02h.  A ThinkPad 360 (RF5C366) played the card under that stack and
;  not under the old values.
;  Two things that are not obvious:
;    1. The RTC periodic interrupt must already be running when the
;       socket is enabled, or the card comes up mute with every register
;       reading correctly (measured on a ThinkPad 235).  Started here
;       (512 Hz, IRQ8 unmasked); whatever handler is there services it.
;       /NORTC skips it.  With /CARD=XG it starts before the socket is
;       powered, as the parent did; otherwise as soon as the card is known.
;    2. The tone generator needs its wake-up (reg 0 <- 81h, then ctrl
;       bit 4) after the window is up, or it stays silent.
;  Both steps came from analysing Yamaha's Windows drivers (no vendor code
;  is reproduced here).
;  OB: an 8-bit card, and the address-high byte and control register are
;  odd - the OmniBook reaches only even addresses.
;  LX: the palmtop's 8-bit slot would reach those registers, but the synth
;  software behind the card (Yamaha's driver: about 330 KB resident, a
;  512 Hz tick on the RTC's IRQ 8, floating point emulated without an FPU)
;  needs more CPU and memory than an 80186 palmtop has.
;==========================================================================
xg_tg     equ rfam+0                  ; tone generator wake ran
xg_uart   equ rfam+1                  ; DIN UART reset ran

xg_base   dw 0390h                    ; resident: the /DIN service's port
xg_wr3sv  db 0
xg_bases: dw 0390h
          db 05h
          dw 03A0h
          db 06h
          dw 03B0h
          db 07h
          dw 00D0h
          db 02h
          dw 01D0h
          db 03h
          dw 02D0h
          db 04h
          dw 0
xg_irqs:  db 5, 7, 9, 10, 11, 12, 0

xg_setup:
        push si
        mov  ax, 0390h
        cmp  byte [o_io1gv], 0
        je   .io
        mov  ax, [o_io1]
.io:    mov  si, xg_bases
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
        mov  al, [o_irq]
        mov  si, xg_irqs
        call io_irq3
        jc   .bad
        mov  [k_irq], al
        call rtc_on                   ; before the socket is enabled
        pop  si
        clc
        ret
.bad:   pop  si
        stc
        ret

xg_plan:
        or   ax, ax
        jz   .t0
        stc
        ret
.t0:    push cx
        push dx
        push si
        call plan_clear
        mov  al, [k_cor]
        mov  [pl_obcor], al
        or   al, 40h
        mov  [pl_cscor], al           ; CS: always level
        and  al, 3Fh
        cmp  byte [k_irq], 0FFh
        je   .pc
        or   al, 40h                  ; PCIC: level IREQ only with an IRQ
.pc:    mov  [pl_pccor], al
        xor  al, al
        cmp  byte [o_spkr], 0         ; CCSR audio bit = host speaker line
        je   .cc0
        mov  al, 08h
        jmp  .cc
.cc0:   cmp  byte [cur_mode], MODE_CS ; CS: COR only unless /SPKR (parent)
        jne  .cc
        mov  al, 0FFh
.cc:    mov  [pl_ccsr], al
        mov  byte [pl_spk16], 2       ; PCIC: the controller's #SPKR route
        cmp  byte [o_spkr], 0         ; (reg 16h bit 4) off, or on with
        je   .sk                      ; /SPKR - as the VEW family does
        mov  byte [pl_spk16], 1
.sk:    mov  byte [pl_pwr], 0F0h      ; + no reset on resume (bit 6)
        mov  byte [pl_r03], 0E0h      ; ring indicate, reset off, I/O card
        mov  byte [pl_r03i], 0F0h     ; ... + IRQ steer
        mov  byte [pl_r07], 02h       ; window 0 data size from IOIS16#
        mov  byte [pl_r06x], 20h      ; MEMCS16 full decode
        mov  byte [pl_lines], 16
        mov  word [pl_irqmsk], 1EA0h  ; 5, 7, 9, 10, 11, 12
        mov  si, [k_io1]
        mov  cx, 8
        mov  ax, M_MPU << 8
        xor  dx, dx
        call plan_add
        pop  si
        pop  dx
        pop  cx
        clc
        ret

xg_bring:
        push ax
        mov  ax, [k_io1]
        mov  [xg_base], ax
        call tg_wake
        call din_init
        pop  ax
        clc
        ret

; ---- tg_put: AL = control value, written the way the card wants it:
;      a write of 0 to +4 must precede every write to +3 (load-bearing;
;      without it the control writes do not take). ------------------------
tg_put:
        push cx
        push dx
        push ax
        mov  dx, [xg_base]
        add  dx, 4
        xor  al, al
        out  dx, al
        mov  cx, 4
        call iodn
        pop  ax
        push ax
        mov  dx, [xg_base]
        add  dx, 3
        out  dx, al
        mov  cx, 4
        call iodn
        pop  ax
        pop  dx
        pop  cx
        ret

; ---- tg_wake: the wake-up (register 0 <- 81h, then control bit 4) ------
tg_wake:
        push ax
        push dx
        mov  dx, [xg_base]
        add  dx, 3
        in   al, dx                   ; control: raise bit 5 for the write
        or   al, 20h
        call tg_put
        mov  al, 81h                  ; register 0 <- 81h
        call tg_reg0
        mov  dx, [xg_base]
        add  dx, 3
        in   al, dx
        and  al, 0DFh                 ; drop bit 5 again
        call tg_put
        mov  ax, 2
        call ms_delay
        mov  dx, [xg_base]
        add  dx, 3
        in   al, dx
        and  al, 0F7h                 ; clear bit 3, set bit 4 = chip enable
        or   al, 10h
        call tg_put
        mov  ax, 10
        call ms_delay
        mov  byte [xg_tg], 1
        pop  dx
        pop  ax
        ret

; ---- tg_reg0: AL -> register 0, the bus already in write mode ----------
tg_reg0:
        push ax
        push cx
        push dx
        mov  [xg_wr3sv], al
        mov  dx, [xg_base]
        xor  al, al
        out  dx, al                   ; addr lo
        mov  cx, 2
        call iodn
        inc  dx
        xor  al, al                   ; addr hi
        out  dx, al
        mov  cx, 2
        call iodn
        inc  dx
        mov  al, [xg_wr3sv]
        out  dx, al                   ; data
        mov  cx, 2
        call iodn
        pop  dx
        pop  cx
        pop  ax
        ret

; ---- din_init: reset the DIN MIDI UART ---------------------------------
din_init:
        push ax
        push cx
        push dx
        mov  dx, [xg_base]
        add  dx, 7
        mov  al, 80h                  ; reset strobe
        out  dx, al
        mov  cx, 4
        call iodn
        xor  al, al
        out  dx, al
        mov  cx, 4
        call iodn
        in   al, dx                   ; pulse bits 1-2
        or   al, 06h
        out  dx, al
        mov  cx, 4
        call iodn
        and  al, 0F9h
        out  dx, al
        mov  cx, 4
        call iodn
        mov  dx, [xg_base]
        add  dx, 6                    ; clear the status latches
        in   al, dx
        and  al, 0CFh
        out  dx, al
        mov  byte [xg_uart], 1
        pop  dx
        pop  cx
        pop  ax
        ret

; ---- din_send: AL = MIDI byte out of the DIN UART (busy-waited).  Runs
;      from the INT 2Fh handler, where DS is the caller's: the base MUST be
;      read through CS (through DS it lands on a foreign port, the busy poll
;      never clears and every byte burns all 65535 spins). ---------------
din_send:
        push ax
        push cx
        push dx
        push ax
        mov  cx, 0FFFFh
        mov  dx, [cs:xg_base]
        add  dx, 6
.wait:  in   al, dx
        test al, 01h                  ; transmitter busy
        jz   .go
        loop .wait
.go:    pop  ax
        mov  dx, [cs:xg_base]
        add  dx, 5
        out  dx, al
        pop  dx
        pop  cx
        pop  ax
        ret

; ---- din_panic: All Sound Off (CC120) on all 16 channels, out of the DIN
din_panic:
        push ax
        push bx
        xor  bl, bl
.ch:    mov  al, 0B0h
        or   al, bl
        call din_send
        mov  al, 120
        call din_send
        xor  al, al
        call din_send
        inc  bl
        cmp  bl, 16
        jb   .ch
        pop  bx
        pop  ax
        ret

; ---- rtc_on: RTC periodic interrupt on (512 Hz), IRQ8 + cascade unmasked.
;      Port I/O only (the CS hot-plug path runs it too). ------------------
rtc_on:
        cmp  byte [o_nortc], 0
        jne  .out
        push ax
        pushf
        cli
        mov  al, 0Ah                  ; rate: 512 Hz
        out  70h, al
        in   al, 71h
        and  al, 0F0h
        or   al, 07h
        push ax
        mov  al, 0Ah
        out  70h, al
        pop  ax
        out  71h, al
        mov  al, 0Bh                  ; periodic interrupt enable
        out  70h, al
        in   al, 71h
        or   al, 40h
        push ax
        mov  al, 0Bh
        out  70h, al
        pop  ax
        out  71h, al
        mov  al, 0Ch                  ; clear any pending flag
        out  70h, al
        in   al, 71h
        in   al, 0A1h                 ; unmask IRQ8 and the cascade
        and  al, 0FEh
        out  0A1h, al
        in   al, 21h
        and  al, 0FBh
        out  21h, al
        popf
        pop  ax
.out:   ret

; ---- /DIN resident half: an INT 2Fh synth service --------------------------
;      AH = [mux_id]:  AL=00 -> AL=FFh "present"
;                      AL=01, DL = byte -> out of the DIN UART
;      anything else on our id, and every other id, chains.
old2f    dd 0
mux_id   db 0BDh

din_int2f:
        cmp  ah, [cs:mux_id]
        je   .mine
        jmp  far [cs:old2f]
.mine:
        cmp  al, 00h
        je   .present
        cmp  al, 01h
        je   .byte
        jmp  far [cs:old2f]
.present:
        mov  al, 0FFh
        iret
.byte:
        push ax
        mov  al, dl
        call din_send
        pop  ax
        iret
