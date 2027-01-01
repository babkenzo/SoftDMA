; SDCOOP: 24 short protected stop/restart pairs plus 8 completions
; Real-mode DOS, SD360 0.5 /S, 220h IRQ5 D1. IRQ5 must initially be masked.
; Timeouts bound all DSP waits. CLI polls approximate the game.
%define SINGLE
bits 16
cpu 386
org 100h
%define STAT 22ch
    cld
    mov ax,3570h
    int 21h
    cmp dword [es:bx+2],'RDMA'
    jne refuse
    cmp word [es:bx+6],'05'
    jne refuse
    mov ax,[es:bx+9]
    mov [api],ax
    mov [api+2],es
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

    mov si,cmds
.setup:
    lodsb
    call command
    jc finish
    cmp si,lastcmd
    jb .setup
again:
    ; align to next physical 1024 boundary
    mov ax,cs
    add ax,256+63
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

    mov al,14h
    call command
    jc finish
    mov al,0ffh
    call command
    jc finish
    mov al,3
    call command
    jc finish
    ; Insert delayed starts on half of cases
    test byte [tries],1
    jz .quick
    call delay
.quick:
    mov al,0d4h
    call trycmd
    jc .timeout
    sti
    mov ax,40h
    mov es,ax
    mov ax,[es:6ch]
    mov [t0],ax
    cmp word [tries],24
    jae .full
    ; wait for several RTC services before cutting this sound
    mov bp,40
.part:
    hlt
    dec bp
    jnz .part
    cli
    mov al,0d0h
    call trycmd
    jc .timeout
    inc word [stops]
    jmp short .ok
.full:
    mov ax,[es:6ch]
    sub ax,[t0]
    cmp ax,8
    jae .timeout
    hlt
    cmp byte [signal],0
    je .full
    mov byte [signal],0
    cli
    mov al,0d0h
    call trycmd
    jc .timeout
.ok:
    sti
    inc word [tries]
    cmp word [tries],32
    jb again
    jmp short finish
.timeout:
    inc word [timeouts]
finish:
    cli
    mov al,5
    out 0ah,al
    mov al,[mask]
    out 21h,al
    call reset
    sti
    push ds
    lds dx,[old]
    mov ax,250dh
    int 21h
    pop ds
    mov dx,label1
    call print
    mov ax,[tries]
    call wordhex
    mov ax,[stops]
    call wordhex
    mov ax,[hardware]
    call wordhex
    mov ax,[timeouts]
    call wordhex
    mov dx,crlf
    call print
    mov ax,4c00h
    int 21h
api dd 0
trycmd:
    mov dx,STAT
    push ax
    call far [api]
    pop ax
    jc .bad
    out dx,al
.bad:
    ret
tries dw 0
stops dw 0
timeouts dw 0
signal db 0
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
    mov byte [cs:signal],1
    mov al,20h
    out 20h,al
    pop dx
    pop ax
    iret
cmds db 0d1h,40h,114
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
label1 db 'SDCOOP hex: done stops irq5 timeout $'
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
