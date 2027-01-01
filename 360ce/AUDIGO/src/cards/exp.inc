;==========================================================================
;  FAMILY EXP - EXP "GAME/MIDI G3" game port + MIDI card (OEM: Argosy
;  Research), and its gameport-only siblings.  Parent: expgx-enabler
;  (EXPGXGO 0.6).  No OB backend: see the note below.
;
;  No CISTPL_MANFID: identified by CISTPL_VERS_1 - "GAME/MIDI" = the G3,
;  plain "GAME" = a gameport-only sibling (checked last in the manifest,
;  and only on a card without a MANFID).  CISTPL_CONFIG: COR only, at
;  attribute 100h.  Two configurations, one 8-byte 8-bit block each, 10
;  address lines:  idx 1 = 200h-207h (default)   idx 2 = 208h-20Fh.
;  The gameport register is base+1 (classic 201h).  The G3's MIDI side is
;  a 16550-class UART the CIS does not declare, at 250h (idx 1) or 260h
;  (idx 2); divisor 24 = 31250 baud at the card's ~12 MHz clock.  No IRQ
;  is declared anywhere; the card never asserts IREQ.
;  /MIDI[=hex] (PCIC): put the UART at a host base of choice (330h
;  default) through the window-1 offset registers of the Cirrus/Ricoh
;  82365 superset; a controller without them falls back to the native
;  base.  MPU-401 semantics on top are MPUSHIM's job.
;  OB: an 8-bit card - the OmniBook reaches only its even registers, so
;  LCR/DLM/LSR are unreachable and MIDI framing can never be set (measured
;  on a 425, 2026-08-23).
;==========================================================================
exp_midi  equ rfam+0                  ; 1 = the card has the MIDI UART
exp_host  equ rfam+1                  ; dw host base of the UART
exp_lsr   equ rfam+3                  ; LSR after init (60h = alive)
exp_joy   equ rfam+4                  ; gameport register sample
exp_atcs  equ rfam+5                  ; /MIDI asked on CS/OB: ignored

exp_setup:
        mov  ax, 0200h
        cmp  byte [o_io1gv], 0
        je   .io
        mov  ax, [o_io1]
.io:    mov  cl, 1
        cmp  ax, 0200h
        je   .iok
        inc  cl
        cmp  ax, 0208h
        je   .iok
        mov  al, E_IO
        stc
        ret
.iok:   mov  [k_io1], ax
        mov  [k_cor], cl
        mov  ax, 0250h                ; the UART follows the config
        cmp  cl, 2
        jne  .mb
        mov  ax, 0260h
.mb:    mov  [k_io2], ax
        mov  [exp_host], ax
        mov  byte [exp_midi], 1       ; G3, or forced: assume MIDI
        cmp  byte [matched], 0
        je   .m1
        cmp  byte [k_model], 0
        jne  .m1
        mov  byte [exp_midi], 0       ; gameport-only sibling
.m1:    mov  byte [k_irq], 0FFh
        cmp  byte [o_midi], 0
        je   .ok
        cmp  byte [cur_mode], MODE_PCIC
        je   .pc
        mov  byte [exp_atcs], 1       ; CS/OB: native base, said so
        jmp  .ok
.pc:    mov  ax, [o_mhost]
        or   ax, ax
        jnz  .h
        mov  ax, 0330h
.h:     cmp  ax, 0100h                ; a real port, and the 8-byte window
        jb   .badh                    ; stays below the PCIC/COM1 area
        cmp  ax, 03E0h - 8
        ja   .badh
        mov  [exp_host], ax
.ok:    clc
        ret
.badh:  mov  al, E_MIDI
        stc
        ret

exp_plan:
        or   ax, ax
        jz   .t0
        stc
        ret
.t0:    push bx
        push cx
        push dx
        push si
        call plan_clear
        mov  al, [k_cor]
        mov  [pl_pccor], al           ; plain index everywhere: no IRQ
        mov  [pl_obcor], al
        mov  [pl_cscor], al
        mov  si, [k_io1]
        mov  cx, 8
        mov  ax, M_JOY << 8
        xor  dx, dx
        call plan_add
        cmp  byte [exp_midi], 0
        je   .ok
        mov  si, [exp_host]           ; PCIC: host base (offset regs remap)
        cmp  byte [cur_mode], MODE_PCIC
        je   .w1
        mov  si, [k_io2]              ; CS/OB: the card's own base
.w1:    mov  cx, 8
        mov  ax, M_MPU << 8
        xor  dx, dx
        call plan_add
        mov  byte [pl_w1set], 1       ; scrub a stale offset too
        mov  ax, [k_io2]
        sub  ax, si
        mov  [pl_w1off], ax
.ok:    pop  si
        pop  dx
        pop  cx
        pop  bx
        clc
        ret

;  UART: 8N1, divisor 24 = 31250 baud, FIFOs on, MCR 0, IER 0; LSR 60h =
;  alive.  Then sample the gameport.  Never fails the enable.
exp_bring:
        push ax
        push dx
        cmp  byte [exp_midi], 0
        je   .joy
        cmp  byte [cur_mode], MODE_PCIC
        jne  .cs
        mov  ax, [pl_base+2]          ; after a refused offset: native
        jmp  .hs
.cs:    mov  ax, [k_io2]
.hs:    mov  [exp_host], ax
        mov  dx, ax
        add  dx, 3                    ; LCR: DLAB on
        mov  al, 80h
        out  dx, al
        mov  dx, [exp_host]           ; divisor latch = 24
        mov  al, 24
        out  dx, al
        inc  dx
        xor  al, al
        out  dx, al
        mov  dx, [exp_host]
        add  dx, 3                    ; LCR: 8N1, DLAB off
        mov  al, 03h
        out  dx, al
        inc  dx                       ; MCR = 0 (as the vendor stack runs)
        xor  al, al
        out  dx, al
        mov  dx, [exp_host]
        inc  dx                       ; IER = 0: no UART interrupts
        xor  al, al
        out  dx, al
        mov  dx, [exp_host]
        add  dx, 2                    ; FCR: FIFOs on
        mov  al, 01h
        out  dx, al
        mov  dx, [exp_host]
        add  dx, 5                    ; LSR -> liveness
        in   al, dx
        mov  [exp_lsr], al
.joy:   mov  dx, [k_io1]
        inc  dx                       ; the gameport register (base+1)
        in   al, dx
        mov  [exp_joy], al
        pop  dx
        pop  ax
        clc
        ret
