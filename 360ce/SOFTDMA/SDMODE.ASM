; Nonresident launcher check, returns 0 none, 1 SD360, 2 SDG2, 3 other
bits 16
org 100h
mov ax,3570h
int 21h
xor al,al
cmp bx,127h
jne normal
cmp dword [es:bx+2],'RDMA'
je conflict
jmp done
normal:
cmp bx,12fh
jne done
cmp dword [es:bx+2],'RWSY'
je conflict
cmp dword [es:bx+2],'RDMA'
jne done
cmp byte [es:bx+8],'!'
jne conflict
mov al,1
cmp word [es:bx+6],'05'
je done
inc al
cmp word [es:bx+6],'G2'
je done
conflict:
mov al,3
done:
mov ah,4ch
int 21h
