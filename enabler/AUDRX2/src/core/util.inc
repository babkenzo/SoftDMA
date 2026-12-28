;==========================================================================
;  SMALL HELPERS
;==========================================================================
ticks:                                ; wait CX BIOS ticks (~55 ms each)
        push ax
        push es
.t:
        mov  ax, 40h
        mov  es, ax
        mov  ax, [es:6Ch]
.same:
        cmp  ax, [es:6Ch]
        je   .same
        loop .t
        pop  es
        pop  ax
        ret

prhexadr:                             ; AX as 3 digits if <1000h else 4, +'h'
        cmp  ax, 0FFFh
        ja   .four
        call prhex3
        jmp  .h
.four:
        call prhex4
.h:
        mov  al, 'h'
        call prchar
        ret
prhex3:
        push ax
        mov  al, ah
        and  al, 0Fh
        call prnyb
        pop  ax
        push ax
        call prhex2
        pop  ax
        ret
prhex4:
        push ax
        mov  al, ah
        call prhex2
        pop  ax
prhex2:
        push ax
        push cx
        mov  cl, 4
        shr  al, cl
        call prnyb
        pop  cx
        pop  ax
        push ax
        call prnyb
        pop  ax
        ret
prnyb:
        push ax
        and  al, 0Fh
        add  al, '0'
        cmp  al, '9'
        jbe  .p
        add  al, 7
.p:
        call prchar
        pop  ax
        ret
prdec99:                              ; AL 0-99 decimal, no leading zero
        push ax
        aam                           ; AH = tens, AL = ones
        cmp  ah, 0
        je   .ones
        push ax
        mov  al, ah
        add  al, '0'
        call prchar
        pop  ax
.ones:
        add  al, '0'
        call prchar
        pop  ax
        ret
prdec2:                               ; AL 0-99, always two digits
        push ax
        push dx
        xor  ah, ah
        mov  dl, 10
        div  dl                       ; AL = tens, AH = ones
        push ax
        add  al, '0'
        call prchar
        pop  ax
        mov  al, ah
        add  al, '0'
        call prchar
        pop  dx
        pop  ax
        ret
prchar:
        push ax
        push dx
        mov  dl, al
        mov  ah, 2
        int  21h
        pop  dx
        pop  ax
        ret
prstr:                                ; ASCIIZ at SI
        push ax
.l:
        lodsb
        or   al, al
        jz   .r
        call prchar
        jmp  .l
.r:
        pop  ax
        ret
crlf:
        push si
        mov  si, m_crlf
        call prstr
        pop  si
        ret

errout:                               ; SI = message; print + exit
        call prstr
        int  20h


prdec16:                              ; AX 0-65535 decimal, no leading zeros
        push ax
        push bx
        push cx
        push dx
        xor  cx, cx
        mov  bx, 10
.d:     xor  dx, dx
        div  bx
        push dx
        inc  cx
        or   ax, ax
        jnz  .d
.p:     pop  ax
        add  al, '0'
        call prchar
        loop .p
        pop  dx
        pop  cx
        pop  bx
        pop  ax
        ret
