; Measure Wolf-style command availability with disabled interrupts, no TSR.
; Card enabled at 220h, IRQ5 masked, no DMA controller programming.
bits 16
org 100h
%define STAT 22ch
    in al,21h
    test al,20h
    jz error
    mov dx,hdr
    call print
    mov si,cases
next:
    call reset
    jc error
    mov al,0d1h
    call command
    jc error
    mov al,40h
    call command
    jc error
    mov al,114
    call command
    jc error
    lodsw
    mov [settle],ax
    lodsw
    mov [fill],ax
    mov word [n],0
    cli
    mov al,14h
    call command
    jc clean
    mov al,0ffh
    call command
    jc clean
    mov al,0fh
    call command
    jc clean
    mov cx,[settle]
    jcxz .fill
.l: in al,dx
    loop .l
.fill:
    mov bx,[fill]
    or bx,bx
    jz .check
.feed:
    mov cx,14
.hold:
    in al,dx
    test al,80h
    jz .check
    loop .hold
    mov al,81h
    out dx,al
    inc word [n]
    dec bx
    jnz .feed
.check:
    in al,dx
    mov [first],al
    xor bx,bx
    mov cx,4096
.poll:
    in al,dx
    test al,80h
    jz .ok
    inc bx
    loop .poll
.ok:
    mov [loops],bx
    mov [last],al
    call reset
    sti
    mov ax,[settle]
    call wordhex
    mov ax,[n]
    call wordhex
    mov ax,[first]
    call wordhex
    mov ax,[loops]
    call wordhex
    mov dx,nl
    call print
    cmp si,endcases
    jb next
    mov ax,4c00h
    int 21h
clean:
    call reset
    sti
error:
    mov ax,4c01h
    int 21h
cases dw 0,0, 4,0, 12,0, 24,0, 64,0, 200,0, 200,8, 200,40, 200,128
endcases:
settle dw 0
fill dw 0
n dw 0
first db 0
last db 0
loops dw 0
hdr db 'Hex IN-delay bytes status(last:first) wait(1000=timeout)',13,10,'$'
nl db 13,10,'$'
delay:
    mov cx,200
.d: in al,dx
    loop .d
    ret
reset:
    mov dx,226h
    mov al,1
    out dx,al
    mov dx,STAT
    call delay
    mov dx,226h
    xor al,al
    out dx,al
    call readbyte
    jc .bad
    cmp al,0aah
    jne .bad
    clc
    ret
.bad: stc
    ret
readbyte:
    mov dx,22eh
    mov cx,32768
.test: in al,dx
    test al,80h
    jnz .ok
    loop .test
    stc
    ret
.ok: mov dx,22ah
    in al,dx
    clc
    ret
command:
    mov ah,al
    mov dx,STAT
    mov cx,32768
.test: in al,dx
    test al,80h
    jz .ok
    loop .test
    stc
    ret
.ok: mov al,ah
    out dx,al
    clc
    ret
print:
    mov ah,9
    int 21h
    ret
wordhex:
    push ax
    call space
    pop ax
    push ax
    mov al,ah
    call hex
    pop ax
hex:
    push ax
    shr al,4
    call digit
    pop ax
digit:
    and al,15
    cmp al,10
    jb .num
    add al,7
.num:
    add al,'0'
    mov dl,al
    jmp short put
space:
    mov dl,' '
put:
    mov ah,2
    int 21h
    ret
