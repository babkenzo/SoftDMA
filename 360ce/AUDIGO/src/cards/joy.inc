;==========================================================================
;  FAMILY JOY - I-O DATA PCJOY2 game/MIDI adapter.  Parent: pcjoy2-enabler
;  (PCJOY2GO 1.2, C, PCIC only); the CS backend is new here.  No OB
;  backend: see the note below.
;
;  No MANFID; VERS_1 "PCJOY2".  COR at attribute 200h (from CISTPL_CONFIG),
;  config index 1, written as a plain index (pulse-mode IRQ, as the C
;  enabler did).  Two I/O ranges under that one configuration:
;      330h-331h  MPU-401 UART (MIDI in/out; /MPU= 300/310/320/330)
;      201h       gameport
;  The card has no IRQ-steering register of its own: the host routes its
;  IREQ# (the UART's) - default IRQ 5.  The UART drives MIDI out fine
;  (MT-32/CM-32L games play) but does not reliably return the 0FEh reset
;  ACK, so success is gated on write-ready, not on the ACK.
;  OB: 8-bit windows, and the MPU status register sits at the odd 331h -
;  the OmniBook reaches only even addresses.
;  LX (HP 100LX/200LX): the palmtop's slot is 8-bit itself, so 331h
;  answers; the gameport and the MPU take one window each.
;==========================================================================
joy_mpu   equ rfam+0                  ; 0 none / 1 write-ready / 2 FEh ACK
joy_en    equ rfam+1                  ; M_MPU / M_JOY planned

joy_setup:
        mov  byte [joy_en], M_MPU|M_JOY
        cmp  byte [o_nompu], 0
        je   .a
        and  byte [joy_en], ~M_MPU
.a:     cmp  byte [o_nojoy], 0
        je   .b
        and  byte [joy_en], ~M_JOY
.b:     cmp  byte [joy_en], 0
        jne  .c
        mov  al, E_NOTHING
        stc
        ret
.c:     mov  ax, [o_mpu]              ; MPU port 300/310/320/330
        test byte [joy_en], M_MPU     ; (only checked when it is planned)
        jz   .d
        cmp  ax, 0300h
        jb   .badm
        cmp  ax, 0330h
        ja   .badm
        test al, 0Fh
        jz   .d
.badm:  mov  al, E_MPU
        stc
        ret
.d:
        mov  [k_io1], ax
        mov  [mpu_port], ax
        mov  al, [o_irq]              ; IRQ: default 5, 0 = none
        cmp  al, 0FFh
        jne  .i
        mov  al, 5
.i:     or   al, al
        jnz  .j
        mov  al, 0FFh
.j:     mov  [k_irq], al
        mov  byte [k_cor], 1
        clc
        ret

joy_plan:
        or   ax, ax
        jz   .t0
        stc
        ret
.t0:    push cx
        push dx
        push si
        call plan_clear
        mov  byte [pl_pccor], 1
        mov  byte [pl_obcor], 1
        mov  byte [pl_cscor], 1
        mov  byte [pl_lxcor], 1
        mov  byte [pl_cslvl], 1       ; CS grants a level IRQ: match the COR
        mov  byte [pl_r07], 22h       ; data size from the card's IOIS16#
        mov  word [pl_irqmsk], 06A0h  ; 5, 7, 9, 10
        test byte [joy_en], M_JOY
        jz   .m
        mov  si, 201h
        mov  cx, 1
        mov  ax, M_JOY << 8
        xor  dx, dx
        call plan_add
.m:     test byte [joy_en], M_MPU
        jz   .ok
        mov  si, [k_io1]
        mov  cx, 2
        mov  ax, M_MPU << 8
        xor  dx, dx
        call plan_add
.ok:    pop  si
        pop  dx
        pop  cx
        clc
        ret

;  MPU-401 probe.  Status (mpu+1) bit6 (DRR) low = ready to accept a byte;
;  an absent port floats FFh.  A reset (FFh) whose FEh ACK arrives is a
;  bonus.  Never fails the enable.
joy_bring:
        push ax
        push cx
        push dx
        mov  byte [joy_mpu], 0
        test byte [mapflags], M_MPU
        jz   .r
        mov  ax, 20
        call ms_delay
        mov  dx, [k_io1]
        inc  dx
        in   al, dx
        cmp  al, 0FFh                 ; open bus - nothing decoding
        je   .r
        mov  al, 0FFh                 ; reset -> UART mode
        out  dx, al
        mov  cx, 60000
.w:     in   al, dx
        test al, 80h                  ; data ready: read the ACK
        jz   .ack
        loop .w
        in   al, dx                   ; no ACK: present if write-ready
        test al, 40h
        jnz  .r
        mov  byte [joy_mpu], 1
        jmp  .r
.ack:   mov  byte [joy_mpu], 1
        mov  dx, [k_io1]
        in   al, dx
        cmp  al, 0FEh
        jne  .r
        mov  byte [joy_mpu], 2
.r:     pop  dx
        pop  cx
        pop  ax
        clc
        ret
