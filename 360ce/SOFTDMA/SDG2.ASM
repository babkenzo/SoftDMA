; SDG2 G2 - experimental real DOS single-cycle audio, 486 + REX-5572.
; NASM -f bin SDG2.ASM -o SDG2.COM
; /W auto-detects a subset of DSP wait loops near an installed IRQ5.
; No port trapping, game writes, fixed game offsets or executable names.
; Do not combine with other sound TSRs, debuggers or DOS extenders.
; IRQ8 calls no DOS services. IRQ5 remains the game's sound IRQ.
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
mode db 2      ; /W only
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
arms dw 0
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
 db 'RDMAG2!'
 dw 0 ; no far-call service
handler:
 push ax
 push dx
 push ds
 push cs
 pop ds
 cmos 0ch
 inc dword [ticks]
 cmp byte [watch],0
 je .skip
 call discover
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
 ; An asserted reset also reads 98h at 22Ch. Do not touch the
 ; DMA flip-flop or advance stale buffers during a DSP reset.
 mov dx,226h
 in al,dx
 mov dx,22ch
 test al,1
 jz .running
 mov byte [active],0
 jmp exit
.running:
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
 movzx di,al                 ; zero-extend page before shifting to segment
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
 mov ah,12
.guard:
 xor ch,ch
.next:
 mov cl,ah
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
 jmp short .stop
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

; Called only on an actual busy loop with IF clear. No EOI.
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
 ret
; Only scan when a foreground program has taken real-mode IRQ5.
; Limit the search to a conventional RAM window and spread the work
; over multiple IRQ8 ticks. Do not call DOS or read port registers here.
watch db 1
live db 0
idle5 dd 0
vec5 dd 0
pending5 dd 0
limitseg dw 0
window dw 0
cursor dw 0
filled dw 0
offsets times 4 dw 0
branches times 4 dw 0
sites times 4 dd 0
control dd 0
masks dw 401h,405h,415h,455h
old1 dd 0
old6r dd 0
old7r dd 0
saveregs times 4 dd 0
dbstats:
hits times 4 dw 0
skips dw 0
drops dw 0
clash dw 0
scans dw 0
matched dw 0
overflow dw 0
stale dw 0
defer dw 0
returns dw 0
maxgap dw 0
dbend:
away dw 0
; Keep one successful scan while looking at an unfamiliar vector.
; All the stored offsets are checked again before touching DR7.
lastvec dd 0
lastwin dw 0
lastnum dw 0
lastsites times 4 dd 0
release:
 cmp byte [live],0
 je .ok
 mov eax,dr7
 cmp eax,[control]
 jne .lost
%assign i 0
%rep 4
 mov eax,dr%+i
 cmp eax,[sites+i*4]
 jne .lost
%assign i i+1
%endrep
 cmp word [es:4],dbint
 jne .lost
 mov ax,cs
 cmp word [es:6],ax
 jne .lost
 mov eax,[old7r]
 mov dr7,eax
 mov eax,[old6r]
 mov dr6,eax
%assign i 0
%rep 4
 mov eax,[saveregs+i*4]
 mov dr%+i,eax
%assign i i+1
%endrep
 mov eax,[old1]
 mov [es:4],eax
 mov byte [live],0
 inc word [drops]
.ok:
 clc
 ret
.lost:
 stc
 ret

discover:
 pushad
 push es
 cld
 xor ax,ax
 mov es,ax
 mov edx,[es:34h]
 cmp byte [live],0
 je .seek
 cmp edx,[vec5]
 jne .away
 cmp word [away],0
 je .out
 inc word [returns]
 mov word [away],0
 jmp .out
.away:
 ; A transient IRQ5 owner may disappear before the next RTC service.
 ; Keep CPU breakpoints available should the original game resume.
 ; dbint still refuses service unless the live IRQ5 vector matches.
 inc word [defer]
 inc word [away]
 mov ax,[away]
 cmp ax,[maxgap]
 jbe .limit
 mov [maxgap],ax
.limit:
 cmp ax,8
 jb .out
 mov word [away],0
 call release
 jc .conflict
.seek:
 cmp edx,[idle5]
 jne .valid
 mov dword [pending5],0
 jmp .out
