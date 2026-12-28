; RDTEST for RDMA /A. Build with -DSINGLE as RDSINGLE.COM for RDMA /S.
; Enabled REX-5572 only, IRQ5 free and masked. Standalone DOS.
bits 16
cpu 286
org 100h
%define STAT 22ch
    cld
    push cs
    pop ds
    in al,21h
    test al,20h
    jz refuse
    mov [mask],al
    call reset
    jc refuse
    mov ax,350dh
    int 21h
    mov [old],bx
    mov [old+2],es
    mov dx,isr
    mov ax,250dh
    int 21h
    mov al,[mask]
    and al,0dfh
    out 21h,al
    mov dx,STAT
    call delay
    mov word [hardware],0
    ; align to next physical 1024 boundary
    mov ax,cs
    add ax,128+63
    and ax,0ffc0h
    mov es,ax
    xor di,di
.fill:
    mov bx,di
    and bx,15
    mov al,[wave+bx]
    stosb
    cmp di,1024
    jb .fill
    cli
    mov al,5
    out 0ah,al
    out 0ch,al
%ifdef SINGLE
    mov al,49h
%else
    mov al,59h
%endif
    out 0bh,al
    mov ax,es
    mov bx,ax
    shr ax,12
    out 83h,al
    mov ax,bx
    shl ax,4
    out 2,al
    mov al,ah
    out 2,al
    mov al,0ffh
    out 3,al
    mov al,3
    out 3,al
    mov al,1
    out 0ah,al
    sti
    mov si,cmds
.send:
    lodsb
    call command
    jc finish
    cmp si,lastcmd
    jb .send
    call delay
    mov ax,40h
    mov es,ax
    mov ax,[es:6ch]
    mov [t0],ax
    mov dx,STAT
    mov bp,0
.loop:
    mov ax,[es:6ch]
    sub ax,[t0]
    mov [elapsed],ax
    cmp ax,54
    jae finish
    dec bp
    jnz .check
    inc byte [guard]
    cmp byte [guard],64
    jae finish
.check:
    hlt
%ifdef SINGLE
    cmp word [hardware],1
%else
    cmp word [hardware],32
%endif
    jb .loop
finish:
    cli
    mov al,5
    out 0ah,al
    out 0ch,al
    in al,3
    mov [pos],al
    in al,3
    mov [pos+1],al
    sti
    mov al,[mask]
    out 21h,al
    call reset
    push ds
    lds dx,[old]
    mov ax,250dh
    int 21h
    pop ds
    mov dx,label1
    call print
    mov ax,[pos]
    call wordhex
    mov ax,[hardware]
    call wordhex
    mov ax,[polled]
    call wordhex
    mov ax,[elapsed]
    call wordhex
    mov dx,crlf
    call print
    mov ax,4c00h
    int 21h
refuse:
    mov dx,err
    call print
    mov ax,4c01h
    int 21h
isr:
    push ax
    push dx
    mov dx,22eh
    in al,dx
    inc word [cs:hardware]
    mov al,20h
    out 20h,al
    pop dx
    pop ax
    iret
%ifdef SINGLE
cmds db 0d1h,40h,83h,14h,0ffh,3
%else
cmds db 0d1h,40h,83h,48h,0ffh,0,1ch
%endif
lastcmd:
wave db 128,137,145,150,152,150,145,137,128,119,111,106,104,106,111,119
mask db 0
old dd 0
hardware dw 0
polled dw 0
pos dw 0
guard db 0
elapsed dw 0
t0 dw 0
label1 db 'RDTEST hex: D1count IRQ5 unused ticks $'
crlf db 13,10,'$'
err db 'IRQ5 unmasked or DSP absent',13,10,'$'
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


