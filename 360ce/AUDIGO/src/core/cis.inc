;==========================================================================
;  SHARED CIS PLUMBING  (transient: PCIC + OB probe paths; LX parses)
;==========================================================================
; ---- cis_settle: gate the CIS read on the DATA, not on delays or READY.
;      Attribute memory lags socket power by a HOST-specific time (PC110
;      ~30ms, ThinkPad 235 ~110ms measured), and the READY bit can assert
;      well BEFORE the CIS reads true (235: ~55ms) - a too-early read
;      returns an all-FF wall for ANY card, so a healthy card is reported
;      as unknown (or absent) and the enabler refuses to configure it.
;      See pcmcia-cis-ff-bug.md.  Until now this enabler was
;      safe only by ~200ms of accumulated fixed delay, with nothing
;      verifying it on a slower host or card.
; Two-clause gate: un-settled reads are all-FF on some hosts (235 cold
; power) but UNSTABLE NON-FF GARBAGE on others (PC110 after a power
; cycle) - so require byte0 != FF AND dense bytes 0-3 identical across
; two reads 20ms apart, capped at ~5s.  Silent and free on a settled
; socket (exits on the first pass); prints one line only when the socket
; actually made us wait, which is worth knowing about that host.
cis_settle:
        push ax
        push bx
        push cx
        push dx
        push si
        push di
        push es
        mov  word [settlen], 0
        mov  es, [o_wseg]
        mov  cx, SETTLEP
        call .snap                    ; DX:BX = dense bytes 0-3
        mov  ax, dx
        mov  di, bx                   ; previous snapshot in AX:DI
.w:
        push ax
        mov  ax, 20
        call ms_delay
        pop  ax
        push ax
        push di
        call .snap
        pop  di
        pop  ax
        cmp  bl, 0FFh                 ; clause 1: byte0 != FF
        je   .miss
        cmp  ax, dx                   ; clause 2: stable vs previous
        jne  .miss
        cmp  di, bx
        je   .ok
.miss:
        inc  word [settlen]
        mov  ax, dx                   ; roll the snapshot forward
        mov  di, bx
        loop .w
.ok:
        cmp  word [settlen], 0
        je   .quiet
        call .report
.quiet:
        pop  es
        pop  di
        pop  si
        pop  dx
        pop  cx
        pop  bx
        pop  ax
        ret
.snap:                                ; dense 0..3 (even host offsets)
        mov  bl, [es:0]
        mov  bh, [es:2]
        mov  dl, [es:4]
        mov  dh, [es:6]
        ret
.report:
        mov  ax, [settlen]
        cmp  ax, SETTLEP
        jb   .slow
        mov  si, m_nosettle           ; never settled: the read is suspect
        call prstr
        ret
.slow:
        mov  si, m_settle
        call prstr
        cmp  ax, 100
        jb   .n
        mov  si, m_settlot            ; >=2s: past prdec99's range
        call prstr
        ret
.n:
        call prdec99
        mov  si, m_settle2
        call prstr
        ret

; cis_even: copy CISLEN even host bytes from [o_wseg]:0 into cisbuf.
; (Attribute memory only implements even card addresses; the odd host
;  bytes float.)
cis_even:
        push ax
        push cx
        push si
        push di
        push ds
        push es
        push cs
        pop  es
        mov  di, cisbuf
        mov  cx, CISLEN
        mov  ax, [o_wseg]
        mov  ds, ax
        xor  si, si
        cld
.c:
        lodsb
        stosb
        inc  si
        loop .c
        pop  es
        pop  ds
        pop  di
        pop  si
        pop  cx
        pop  ax
        ret

; ---- cis_read: the whole CIS phase once attribute memory is mapped at
;      [o_wseg]: settle gate, pull, dead-EEPROM check, parse. -------------
cis_read:
        call cis_settle               ; data-gate: READY is not enough
        call cis_even                 ; pull the even bytes
cis_digest:                           ; (LX: cisbuf filled through CardBIOS)
        mov  byte [cisdead], 0
        call cis_deadchk
        jnc  .p
        mov  byte [cisdead], 1
        xor  ax, ax                   ; nothing to identify by
        mov  [manfid], ax
        mov  [manfid+2], ax
        mov  [verslen], ax
        mov  [cfgbase], ax
        ret
.p:     call cis_parse                ; CF ignored: family default COR base
        ret

; cis_deadchk: is cisbuf a stuck-fill wall?  The dead-EEPROM signature is
; the first 16 tuple bytes all reading one value (the VEW family's failure
; reads 07h everywhere; a blank part reads 00h).  An all-FF wall is NOT
; taken as dead: that is a read too soon after socket power (see the
; settle gate), so it is left to the parse to find nothing.
; CF set = dead; [cisfill] = the value.
cis_deadchk:
        push ax
        push bx
        push cx
        mov  al, [cisbuf]
        mov  [cisfill], al
        cmp  al, 0FFh
        je   .alive
        mov  bx, 1
        mov  cx, 15
.l:
        cmp  [cisbuf+bx], al
        jne  .alive
        inc  bx
        loop .l
        pop  cx
        pop  bx
        pop  ax
        stc
        ret
.alive:
        pop  cx
        pop  bx
        pop  ax
        clc
        ret

