; RWSYNC - REX-5572 / ESS 688B, 220h D1. Real DOS, 386+.
; NASM -f bin RWSYNC.ASM -o RWSYNC.COM
; IRQ8 calls no DOS services. IRQ5 remains the game's own sound IRQ.
; /W adds two cooperating waits, /S for isolated diagnostics only.
; Current address/count updates follow the approach in IBM US5784595A.
; No software DMA request or synthesized terminal-count status bit.
bits 16
cpu 386
org 100h
jmp main
old dd 0
rega db 0
regb db 0
imr db 0
single db 0
active db 0
page db 0
base dw 0
limit dw 0
cur dw 0
cnt dw 0
stats:
ticks dd 0
total dd 0
starts dw 0
wraps dw 0
bad dw 0
flags dw 0
stall dw 0
syncs dw 0
helped dw 0
timeouts dw 0
patches dw 0
statend:
%macro cmos 1
 mov al,%1
 out 70h,al
 jmp short $+2
 in al,71h
%endmacro
%macro setrtc 2
 mov al,%1
 out 70h,al
 jmp short $+2
 mov al,%2
 out 71h,al
%endmacro
irq:
 jmp short handler
 db 'RWSYNC!'
 dw waitready
handler:
 push ax
 push dx
 push ds
 push cs
 pop ds
 cmos 0ch
 inc dword [ticks]
 cmp byte [armed],0
 je .skip
 call checkwolf
.skip:
 call pump
 mov al,20h
 out 0a0h,al
 out 20h,al
 pop ds
 pop dx
 pop ax
 iret
pump:
 mov dx,22ch
 in al,dx
 test al,80h
 jz done
 test al,40h
 jnz done
 pusha
 push es
 ; sustained busy only, let short command processing pass
 mov cx,24
.stable:
 in al,dx
 and al,0c0h
 cmp al,80h
 jne exit
 loop .stable
 ; snapshot address, count and page (no status-port reads)
 xor al,al
 out 0ch,al
 in al,2
 mov bl,al
 in al,2
 mov bh,al
 in al,3
 mov cl,al
 in al,3
 mov ch,al
 in al,83h
 cmp al,9
 ja invalid
 cmp cx,0ffffh
 je invalid
 mov di,cx
 add di,bx
 jc invalid
 test al,al
 jnz .range
 cmp bx,1000h
 jb invalid
.range:
 mov ah,al
 shr ah,4 ; page is 0..9
 mov di,ax
 shl di,12
 mov es,di
 cmp byte [active],0
 je .capture
 cmp al,[page]
 jne .capture
 cmp bx,[cur]
 jne .capture
 cmp cx,[cnt]
 je .feed
.capture:
 mov [page],al
 mov [base],bx
 mov [limit],cx
 mov byte [active],1
 inc word [starts]
.feed:
 mov si,cx
 mov di,40
 xor bp,bp
.next:
 mov cx,12
.wait:
 in al,dx
 test al,4
 jnz .pending
 and al,0c0h
 cmp al,80h
 jne .commit
 loop .wait
 mov al,[es:bx]
 out dx,al
 inc bp
 inc bx
 sub si,1
 jnc .more
 inc word [wraps]
 cmp byte [single],0
 jne .stop
 mov bx,[base]
 mov si,[limit]
.more:
 dec di
 jnz .next
 jmp short .commit
.stop:
 mov byte [active],0
 jmp short .commit
.pending:
 inc word [flags]
.commit:
 test bp,bp
 jz .nothing
 add [total],bp
 adc word [total+2],0
 mov [cur],bx
 mov [cnt],si
 ; advance channel 1 only, mask during update. IBM-style software reload.
 mov al,5
 out 0ah,al
 xor al,al
 out 0ch,al
 mov ax,bx
 out 2,al
 mov al,ah
 out 2,al
 mov ax,si
 out 3,al
 mov al,ah
 out 3,al
 cmp byte [active],0
 je exit
 mov al,1
 out 0ah,al
 jmp short exit
