bits 16
cpu 386
org 100h
; RDMA 0.4 idle. No NMI/revector/RTC writes. A pending IRQ8 is
; visible in slave PIC IRR. Standard 8259 OCW3 read selection.
mov ax,3570h
int 21h
cmp bx,12fh
jne bad
cmp dword [es:bx+2],'RDMA'
jne bad
cmp word [es:bx+6],'04'
jne bad
mov ax,[es:115h]
mov ecx,500000
.sync:
cmp ax,[es:115h]
jne start
dec ecx
jnz .sync
bad:
mov dx,failure
mov ah,9
int 21h
mov ax,4c01h
int 21h
start:
cli
mov bx,[es:115h]
mov al,0ah
out 0a0h,al
in al,0a0h
mov [irr0],al
; Wait about 3 ms by watching refresh-toggle bit; bound on systems without it.
in al,61h
mov ah,al
mov cx,200
mov dx,4500
.w:
in al,61h
xor al,ah
test al,10h
jz .no
xor ah,10h
dec cx
jz .ready
.no:
dec dx
jnz .w
.ready:
in al,0a0h
mov [irr1],al
mov dx,[es:115h]
sub dx,bx
mov [during],dx
sti
nop
mov dx,[es:115h]
sub dx,bx
mov [after],dx
mov [left],cx
mov dx,title
mov ah,9
int 21h
mov si,irr0
mov cx,5
.l: lodsw
call wordhex
loop .l
mov dx,crlf
mov ah,9
int 21h
mov ax,4c00h
int 21h
failure db 'Requires RDMA 0.4 with active ticks.',13,10,'$'
title db 'IRQ8 slave IRR before/CLI, ticks CLI/STI, refresh left (hex) $'
irr0 dw 0
irr1 dw 0
during dw 0
after dw 0
left dw 0
crlf db 13,10,'$'
wordhex:
push ax
mov al,ah
call bytehex
pop ax
call bytehex
mov dl,' '
jmp put
bytehex:
push ax
shr al,4
call nib
pop ax
nib:
and al,15
cmp al,10
jb .d
add al,7
.d:
add al,48
mov dl,al
put:mov ah,2
int 21h
ret