; cis_parse: walk the dense CIS in cisbuf.  Fills [manfid], [cfgbase]
; (0 = no CISTPL_CONFIG: the family default applies), versbuf/[verslen].
; Follows one CISTPL_LONGLINK_A inside the image (CF-JSC101: its CONFIG
; and CFTABLE live at attribute 94h).  CF set = no CISTPL_CONFIG found.
cis_parse:
        push ax
        push bx
        push cx
        push dx
        push si
        push di
        xor  bx, bx
        mov  byte [gotcfg], 0
        mov  word [verslen], 0
        mov  word [manfid], 0
        mov  word [manfid+2], 0
        mov  word [cfgbase], 0
        mov  byte [matched], 0
        mov  word [linkto], 0
        mov  byte [linked], 0
        mov  cx, 256                  ; tuple cap: a corrupt chain can't hang us
.loop:
        dec  cx
        jz   .end
        mov  al, [cisbuf+bx]
        cmp  al, 0FFh
        je   .end
        or   al, al
        jnz  .real
        inc  bx                       ; null tuple
        jmp  .chk
.real:
        mov  ah, [cisbuf+bx+1]        ; link
        cmp  ah, 0FFh
        je   .end
        cmp  al, 15h                  ; CISTPL_VERS_1
        jne  .n15
        call .vers
.n15:
        cmp  al, 11h                  ; CISTPL_LONGLINK_A: the chain goes on
        jne  .n11                     ; at an attribute address; the dense
        cmp  byte [linked], 0         ; index is address / 2 (followed once)
        jne  .n11
        mov  dl, [cisbuf+bx+2]
        mov  dh, [cisbuf+bx+3]
        shr  dx, 1
        mov  [linkto], dx
.n11:
        cmp  al, 20h                  ; CISTPL_MANFID
        jne  .n20
        mov  dl, [cisbuf+bx+2]
        mov  dh, [cisbuf+bx+3]
        mov  [manfid], dx
        mov  dl, [cisbuf+bx+4]
        mov  dh, [cisbuf+bx+5]
        mov  [manfid+2], dx
.n20:
        cmp  al, 1Ah                  ; CISTPL_CONFIG
        jne  .n1a
        push ax
        mov  al, [cisbuf+bx+2]        ; TPCC_SZ: bits1:0 = RADR size - 1
        and  al, 03h
        mov  dl, [cisbuf+bx+4]        ; RADR low
        xor  dh, dh
        or   al, al
        jz   .rd1
        mov  dh, [cisbuf+bx+5]        ; RADR high
.rd1:
        mov  [cfgbase], dx
        mov  byte [gotcfg], 1
        pop  ax
.n1a:
        xor  dx, dx
        mov  dl, ah
        add  bx, dx
        add  bx, 2
.chk:
        cmp  bx, CISLEN-2
        jb   .loop
.end:
        mov  bx, [linkto]             ; one LONGLINK_A, followed once, only
        or   bx, bx                   ; inside the image we already hold
        jz   .fin
        mov  word [linkto], 0
        mov  byte [linked], 1
        cmp  bx, CISLEN-2
        jb   .loop
.fin:
        cmp  byte [gotcfg], 0
        je   .bad
        pop  di
        pop  si
        pop  dx
        pop  cx
        pop  bx
        pop  ax
        clc
        ret
.bad:
        pop  di
        pop  si
        pop  dx
        pop  cx
        pop  bx
        pop  ax
        stc
        ret
; local: copy the VERS_1 strings (skip major/minor) into versbuf
.vers:
        push ax
        push cx
        push si
        push di
        mov  cl, ah                   ; body length
        xor  ch, ch
        cmp  cx, 2
        jbe  .vdone
        sub  cx, 2
        cmp  cx, VBMAX
        jbe  .vlen
        mov  cx, VBMAX
.vlen:
        mov  [verslen], cx
        lea  si, [cisbuf+bx+4]        ; body+2 = first string
        mov  di, versbuf
        push es
        push cs
        pop  es
        cld
        rep  movsb
        pop  es
.vdone:
        pop  di
        pop  si
        pop  cx
        pop  ax
        ret

; pr_vers: print the captured VERS_1 strings (max 4), one space between
; fields, runs of padding collapsed.  out: CX = characters printed.
pr_vers:
        push ax
        push bx
        push dx
        xor  bx, bx                   ; index
        xor  cx, cx                   ; printed
        xor  dx, dx                   ; DL = space pending, DH = fields
.l:     cmp  bx, [verslen]
        jae  .done
        mov  al, [versbuf+bx]
        inc  bx
        cmp  al, 0FFh
        je   .done
        or   al, al
        jnz  .ch
        inc  dh                       ; end of a field
        cmp  dh, 4
        jae  .done
        mov  dl, 1
        jmp  .l
.ch:    cmp  al, ' '
        jne  .pr
        mov  dl, 1
        jmp  .l
.pr:    or   dl, dl
        jz   .p2
        xor  dl, dl
        jcxz .p2                      ; no leading space
        push ax
        mov  al, ' '
        call prchar
        pop  ax
        inc  cx
.p2:    call prchar
        inc  cx
        jmp  .l
.done:  jcxz .none
        pop  dx
        pop  bx
        pop  ax
        ret
.none:  mov  si, m_novers
        call prstr
        mov  cx, 10
        pop  dx
        pop  bx
        pop  ax
        ret
