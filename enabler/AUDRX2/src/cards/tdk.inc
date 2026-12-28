;==========================================================================
;  FAMILY TDK - TDK MusicCard MC-8000 (MW-8232) and DMC-9000 (MW-8432).
;  Parent: mc8kgo (MC8KGO 0.4).
;
;  MANFID 0105/0100 on both models; VERS_1 "MW-84.." = DMC-9000.  Config
;  registers at attribute 100h (COR + CCSR + PRR + SCR).  Config index 0 =
;  TWO 16-byte I/O windows:  MC-8000 240h + 320h,  DMC-9000 260h + 320h.
;    window 0 MUST BE 16-BIT: the EMU8200 register block (PTR at +0Eh,
;      DATA0 at +4/+6, DATA1..3 at +8/+0Ah/+0Ch) reads torn words through
;      an 8-bit window;
;    window 1 (8-bit): a 16550 with registers 2 apart = the MIDI DIN
;      (divisor 5 = 31250 baud); its idle LSR at +0Ah reads 60h.
;  This only configures the card; synth init is TDKSYN's job.  CCSR (attr
;  102h) = 02h, the Audio bit, as on a vendor-enabled card.  No IRQ by
;  default (the DOS stack is trap-driven); the CIS allows 5, 7, 10.
;  OB: measured on a 425 with a DMC-9000 (2026-09-30): the EMU pointer reads
;  as live 16-bit words and the EMU8000 detect passes (HWCF1 0058h, HWCF2
;  000Fh); the UART's registers sit at even offsets.
;==========================================================================
tdk_w0   equ rfam+0                   ; 1 = window 0 decodes
tdk_uart equ rfam+1                   ; 1 = idle 16550 LSR seen

tdk_irqs: db 5, 7, 10, 0

tdk_setup:
        push si
        mov  ax, 0240h                ; window 0 default per model
        cmp  byte [k_model], 1
        jne  .m
        mov  ax, 0260h
.m:     cmp  byte [o_io1gv], 0
        je   .w0
        mov  ax, [o_io1]
.w0:    test al, 0Fh                  ; 16-byte windows: aligned
        jnz  .badio
        mov  [k_io1], ax
        mov  ax, 0320h
        cmp  byte [o_io2gv], 0
        je   .w1
        mov  ax, [o_io2]
.w1:    test al, 0Fh
        jnz  .badio2
        mov  [k_io2], ax
        mov  al, [o_irq]
        mov  si, tdk_irqs
        call io_irq3                  ; FF/0 = none, else from the list
        jc   .bad
        mov  [k_irq], al
        mov  byte [k_cor], 0
        pop  si
        clc
        ret
.badio: mov  al, E_IO
        jmp  .bad
.badio2:
        mov  al, E_IO2
.bad:   pop  si
        stc
        ret

; ---- io_irq3: AL = /I (FFh/0 = none), SI -> list.  AL = k_irq, CF +
;      AL = E_IRQ if not in the list. ------------------------------------
io_irq3:
        cmp  al, 0FFh
        je   .none
        or   al, al
        jz   .none
        call irq_in
        jnc  .r
        mov  al, E_IRQ
        stc
        ret
.none:  mov  al, 0FFh
.r:     clc
        ret

; CS tries: (window 0 16-bit, 16 lines), (16-bit, 10), (8-bit, 16),
; (8-bit, 10) - not every CS stack honours the attribute or the lines.
tdk_plan:
        push bx
        push cx
        push dx
        push si
        push ax
        call plan_clear
        mov  byte [pl_cslvl], 1       ; level IREQ only with a granted IRQ
        mov  byte [pl_ccsr], 02h      ; the Audio bit
        mov  al, [o_iow]              ; PCIC reg 07h: win0 16-bit + wait
        or   al, al                   ; state (a TP755 needs the wait)
        jnz  .iow
        mov  al, 09h
.iow:   mov  [pl_r07], al
        mov  word [pl_irqmsk], 04A0h  ; 5, 7, 10
        pop  bx
        mov  dl, PA_16
        mov  byte [pl_lines], 16
        cmp  byte [cur_mode], MODE_CS
        je   .cs
        or   bx, bx
        jz   .go
        jmp  .end
.cs:    cmp  bx, 4
        jae  .end
        test bl, 1
        jz   .l16
        mov  byte [pl_lines], 10
.l16:   test bl, 2
        jz   .go
        xor  dl, dl
.go:    mov  si, [k_io1]
        mov  cx, 16
        mov  al, dl
        mov  ah, M_B
        push dx
        xor  dx, dx
        call plan_add
        pop  dx
        mov  si, [k_io2]
        mov  cx, 16
        mov  ax, M_MPU << 8
        xor  dx, dx
        call plan_add
        pop  si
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

;  Post-enable verify (I/O reads only): window 0 decodes unless +0, +2
;  and the EMU PTR at +0Eh all read FF; the DIN 16550's LSR at +0Ah
;  (stride 2) reads THRE|TEMT when idle.  CF = window 0 dead.
tdk_bring:
        push ax
        push bx
        push dx
        mov  ax, 20                   ; let the windows settle
        call ms_delay
        mov  dx, [k_io1]
        in   al, dx
        mov  bl, al
        add  dx, 2
        in   al, dx
        and  bl, al
        add  dx, 0Ch                  ; the EMU PTR port
        in   al, dx
        and  bl, al
        cmp  bl, 0FFh                 ; all three FF = an FF wall
        je   .w0done
        mov  byte [tdk_w0], 1
.w0done:
        mov  dx, [k_io2]
        add  dx, 0Ah                  ; 16550 LSR at stride 2
        in   al, dx
        cmp  al, 0FFh
        je   .udone
        and  al, 60h
        cmp  al, 60h                  ; THRE|TEMT = an idle transmitter
        jne  .udone
        mov  byte [tdk_uart], 1
.udone:
        cmp  byte [tdk_w0], 1         ; CF = window 0 dead
        pop  dx
        pop  bx
        pop  ax
        ret