.valid:
 cmp edx,[vec5]
 je .continue
 cmp edx,[lastvec]
 jne .uncached
 cmp word [lastnum],0
 je .uncached
 mov [vec5],edx
 mov ax,[lastwin]
 mov [window],ax
 mov ax,[lastnum]
 mov [filled],ax
 mov [matched],ax
 mov word [cursor],2020h
%assign k 0
%rep 4
 mov eax,[lastsites+k*4]
 mov [offsets+k*4],eax
%assign k k+1
%endrep
 jmp .continue
.uncached:
 ; Two observations before starting a search. This preserves the
 ; cached sites across brief IRQ5 vector changes during gameplay.
 cmp edx,[pending5]
 je .new
 mov [pending5],edx
 jmp .out
.new:
 movzx eax,word [es:36h]
 movzx ebx,word [es:34h]
 shr ebx,4
 add eax,ebx
 cmp eax,600h
 jb .out
 movzx ebx,word [limitseg]
 cmp eax,ebx
 jae .out
 sub ax,100h
 cmp ax,600h
 jae .minok
 mov ax,600h
.minok:
 sub bx,204h
 cmp ax,bx
 jbe .maxok
 mov ax,bx
.maxok:
 mov [window],ax
 mov [vec5],edx
.reset:
 mov word [cursor],32
 mov word [filled],0
 inc word [scans]
.continue:
 mov dword [pending5],0
 mov es,[window]
 mov di,[cursor]
 cmp di,2020h
 jae .complete
 ; Scan up to 256 bytes and examine at most eight possible INs per tick.
 mov cx,2020h
 sub cx,di
 cmp cx,256
 jbe .budget
 mov cx,256
.budget:
 mov bp,8
.next:
 mov al,0ech
 repne scasb
 jne .advance
 lea si,[di-1]
 call candidate
 jc .miss
 cmp word [filled],4
 jae .over
 push bx
 mov bx,[filled]
 shl bx,1
 mov [offsets+bx],si
 pop word [branches+bx]
 inc word [filled]
.miss:
 dec bp
 jz .advance
 or cx,cx
 jnz .next
.advance:
 mov [cursor],di
 cmp di,2020h
 jb .out
 mov ax,[filled]
 mov [matched],ax
.complete:
 cmp word [filled],0
 je .out
 ; Re-evaluate the same offsets after a brief removal. Rebuild on
 ; changed instructions rather than trusting stale branch addresses.
 xor di,di
.check:
 mov si,[offsets+di]
 call candidate
 jc .changed
 cmp bx,[branches+di]
 jne .changed
 movzx eax,word [window]
 shl eax,4
 movzx ebx,bx
 add eax,ebx
 mov bx,di
 add bx,bx
 mov [sites+bx],eax
 add di,2
 mov ax,di
 shr ax,1
 cmp ax,[filled]
 jb .check
 cmp edx,[lastvec]
 je .cached
 mov [lastvec],edx
 mov ax,[window]
 mov [lastwin],ax
 mov ax,[filled]
 mov [lastnum],ax
%assign k 0
%rep 4
 mov eax,[offsets+k*4]
 mov [lastsites+k*4],eax
%assign k k+1
%endrep
.cached:
 movzx eax,word [masks+di-2]
 mov [control],eax
 xor ax,ax
 mov es,ax
 mov eax,dr7
 test eax,20ffh
 jnz .conflict
 mov [old7r],eax
%assign i 0
%rep 4
 mov eax,dr%+i
 mov [saveregs+i*4],eax
 cmp word [filled],i+1
 jae .configured%+i
 mov [sites+i*4],eax
.configured%+i:
%assign i i+1
%endrep
 mov eax,dr6
 mov [old6r],eax
 and eax,0ffff1ff0h
 mov dr6,eax
 mov eax,[es:4]
 mov [old1],eax
 mov word [es:4],dbint
 mov [es:6],cs
%assign i 0
%rep 4
 mov eax,[sites+i*4]
 mov dr%+i,eax
%assign i i+1
%endrep
 mov byte [live],1
 inc word [arms]
 mov eax,[control]
 mov dr7,eax
 jmp short .out
.over:
 inc word [overflow]
 mov word [matched],5
 mov word [cursor],2020h
 mov word [filled],0
 jmp short .out
