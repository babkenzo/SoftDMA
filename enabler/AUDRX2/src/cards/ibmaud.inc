;==========================================================================
;  FAMILY IBM - IBM PCMCIA Audio Adapter (P/N 0933967, VERS_1
;  "IBM | NON-DSP AUDIO").  Parent: ibmaudgo (IBMAUDGO 0.4).
;
;  MANFID 00A4/0022.  Config registers at attribute FFF0h (COR + CCSR) -
;  above the 16 KB probe window, so the backends re-point the attribute
;  window at the COR's own 4 KB page first.  Single entry, index 1; the COR
;  is written 41h (index 1 + level IREQ, the value the vendor stack
;  writes).  The CCSR is left alone (a vendor-configured card reads 00).
;
;  TWO I/O windows, and the CIS entry (201h-336h) is a HULL, not the
;  decode.  The card decodes 10 address lines, so it answers four aliases;
;  the vendor's own configuration tool states the real pairs:
;      250h-25Fh + 340h-347h        650h-65Fh + 740h-747h
;      A50h-A5Fh + B40h-B47h        E50h-E5Fh + F40h-F47h
;  Window 0 = the 16-byte control block, window 1 = the 8-byte data block
;  (sample FIFO, status, play position - driven with word writes).  /IO1
;  picks the pair; /IO2 only overrides the pairing.  No IRQ by default:
;  once steered the card interrupts every 8.19 ms, idle or not.  /I=5, 10,
;  11 or 15.  Vcc only - the card has no Vpp.
;  No OB backend.  On an OmniBook 425 (2026-09-30) the card enables fully -
;  COR at FFF0h verified, both blocks decode, both byte lanes answer
;  (25Bh/343h driven, a word read of 342h = 001Ah), the codec takes its
;  control frames - but its play position never leaves 0: IBMPLAY
;  consumed 0 words, with or without I/O wait states on the data window.
;  It plays on PCIC hosts.  Cause not found.
;==========================================================================
ibm_w0   equ rfam+0                   ; 1 = control block decodes
ibm_w1   equ rfam+1                   ; 1 = data block decodes

ibm_irqs: db 5, 10, 11, 15, 0

ibm_setup:
        push si
        mov  ax, 0250h
        cmp  byte [o_io1gv], 0
        je   .w0
        mov  ax, [o_io1]
.w0:    mov  bx, ax                   ; one of x50h, x = 2, 6, A, E
        and  bx, 03FFh
        cmp  bx, 0250h
        jne  .badio
        test ah, 0F0h
        jnz  .badio
        cmp  byte [cur_mode], MODE_OB ; the OB SS refuses bases > 3FFh
        jne  .w0ok
        cmp  ax, 03FFh
        ja   .badio
.w0ok:  mov  [k_io1], ax
        and  ax, 0FC00h               ; the paired data block
        or   ax, 0340h
        cmp  byte [o_io2gv], 0
        je   .w1
        mov  ax, [o_io2]
.w1:    test al, 0Fh
        jnz  .badio2
        mov  [k_io2], ax
        mov  al, [o_irq]
        mov  si, ibm_irqs
        call io_irq3
        jc   .bad
        mov  [k_irq], al
        mov  byte [k_cor], 1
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

; CS tries: (16-bit, 10 lines), (8-bit, 10), (16-bit, 16), (8-bit, 16).
ibm_plan:
        push bx
        push cx
        push dx
        push si
        push ax
        call plan_clear
        mov  byte [pl_pccor], 41h     ; index 1 + level IREQ, all backends
        mov  byte [pl_obcor], 41h
        mov  byte [pl_cscor], 41h
        mov  byte [pl_r07], 0B2h      ; read back off the vendor stack: win0
                                      ; IOCS16 from the card, win1 16-bit +
                                      ; IOCS16 + wait
        mov  byte [pl_r03i], 0E0h     ; the vendor sits at EAh
        mov  word [pl_irqmsk], 8C20h  ; 5, 10, 11, 15
        pop  bx
        mov  dl, PA_16
        cmp  byte [cur_mode], MODE_CS
        je   .cs
        or   bx, bx
        jz   .go
        jmp  .end
.cs:    cmp  bx, 4
        jae  .end
        test bl, 1
        jz   .a
        xor  dl, dl
.a:     test bl, 2
        jz   .go
        mov  byte [pl_lines], 16
.go:    mov  si, [k_io1]
        mov  cx, 16
        xor  al, al                   ; control: the card decides
        cmp  byte [cur_mode], MODE_CS
        jne  .c0
        mov  al, dl                   ; CS: the parents' same byte on both
.c0:    mov  ah, M_B
        push dx
        xor  dx, dx
        call plan_add
        pop  dx
        mov  si, [k_io2]
        mov  cx, 8
        mov  al, dl
        mov  ah, M_B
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

;  Verify (I/O reads only): control +0Ah and data +2 must not float FF.
;  CF = the control block is dead.
ibm_bring:
        push ax
        push dx
        mov  ax, 20
        call ms_delay
        mov  dx, [k_io1]
        add  dx, 0Ah                  ; A0h expected
        in   al, dx
        cmp  al, 0FFh
        je   .n0
        mov  byte [ibm_w0], 1
.n0:    mov  dx, [k_io2]
        add  dx, 2                    ; 1Ah expected
        in   al, dx
        cmp  al, 0FFh
        je   .n1
        mov  byte [ibm_w1], 1
.n1:    cmp  byte [ibm_w0], 1         ; CF = control block dead
        pop  dx
        pop  ax
        ret
