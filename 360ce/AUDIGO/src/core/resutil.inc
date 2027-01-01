;==========================================================================
;  RESIDENT HELPERS  (timing by port-80h reads: no BIOS, no DOS)
;==========================================================================
ms_delay:                             ; AX = ~milliseconds (all regs kept)
        push ax
        push bx
        push cx
        mov  bx, ax                   ; BX counts: the inner reads eat AL
        or   bx, bx
        jz   .r
.m:
        mov  cx, [msloop]             ; ~1 us a read on ISA; the LX sets its own
.l:
        in   al, 80h
        loop .l
        dec  bx
        jnz  .m
.r:     pop  cx
        pop  bx
        pop  ax
        ret

iod:                                  ; short I/O settle delay
        push cx
        mov  cx, 16
        call iodn
        pop  cx
        ret

iodn:                                 ; CX port-80h reads (AX/CX preserved)
        push ax
        push cx
        jcxz .r
.l:
        in   al, 80h
        loop .l
.r:     pop  cx
        pop  ax
        ret