.changed:
 mov dword [lastvec],0
 mov word [lastnum],0
 inc word [stale]
 jmp .reset
.conflict:
 inc word [clash]
 mov byte [watch],0
.out:
 pop es
 popad
 ret

; While debugging, do not access the DSP until the live port, flags,
; active vector, actual linear instruction address and loop all agree.
dbint:
 pushf
 cmp byte [cs:live],1
 jne .pass
 popf
 sub sp,6
 push bp
 mov bp,sp
 push eax
 mov eax,dr6
 test ax,0e000h
 jnz .chain
 test al,0fh
 jz .chain
 push ebx
 push si
 push di
 push ds
 push es
 push cs
 pop ds
 movzx ebx,word [bp+10]
 shl ebx,4
 movzx eax,word [bp+8]
 add eax,ebx
 xor di,di
.search:
 cmp di,[filled]
 jae .other
 movzx ebx,di
 cmp eax,[sites+ebx*4]
 je .found
 inc di
 jmp .search
.found:
 mov eax,dr6
 bt ax,di
 jnc .other
 and al,0f0h
 mov dr6,eax
 add di,di
 inc word [hits+di]
 cmp dx,22ch
 jne .skip
 test word [bp+12],200h
 jnz .resume
 test byte [bp-4],80h        ; high bit of saved AL, any supported form
 jz .resume
 xor ax,ax
 mov es,ax
 mov eax,[es:34h]
 cmp eax,[vec5]
 jne .skip
 mov es,[window]
 mov si,[offsets+di]
 call candidate
 jc .skip
 cmp bx,[branches+di]
 jne .skip
 call waitready
 jmp short .resume
.skip:
 inc word [skips]
.resume:
 pop es
 pop ds
 pop di
 pop si
 pop ebx
; Expand the real-mode 6-byte IP/CS/FLAGS frame in place. Use IRETD
; to set RF for exactly one instruction. Keep the original flags and IF.
 movzx eax,word [bp+8]
 mov [bp+2],eax
 movzx eax,word [bp+10]
 mov [bp+6],eax
 mov ax,[bp+12]
 bts eax,16
 mov [bp+10],eax
 pop eax
 pop bp
 iretd
.other:
 pop es
 pop ds
 pop di
 pop si
 pop ebx
.chain:
 pop eax
 pop bp
 add sp,6
 jmp far [cs:old1]
.pass:
 popf
 jmp far [cs:old1]

; DS is the TSR. ES:SI points to a possible IN AL,DX. The caller
; reserves 32 bytes before and 16 after it. Preserve CX, DX and DI.
; CF clear returns the branch offset in BX. Never probe an I/O port
; during discovery. These are x86 instruction forms, not game signatures.
candidate:
 cmp byte [es:si],0ech
 jne .no
 lea bx,[si+3]
 mov ax,[es:si+1]
 cmp ax,80a8h                ; TEST AL,80h
 je .nz
 cmp ax,8024h                ; AND AL,80h
 je .nz
 cmp ax,0c084h               ; TEST AL,AL
 je .sign
 cmp ax,0c00ah               ; OR AL,AL
 je .sign
 cmp ax,0c008h
 je .sign
 cmp ax,00b4h                ; MOV AH,0
 jne .word
 add bx,2
.word:
 cmp word [es:bx-2],80a9h   ; TEST AX,0080h
 jne .no
 cmp byte [es:bx],0
 jne .no
 inc bx
.nz:
 cmp byte [es:bx],75h        ; JNZ busy
 jne .no
 jmp short .target
.sign:
 cmp byte [es:bx],78h        ; JS busy
 jne .no
.target:
 movsx ax,byte [es:bx+1]
 add ax,bx
 add ax,2
 sub ax,si
 jz .command
 cmp ax,-2
 jne .long
 cmp byte [es:si-2],8bh
 jne .no
 mov al,[es:si-1]
 and al,0f8h
 cmp al,0d0h                ; MOV DX,r16
 jne .no
 jmp short .command
.long:
 cmp ax,-3
 jne .no
 cmp word [es:si-3],568bh   ; MOV DX,[BP+disp8]
 je .command
 cmp word [es:si-3],06e3h   ; JCXZ past 6 bytes, DEC CX, IN, TEST, JNZ
 jne .imm
 cmp byte [es:si-1],49h
 jne .no
 lea ax,[si+3]
 cmp ax,bx
 jne .no
 jmp short .command
