; ES1688 mixer 40h vs F2h IRQ5 delivery. Enabled at 220/330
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

 mov si,rows
next:
 lodsb
 mov bl,al
 mov dx,224h
 mov al,40h
 out dx,al
 inc dx
 mov al,bl
 out dx,al
 in al,dx
 call hex
 call trial
 cmp bl,80h
 jb .no
 call midi
 call trial
.no:
 mov dx,crlf
 call print
 cmp si,endrows
 jb next
 mov al,[mask]
 out 21h,al
 call reset
 push ds
 lds dx,[old]
 mov ax,250dh
 int 21h
 pop ds
 mov ax,4c00h
 int 21h
trial:
 call reset
 mov word [hardware],0
 mov al,0f2h
 call command
 mov cx,2000
.wait: in al,dx
 loop .wait
 mov dx,22eh
 in al,dx
 mov ax,[hardware]
 call wordhex
 ret
midi:
 mov dx,331h
 mov al,0ffh
 out dx,al
 mov cx,4000
.wait:
 in al,dx
 test al,80h
 jz .got
 loop .wait
 mov ax,0ffffh
 jmp wordhex
.got:
 dec dx
 in al,dx
 xor ah,ah
 jmp wordhex
rows db 3,09bh,03h,0bbh,3,0dbh,3,0fbh,3,01bh,03h
endrows:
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
