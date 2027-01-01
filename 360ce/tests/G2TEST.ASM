; G2TEST. Synthetic signature and loop fixture, IRQ5 and real DMA1.
; Run with SDG2 /W loaded, free masked IRQ5 and the verified Ratoc.
; Allocate a separate segment inside our DOS COM memory block.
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
    cmp word [es:bx+6],'G2'
    jne refuse
    mov ax,cs
    add ax,1000h
    jc refuse
    mov dx,ax
    add dx,80h
    cmp dx,[cs:2]
    ja refuse
    mov [goStop+2],ax
    mov [goCont+2],ax
    mov [goStop2+2],ax
    mov [goCont2+2],ax
    mov es,ax
    mov di,200h
    mov si,fixture
    mov cx,fixtureend-fixture
    rep movsb
    mov [es:200h+segISR-fixture],cs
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
    push ds
    mov ds,[goStop+2]
    mov dx,200h+fixtureISR-fixture
    mov ax,250dh
    int 21h
    pop ds
    ; An IRQ8 tick installs the two breakpoints on matching sites.
    mov cx,200
.armed:
    hlt
    mov eax,dr7
    cmp eax,455h
    je .check
    loop .armed
    jmp finish
.check:
    movzx eax,word [goStop+2]
    shl eax,4
%macro checkslot 2
    mov ebx,%1
    sub ebx,eax
    cmp ebx,200h+%2-fixture
    jne finish
%endmacro
    checkslot dr0,br0
    checkslot dr1,br1
    checkslot dr2,br2
    checkslot dr3,br3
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
    ; Wait for cleanup and check all code, including the loop bytes.
    mov cx,24
.waitrelease:
    hlt
    loop .waitrelease
    mov eax,dr7
    test al,0ffh
    jnz .invalid
    mov es,[goStop+2]
    mov si,fixture
    mov di,200h
    mov [segISR],cs
    mov cx,fixtureend-fixture
    repe cmpsb
    je .pass
.invalid:
    inc word [timeouts]
.pass:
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
    mov ax,4c01h
    cmp word [tries],32
    jne .leave
    cmp word [hardware],8
    jne .leave
    cmp word [timeouts],0
    jne .leave
    dec ax
.leave:
    int 21h
goStop dw 200h+stop-fixture,0
goCont dw 200h+cont-fixture,0
goStop2 dw 200h+stop2-fixture,0
goCont2 dw 200h+cont2-fixture,0
trycmd:
    push cx
    push bp
    sub sp,6
    mov bp,sp
    add bp,6
    mov word [bp-6],STAT
    test byte [tries],2
    jnz .alt
    cmp al,0d0h
    je .s
    call far [goCont]
    jmp short .done
.s:
    call far [goStop]
    jmp short .done
.alt:
    cmp al,0d0h
    je .s2
    call far [goCont2]
    jmp short .done
.s2:
    call far [goStop2]
.done:
    mov sp,bp
    pop bp
    pop cx
    clc
    ret
; Four different waits. No handoff address or signature passed to SDG2.
fixture:
stop:
    mov dx,STAT
.s:
    in al,dx
    test al,80h
br0:
    jnz stop.s
    mov al,0d0h
    out dx,al
    retf
    times 95 db 90h
cont:
    mov dx,220h
    add dx,0ch
.c:
    mov dx,[bp-6]
    in al,dx
    mov ah,0
    test ax,80h
br1:
    jnz cont.c
    mov al,0d4h
    out dx,al
    retf
    times 162 db 90h
fixtureISR:
    db 0eah
    dw isr
segISR dw 0
    times 53 db 90h
stop2:
    mov ah,0d0h
    mov dx,220h
    add dx,0ch
    mov cx,4000h
.next:
    jcxz br2.done
    dec cx
    in al,dx
    test al,80h
br2:
    jnz stop2.next
.done:
    mov al,ah
    out dx,al
    retf
    times 335 db 90h
cont2:
    mov dx,STAT
.c:
    in al,dx
    or al,al
br3:
    js cont2.c
    mov al,0d4h
    out dx,al
    retf
fixtureend:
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
label1 db 'G2TEST hex: done stops irq5 timeout $'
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
