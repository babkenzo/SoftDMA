; SDVERIFY: same foreground loop over 36 BIOS ticks, idle vs active.
; Run with /A only on the enabled Ratoc. Default 8k. 1 for 11k, 2 for 22k, 3 for 16k. 4 is reserved for a separate high speed probe.
bits 16
cpu 386
org 100h
%define STAT 22ch
    cld
    push cs
    pop ds
    mov ax,3570h
    int 21h
    cmp bx,12fh
    jne refuse
    cmp dword [es:bx+2],'RDMA'
    jne refuse
    cmp byte [es:10ah],0
    jne refuse
    mov [tsr],es
    cmp byte [82h],'1'
    jne .two
    mov byte [cmds+2],0a5h
.two:
    cmp byte [82h],'2'
    jne .go
    mov byte [cmds+2],0d3h
.go:
    cmp byte [82h],'3'
    jne .reg
    mov byte [cmds+2],0c2h
.reg:
    cmp byte [82h],'4'
    jne .end
    mov byte [cmds+2],0e0h
.end:
    in al,21h
    test al,20h
    jz refuse
    mov [mask],al
    ; Snapshot the driver's byte count before starting the transfer.
    ; No data should flow after a clean reset until the 1Ch command.

    call reset
    jc refuse
    call measure
    mov [idle],edx
    mov es,[tsr]
    mov ax,[es:119h]
    mov [prior],ax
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
    call measure
    mov [busy],edx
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
    mov si,idle
    mov cx,11
.pr:
    lodsw
    call wordhex
    loop .pr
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
    push es
    mov es,[cs:tsr]
    mov ax,[es:119h]
    sub ax,[cs:prior]
    add [cs:prior],ax
    sub ax,256
    jz .ok
    inc word [cs:errors]
    add [cs:drift],ax
.ok:
    pop es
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
wave db 128,130,132,134,134,134,132,130,128,126,124,122,122,122,124,126
mask db 0
old dd 0
hardware dw 0
polled dw 0
pos dw 0
guard db 0
elapsed dw 0
t0 dw 0
label1 db 'SD idleL H runL H irq bytesL H rtc t err drift $'
tsr dw 0
idle dd 0
busy dd 0
irqcnt dw 0
nbytes dd 0
rtcdiff dw 0
period dw 0
errors dw 0
drift dw 0
prior dw 0
measure:
    push es
    push fs
    mov fs,[tsr]
    mov ax,40h
    mov es,ax
    mov ax,[es:6ch]
    mov edx,12000000
.align:
    cmp ax,[es:6ch]
    jne .start
    dec edx
    jnz .align
    jmp .out
.start:
    mov bx,[es:6ch]
    mov ax,[hardware]
    mov [irqcnt],ax
    mov eax,[fs:119h]
    mov [nbytes],eax
    mov ax,[fs:115h]
    mov [rtcdiff],ax
    xor edx,edx
    align 16
.work:
    inc edx
    mov ax,[es:6ch]
    sub ax,bx
    cmp ax,36
    jae .time
    cmp edx,24000000
    jb .work
.time:
    mov [period],ax
    mov ax,[hardware]
    sub ax,[irqcnt]
    mov [irqcnt],ax
    mov eax,[fs:119h]
    sub eax,[nbytes]
    mov [nbytes],eax
    mov ax,[fs:115h]
    sub ax,[rtcdiff]
    mov [rtcdiff],ax
.out:
    pop fs
    pop es
    ret
crlf db 13,10,'$'
err db 'Need RDMA /A, masked IRQ5 and enabled DSP',13,10,'$'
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


