;==========================================================================
;  CS4231A-FAMILY CODEC ACCESS  (shared by SCP-55 and VEW; resident)
;  A cold codec silently DROPS microsecond-paced register writes (the
;  CS4231A-KQ lesson, vew21xgo doc), so callers verify and retry with
;  [cc_slow] = 1 (millisecond pacing).  IAR at [cbase], IDR at +1.
;==========================================================================
cbase    dw 0
cc_slow  db 0

; ---- ccwait: poll IAR not-busy (0x80 = calibrating/resync), bounded -----
ccwait:
        push ax
        push cx
        push dx
        push si
        mov  dx, [cbase]
        mov  si, 12                   ; ~720k polls, worst case ~1.5 s
.o:     mov  cx, 60000
.i:     in   al, dx
        test al, 80h
        jz   .r
        loop .i
        dec  si
        jnz  .o
.r:     pop  si
        pop  dx
        pop  cx
        pop  ax
        ret

ccput:                                ; AL = index, AH = value
        push ax
        push dx
        call ccwait
        mov  dx, [cbase]
        out  dx, al                   ; select index
        call ccdel
        inc  dx
        mov  al, ah
        out  dx, al                   ; write data
        call ccdel
        pop  dx
        pop  ax
        ret

ccput_mce:                            ; AL = index, AH = value, MCE held
        push ax
        push dx
        push ax
        call ccwait
        mov  dx, [cbase]
        or   al, 40h                  ; index | MCE
        out  dx, al
        call ccdel
        inc  dx
        mov  al, ah
        out  dx, al
        call ccdel
        pop  ax
        call ccwait                   ; drop MCE: re-select the bare index
        mov  dx, [cbase]
        and  al, 3Fh
        out  dx, al
        call ccdel
        push ax
        mov  ax, 2                    ; post-MCE settle
        call ms_delay
        pop  ax
        pop  dx
        pop  ax
        ret

ccget:                                ; AL = index -> AL = value
        push dx
        call ccwait
        mov  dx, [cbase]
        out  dx, al
        call ccdel
        inc  dx
        in   al, dx
        pop  dx
        ret

ccdel:                                ; inter-op settle: ~200 port reads,
        push cx                       ; or 2 ms on the slow retry pass
        cmp  byte [cc_slow], 0
        jne  .slow
        mov  cx, 200
        call iodn
        pop  cx
        ret
.slow:
        push ax
        mov  ax, 2
        call ms_delay
        pop  ax
        pop  cx
        ret

;==========================================================================
;  MPU-401 UART at [mpu_port]  (SCP-55, PCJOY2; resident)
;  Status bit6 (DRR) clear = ready to write; bit7 (DSR) clear = data ready.
;==========================================================================
mpu_port dw 0330h

mpu_wrrdy:                            ; CF clear = ready to write
        push dx
        mov  dx, [mpu_port]
        call mpu_wrrdy_dx
        pop  dx
        ret
mpu_wrrdy_dx:                         ; DX = data port
        push ax
        push cx
        push dx
        inc  dx
        mov  cx, 20000
.w:     in   al, dx
        test al, 40h
        jz   .ok
        loop .w
        pop  dx
        pop  cx
        pop  ax
        stc
        ret
.ok:    pop  dx
        pop  cx
        pop  ax
        clc
        ret

mpu_rdrdy:                            ; CF clear = a byte is waiting
        push ax
        push cx
        push dx
        mov  dx, [mpu_port]
        inc  dx
        mov  cx, 20000
.w:     in   al, dx
        test al, 80h
        jz   .ok
        loop .w
        pop  dx
        pop  cx
        pop  ax
        stc
        ret
.ok:    pop  dx
        pop  cx
        pop  ax
        clc
        ret

midi_out:                             ; AL = MIDI byte -> data port
        push ax
        push dx
        push ax
        call mpu_wrrdy
        pop  ax
        jc   .skip                    ; not ready: drop (as the C did)
        mov  dx, [mpu_port]
        out  dx, al
.skip:
        pop  dx
        pop  ax
        ret

; ---- midi_panic: All Sound Off (CC120) on all 16 channels ---------------
midi_panic:
        push ax
        push cx
        mov  cx, 16
        mov  al, 0B0h
.p:
        push ax
        call midi_out                 ; Bn
        mov  al, 78h                  ; controller 120
        call midi_out
        xor  al, al
        call midi_out
        pop  ax
        inc  al
        loop .p
        pop  cx
        pop  ax
        ret

; ---- send_raw: SI = buffer, CX = length.  Clears stuck notes first;
;      settles ~50 ms after each SysEx terminator (F7). -------------------
send_raw:
        push ax
        push cx
        push si
        call midi_panic
        jcxz .d
.l:
        lodsb
        call midi_out
        cmp  al, 0F7h
        jne  .n
        push ax
        mov  ax, 50
        call ms_delay
        pop  ax
.n:
        loop .l
.d:     pop  si
        pop  cx
        pop  ax
        ret