.nothing:
 inc word [stall]
 jmp short exit
invalid:
 inc word [bad]
exit:
 pop es
 popa
done:
 ret

; Explicit far-call interface. DX=22Ch, IF clear. Does not issue
; a PIC EOI, touch the RTC, re-enable interrupts or acknowledge IRQ5.
; Returns AH=0, AL=status. Carry signals a bounded timeout.
waitready:
 push ds
 push cx
 push dx
 push cs
 pop ds
 inc word [syncs]
 mov cx,32
.quick:
 in al,dx
 test al,80h
 jz .ready
 loop .quick
 inc word [helped]
 mov cx,8
.try:
 call pump
 in al,dx
 test al,80h
 jz .ready
 loop .try
 inc word [timeouts]
 stc
 jmp short .ret
.ready:
 clc
.ret:
 mov ah,0
 pop dx
 pop cx
 pop ds
 retf
; /W only. Locate the loaded sound code via the game's real IRQ5 vector.
; IRQ8 runs with IF clear. Both old loops and the handler must match
; before either site is changed. Only the two polling loops are replaced.
armed db 0
checkwolf:
 pusha
 push es
 xor ax,ax
 mov es,ax
 les bx,[es:34h]
 mov ax,es
 cmp ax,1000h
 jb .out
 cmp ax,9000h
 jae .out
 cmp bx,180h
 jb .out
 cmp bx,0fe00h
 ja .out
 cmp dword [es:bx],52515350h
 jne .out
 cmp dword [es:bx+4],57561e06h
 jne .out
 cmp dword [es:bx+13h],39b2168bh
 jne .out
 cmp byte [es:bx+9bh],0cfh
 jne .out
 ; Stop loop -171h, continue loop +134h from IRQ entry
 mov di,bx
 sub di,171h
 cmp dword [es:di-4],0fe568bfeh
 jne .out
 call match
 jne .out
 cmp word [es:di+9],0eed0h
 jne .out
 lea di,[bx+134h]
 cmp dword [es:di-4],0fa568bfah
 jne .out
 call match
 jne .out
 cmp word [es:di+9],0eed4h
 jne .out
 call replace
 sub di,2a5h
 call replace
 inc word [patches]
 mov byte [armed],0
.out:
 pop es
 popa
 ret
match:
 cmp dword [es:di],0a900b4ech
 jne .no
 cmp dword [es:di+4],0f5750080h
 jne .no
 cmp byte [es:di+8],0b0h
.no: ret
replace:
 mov byte [es:di],9ah
 mov word [es:di+1],waitready
 mov [es:di+3],cs
 mov word [es:di+5],9090h
 mov byte [es:di+7],90h
 ret
resident_end:
main:
 cld
 mov ax,3570h
 int 21h
 mov [old],bx
 mov [old+2],es
 mov si,81h
.parse:
 lodsb
 cmp al,' '
 je .parse
 cmp al,'/'
 jne .arg
 lodsb
 and al,0dfh
.arg:
 cmp bx,irq
 jne .fresh
 cmp dword [es:bx+2],'RWSY'
 jne .fresh
 cmp word [es:bx+6],'NC'
 jne .fresh
 cmp al,'U'
 je unload
 cmp al,13
 je .status
 mov dx,loaded
 jmp err
.status:
 ; Snapshot all counters together so a rollover cannot split the words.
 cli
 mov si,stats
.snapshot:
 mov ax,[es:si]
 mov [si],ax
 add si,2
 cmp si,statend
 jb .snapshot
 sti
 mov dx,autoMsg
 cmp byte [es:single],0
 je .mode
 mov dx,singleMsg
.mode:
 call print
 mov dx,header
 call print
 mov si,stats
.show:
 mov ax,[si]
 call wordhex
 add si,2
 cmp si,statend
 jb .show
 mov dx,nl
 jmp ok
.fresh:
 cmp byte [si-2],'/'
 jne usage
 
 cmp al,'W'
 jne .plain
 call verify
 jc wrong
 mov byte [armed],1
 jmp short .single
