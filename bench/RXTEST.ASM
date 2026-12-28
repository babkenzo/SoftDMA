; RXTEST.COM -- REX-5572 / ES1688 compatibility-mode experiment
; nasm -f bin RXTEST.ASM -o RXTEST.COM
; Standalone DOS, already enabled at 220h. NO resident sound driver.
; No 8237, PIC, timer, or interrupt vector changes. Resets the DSP.
; Deliberate experimental writes while busy. Use only on the target card.
bits 16
cpu 286
org 100h
%define STAT 22ch
%macro send 1
    mov al,%1
    call command
    jc failed
%endmacro
    cld
    push cs
    pop ds
    mov dx,titlemsg
    call print
    call reset
    jc absent
    send 0e1h
    call readbyte
    jc failed
    mov [major],al
    call readbyte
    jc failed
    mov [minor],al
    mov al,[major]
    call hex
    mov al,[minor]
    call hex
    cmp byte [major],3
    jne failed
    cmp byte [minor],1
    jne failed
    send 0e7h
    call readbyte
    jc failed
    mov bh,al
    call readbyte
    jc failed
    mov bl,al
    mov ax,bx
    call wordhex
    and bx,0fff8h
    cmp bx,6888h               ; ESS family 6888h..688Fh
    jne failed
    mov dx,head
    call print
    mov si,cases
nextcase:
    call reset
    jc failed
    lodsb
    mov [kind],al
    lodsw
    mov [goal],ax
    mov word [writes],0
    mov word [seen],0ff00h
    mov dx,STAT
    call delay
    in al,dx
    mov [idle],al
    cmp byte [kind],'I'
    jne normal
    send 0f2h
    jmp near run
normal:
    cmp byte [kind],'X'
    jne compat
    ; Positive control, extended unsigned mono, approx 11 kHz.
    push si
    mov si,config
.cfg:
    lodsb
    send al
    cmp si,config_end
    jb .cfg
    pop si
    jmp short run
compat:
    send 0d1h
    send 40h
    send 83h                    ; 8 kHz
    send 14h
    mov bx,[goal]
    dec bx
    send bl
    send bh
run:
    mov dx,STAT
    call delay                  ; let command parser finish
    in al,dx
    mov [startstat],al
    mov bp,512                  ; finite polling iterations
.poll:
    in al,dx
    or [seen],al
    and [seen+1],al
    cmp byte [kind],'X'
    je .extended
    test al,4                   ; processor IRQ pending?
    jnz .done
    cmp byte [kind],'F'
    je .feed
    cmp byte [kind],'C'
    jne .wait
    test al,80h                 ; only try C while busy
    jz .wait
    cmp word [writes],256
    jae .wait
    mov al,81h                  ; near silence, not F2h
    out dx,al
    inc word [writes]
    jmp short .wait
.extended:
    cmp word [writes],256
    jae .wait
    mov cx,256
    mov dx,22fh
    mov al,80h
.prime:
    out dx,al
    loop .prime
    mov word [writes],256
    mov dx,STAT
    in al,dx
    mov [startstat],al          ; X reports post-prime
    jmp short .wait
.feed:
    cmp word [writes],256
    jae .wait
    mov dx,22fh
    mov al,81h
    out dx,al
    inc word [writes]
    mov dx,STAT
.wait:
    call delay
    dec bp
    jnz .poll
.done:
    in al,dx
    mov [last],al
    mov dx,22eh
    in al,dx                    ; ack after recording
    call reset
    jc failed
    mov dl,[kind]
    call put
    mov ax,[goal]
    call wordhex
    mov di,idle
    mov cx,5
.fields:
    call space
    mov al,[di]
    call hex
    inc di
    loop .fields
    mov ax,[writes]
    call wordhex
    mov dx,newline
    call print
    cmp si,cases_end
    jb nextcase
    mov ax,4c00h
    int 21h

absent:
    mov dx,nodsp
    jmp short error
failed:
    call reset
    mov dx,bad
error:
    call print
    mov ax,4c01h
    int 21h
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
config: db 0c6h,0b8h,4,0a8h,12h,0b9h,0,0a1h,0b8h,0a2h,0ech
        db 0a4h,0,0a5h,0feh,0b6h,0,0b7h,51h,0b7h,0d0h
        db 0b1h,50h,0b2h,10h,0d1h,0b8h,5
config_end:
cases:
%macro trial 2
    db %1
    dw %2
%endmacro
    trial 'I',0
    trial 'N',32
    trial 'F',32
    trial 'F',128
    trial 'C',8
    trial 'C',32
    trial 'C',128
    trial 'X',256
cases_end:
major db 0
minor db 0
kind db 0
goal dw 0
idle db 0
startstat db 0
seen dw 0
last db 0
writes dw 0
titlemsg db 'RXTEST 0.2  ES1688 @220  DSP/ESS $'
head db 13,10,'T SIZE ID ST OR AN EN SENT (hex)',13,10,'$'
newline db 13,10,'$'
nodsp db 'No AA reset response',13,10,'$'
bad db ' Aborted: expected 0301 688x (x>=8) or DSP timed out.',13,10,'$'