.imm:
 cmp byte [es:si-3],0bah    ; MOV DX,022Ch
 jne .no
 cmp word [es:si-2],22ch
 jne .no
 jmp short .command
.command:
 ; Safe subset: immediate halt/continue or a shared byte writer.
 ; Do not service the length and rate parameters of a command packet.
 cmp byte [es:bx+2],0b0h
 jne .shared
 mov al,[es:bx+3]
 cmp al,0d0h
 je .out
 cmp al,0d4h
 jne .no
.out:
 cmp byte [es:bx+4],0eeh
 jne .no
 jmp short .port
.shared:
 cmp word [es:bx+2],468ah   ; MOV AL,[BP+disp8] then OUT
 jne .reg
 cmp byte [es:bx+5],0eeh
 jne .no
 ; A stack argument can be the second byte of a DSP parameter.
 ; Accept only the first writer near its port setup.
 cmp byte [es:si-3],0eeh
 je .no
 jmp short .port
.reg:
 cmp word [es:bx+2],0c48ah  ; MOV AL,AH then OUT
 je .out
 cmp word [es:bx+2],0e088h  ; same move with the other direction encoding
 je .out
 cmp word [es:bx+2],0ee58h  ; POP AX then OUT
 jne .no
.port:
 ; A port constant or common DSP address calculation must also
 ; occur nearby. The live DX check is authoritative.
 push di
 mov di,si
.prev:
 dec di
 mov al,[es:di]
 cmp al,0bah
 jne .add
 cmp word [es:di+1],22ch
 jne .reject
 jmp short .yes
.add:
 cmp al,05h
 jne .dx
 cmp word [es:di+1],20ch    ; ADD AX,20Ch (base select + 20Ch)
 je .yes
 cmp word [es:di+1],0ch
 je .yes
.dx:
 cmp word [es:di],0c283h
 jne .imm16
 cmp byte [es:di+2],0ch     ; ADD DX,0Ch
 je .yes
.imm16:
 cmp word [es:di],0c281h
 jne .more
 cmp word [es:di+2],20ch
 je .yes
 cmp word [es:di+2],0ch
 je .yes
.more:
 mov ax,si
 sub ax,di
 cmp ax,24
 jb .prev
.reject:
 pop di
.no:
 stc
 ret
.yes:
 pop di
 clc
 ret

resident_end:
main:
 cld
 smsw ax
 test al,1
 jnz dbgerr
 mov ax,3570h
 int 21h
 mov [old],bx
 mov [old+2],es
 ; Check current vector before touching the DSP or any RTC settings.
 cmp bx,0127h                       ; RDMA 0.2
 jne .new
 cmp dword [es:bx+2],'RDMA'
 jne .freshvec
 cmp word [es:bx+6],'72'
 jne .freshvec
 mov dx,legacy02
 jmp err
.new:
 cmp bx,irq
 jne .freshvec
 cmp dword [es:bx+2],'RWSY'          ; RWSYNC 0.3
 jne .ours
 cmp word [es:bx+6],'NC'
 jne .freshvec
 mov dx,legacy03
 jmp err
.ours:
 cmp dword [es:bx+2],'RDMA'
 jne .freshvec
 cmp word [es:bx+6],'04'
 jne .current
 mov dx,legacy04
 jmp err
.current:
 cmp word [es:bx+6],'G2'
 je .self
 mov dx,another
 jmp err
.self:
 cmp byte [es:bx+8],'!'
 jne .freshvec
 call parse
 cmp al,'U'
 je unload
 test al,al
 jz .status
 mov dx,loaded
 jmp err
.freshvec:
 call parse
 jmp .fresh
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
 mov si,dbstats
.dbs:
 mov ax,[es:si]
 mov [si],ax
 add si,2
 cmp si,dbend
 jb .dbs
 sti
 mov al,[es:mode]
 call showmode
 mov dx,header
 call print
 mov si,stats
.show:
 mov ax,[si]
 call wordhex
 add si,2
 cmp si,statend
 jb .show
 mov dx,more
 call print
 mov si,dbstats