.plain:
 cmp al,'S'
 jne usage
.single:
 inc byte [single]
.install:
 ; Verify DSP family before taking over RTC
 call reset
 jc fail
 mov al,0e7h
 call command
 jc fail
 call readbyte
 jc fail
 cmp al,68h
 jne fail
 call readbyte
 jc fail
 cmp al,8bh
 jne fail
 call reset
 jc fail
 cli
 cmos 0bh
 mov [regb],al
 test al,0f0h
 jnz busy
 cmos 0ah
 and al,7fh
 mov [rega],al
 and al,70h
 cmp al,20h
 jne busy
 in al,0a1h
 mov [imr],al
 xor ax,ax
 mov es,ax
 mov word [es:1c0h],irq
 mov [es:1c2h],cs
 setrtc 0ah,26h
 cmos 0ch
 mov bl,[regb]
 or bl,40h
 setrtc 0bh,bl
 mov al,[imr]
 and al,0feh
 out 0a1h,al
 sti
 mov es,[2ch]
 mov ah,49h
 int 21h
 mov dx,msg
 call print
 mov dx,autoMsg
 cmp byte [single],0
 je .banner
 mov dx,singleMsg
.banner:
 call print
 mov dx,(resident_end-$$+100h+15)/16
 mov ax,3100h
 int 21h
busy:
 sti
 mov dx,rtcmsg
 jmp err
unload:
 cli
 setrtc 0bh,[es:regb]
 setrtc 0ah,[es:rega]
 cmos 0ch
 in al,0a1h
 and al,0feh
 mov ah,[es:imr]
 and ah,1
 or al,ah
 out 0a1h,al
 mov eax,[es:old]
 xor bx,bx
 mov fs,bx
 mov [fs:1c0h],eax
 sti
 mov ah,49h
 int 21h
 jc fail
 mov dx,removed
ok:
 call print
 mov ax,4c00h
 int 21h
usage:
 mov dx,help
 jmp err
fail:
 mov dx,failed
err:
 call print
 mov ax,4c01h
 int 21h
wrong:
 mov dx,wrongmsg
 jmp err
; CRC32 for the known local DOS release. Only reads the EXE.
verify:
 mov dx,exename
 mov ax,3d00h
 int 21h
 jc .error
 mov bx,ax
 mov edi,-1
.read:
 mov ah,3fh
 mov cx,1024
 mov dx,buf
 int 21h
 jc .closeerr
 test ax,ax
 jz .close
 mov cx,ax
 mov si,buf
.byte:
 lodsb
 movzx eax,al
 xor edi,eax
 mov dl,8
.bit:
 shr edi,1
 jnc .next
 xor edi,0edb88320h
.next:
 dec dl
 jnz .bit
 loop .byte
 jmp .read
.closeerr:
 mov edi,-1
.close:
 mov ah,3eh
 int 21h
 not edi
 cmp edi,0fbe11eb3h
 jne .error
 clc
 ret
.error:
 stc
 ret
wrongmsg db 'Run /W in the Wolf3D directory. Expected WOLF3D.EXE CRC32 FBE11EB3.',13,10,'$'
exename db 'WOLF3D.EXE',0
help db 'RWSYNC /W Wolf3D or /S test. /U unload, no option status. Not loaded.',13,10,'$'
header db 'Hex tLo Hi bLo Hi starts ends bad pend stall calls helped timeout fix',13,10,'$'
nl db 13,10,'$'
msg db 'RWSYNC 0.3 220 D1 RTC installed. $'
autoMsg db 'Circular /A',13,10,'$'
singleMsg db 'Single cycle',13,10,'$'
loaded db 'Already resident. RWSYNC shows status. RWSYNC /U before changing mode.',13,10,'$'
removed db 'RWSYNC removed',13,10,'$'
failed db 'RWSYNC error: check ESS 688B at 220 or DOS memory',13,10,'$'
rtcmsg db 'RTC unavailable',13,10,'$'

%define STAT 22ch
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
buf: times 1024 db 0
