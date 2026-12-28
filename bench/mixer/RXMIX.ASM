org 100h
mov dx,224h
mov al,40h
out dx,al
inc dx
in al,dx
mov bl,al
call hex
mov al,[82h]
cmp al,'7'
je seven
cmp al,'5'
jne quit
mov ah,0a0h
jmp set
seven: mov ah,0c0h
set:
mov al,bl
and al,1fh
or al,ah
mov dx,225h
out dx,al
in al,dx
call hex
quit:
mov ax,4c00h
int 21h
hex:
push ax
shr al,4
call nib
pop ax
call nib
mov dl,' '
jmp put
nib:
and al,15
cmp al,10
jb short lo
add al,7
lo: add al,48
mov dl,al
put: mov ah,2
int 21h
ret
