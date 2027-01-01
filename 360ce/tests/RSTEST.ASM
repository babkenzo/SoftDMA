bits 16
cpu 386
org 100h
cld
mov si,seq
mov di,result
loop1:
lodsb
cmp al,0ffh
je print
mov dx,226h
out dx,al
mov dx,22ch
mov cx,300
del1:
in al,dx
loop del1
stosb
mov dx,226h
in al,dx
stosb
in al,dx
stosb
mov dx,22eh
in al,dx
test al,80h
jz loop1
mov dx,22ah
in al,dx
jmp loop1
print:
mov si,result
mov cx,24
.l:
lodsb
push ax
shr al,4
call nib
pop ax
call nib
mov dl,' '
call put
loop .l
mov ax,4c00h
int 21h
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
seq db 1,0,1,0,3,0,1,0,0ffh
result times 24 db 0