.ex:
 mov ax,[si]
 call wordhex
 add si,2
 cmp si,dbend
 jb .ex
 mov dx,nl
 jmp ok
.fresh:
 cmp al,'W'
 jne usage
 mov eax,dr7
 test eax,20ffh
 jnz dbgerr
 ; Reject an active RTC before resetting a DSP used by another TSR.
 ; Check again under CLI at install.
 pushf
 cli
 cmos 0bh
 popf
 test al,0f0h
 jnz rtcerr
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
 mov ax,[es:413h]
 cmp ax,640
 ja busy
 cmp ax,256
 jb busy
 shl ax,6
 mov [limitseg],ax
 mov eax,[es:34h]
 mov [idle5],eax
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
 mov al,[mode]
 call showmode
 mov dx,hint
 call print
.keep:
 ; DOS keeps inherited handle references across AH=31h. The IRQ
 ; handler never uses DOS. Close our COM process's inherited JFT
 ; handles (including redirected output) after the last message.
 ; No parent handle table or system file table is edited.
 mov bx,19
.close:
 cmp byte [bx+18h],0ffh
 je .skipclosed
 mov ah,3eh
 int 21h
.skipclosed:
 dec bx
 jns .close
 mov dx,(resident_end-$$+100h+15)/16
 mov ax,3100h
 int 21h
busy:
 sti
rtcerr:
 mov dx,rtcmsg
 jmp err
dbgerr:
 mov dx,blocked
 jmp err
unload:
 cli
 ; DS = resident, ES = IVT, IF clear. Fail closed on changed ownership.
 push ds
 push es
 push es
 pop ds
 xor ax,ax
 mov es,ax
 call release
 pop es
 pop ds
 jnc .clear
 sti
 mov dx,reboot
 jmp err
.clear:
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
 jc memfail
 mov dx,removed
ok:
 call print
 mov ax,4c00h
 int 21h
memfail:
 mov dx,memerr
 jmp err
usage:
 mov dx,help
 jmp err
fail:
 mov dx,failed
err:
 call print
 mov ax,4c01h
 int 21h
; Exactly one switch or status. Reject /AUTO, /A /W, etc.
parse:
 mov si,81h
 xor ah,ah
.skip:
 lodsb
 cmp al,' '
 je .skip
 cmp al,9
 je .skip
 cmp al,13
 je .ok
 test ah,ah
 jnz .bad
 cmp al,'/'
 jne .bad
 lodsb
 and al,0dfh
 cmp al,'A'
 jb .bad
 cmp al,'Z'
 ja .bad
 mov ah,al
 jmp .skip
.ok:
 mov al,ah
 ret
.bad:
 mov al,0ffh
 ret
showmode:
 mov dx,genericMsg
 jmp print
help db 'SDG2 G2 /W real mode single cycle. SDG2 for status, /U to unload.',13,10,'$'
header db 'Hex tLo Hi bLo Hi starts ends bad pend stall busy help timeout arms',13,10,'$'
more db 13,10,'Hex hit0 hit1 hit2 hit3 skip drop clash scans found over stale away back max',13,10,'$'
nl db 13,10,'$'
msg db 'SDG2 G2 installed. $'
genericMsg db 'Generic /W wait detection',13,10,'$'
hint db 'Run one real-mode game, then SDG2 /U. No debuggers or extenders.',13,10,'$'
loaded db 'SDG2 G2 already resident. Use SDG2 /U after the game.',13,10,'$'
another db 'Another SoftDMA resident. Use its own /U first.',13,10,'$'
blocked db 'Requires real DOS and free debug registers.',13,10,'$'
reboot db 'Debug ownership changed. SDG2 still resident. Reboot.',13,10,'$'
legacy04 db 'RDMA 0.4 resident. Use the original 0.4 /U first.',13,10,'$'
legacy02 db 'RDMA 0.2 resident. Unload with the original 0.2 /U first.',13,10,'$'
legacy03 db 'RWSYNC 0.3 resident. Unload with RWSYNC /U first.',13,10,'$'
removed db 'SDG2 G2 removed',13,10,'$'
failed db 'SDG2 error. Check ESS 688B at 220h.',13,10,'$'
memerr db 'IRQ8 restored but DOS memory release failed. Reboot.',13,10,'$'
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
