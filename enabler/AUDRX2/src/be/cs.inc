;==========================================================================
;  CS MODE  (transient init; the resident half is core/csres.inc)
;==========================================================================
cs_mode:
        cmp  byte [o_force], 0
        je   .f4
        mov  si, m_csnoforce
        call prstr
        mov  byte [o_force], 0
.f4:
        ; ---- CS present? (also true when auto-detected; cheap to redo) ---
        call chk_cs
        jnc  .csok
        mov  si, m_nocs
        jmp  errout
.csok:
        mov  si, m_cs
        call prstr
        mov  al, [n_sock]
        call prdec99
        call crlf

        ; ---- already resident?  Hand the new options to that copy -------
        call find_resident
        jnc  cs_handoff
        cmp  byte [res_badver], 0
        je   .nover
        mov  si, m_vermsg
        jmp  errout
.nover:
        cmp  byte [o_off], 0
        je   .fresh
        mov  si, m_offnone
        jmp  errout
.fresh:

        ; ---- RegisterClient (inline: the handle comes back in DX) --------
        mov  [p_regsel], cs           ; callback's DS
        mov  ah, 0AFh
        mov  al, CS_REGISTER
        push cs
        pop  es
        mov  bx, p_reg
        mov  cx, P_REG_LEN
        xor  dx, dx
        mov  di, cs                   ; ClientEntry = DI:SI
        mov  si, cs_callback
        int  1Ah
        jnc  .regok
        mov  [r_code], ax
        mov  si, m_regfail
        call prstr
        mov  ax, [r_code]
        call prhex4
        call crlf
        mov  ax, 4C03h
        int  21h
.regok:
        mov  [handle], dx

        ; ---- give CS a moment to deliver REGISTRATION_COMPLETE -----------
        xor  ax, ax
        mov  es, ax
        mov  bx, [es:46Ch]            ; BIOS tick count (low word)
.wait:
        int  28h                      ; DOS idle - let TSR stacks breathe
        call drain_queue
        cmp  byte [cfged], 0
        jne  .wend                    ; configured via a queued event - done
        cmp  byte [regdone], 0
        jne  .wend
        xor  ax, ax
        mov  es, ax
        mov  ax, [es:46Ch]
        sub  ax, bx
        cmp  ax, 36                   ; ~2 s
        jb   .wait
.wend:
        push cs
        pop  es
        mov  si, m_reg
        call prstr
        mov  si, m_regyes
        cmp  byte [regdone], 0
        jne  .rp
        mov  si, m_regno
.rp:
        call prstr

        ; ---- actively probe the sockets: SystemSoft CS does NOT generate
        ;      artificial CARD_INSERTION events, so waiting for the
        ;      callback only works for a future physical insert -----------
        cmp  byte [cfged], 0
        jne  cs_report
        xor  dx, dx                   ; DX = socket number
.scan:
        cmp  byte [cfged], 0
        jne  cs_report
        mov  al, [o_sock]             ; /S pins the probe to one socket
        cmp  al, 0FFh
        je   .sgo
        cmp  al, dl
        jne  .snext
.sgo:
        mov  [arg_sock], dx
        push dx
        mov  si, m_probe
        call prstr
        mov  al, dl
        call prdec99
        call crlf
        call cs_configure
        cmp  byte [r_stage], ST_OPT
        jne  .rs
        mov  byte [sawopt], 1
.rs:    call cs_repsock               ; per-socket verdict while we scan
        pop  dx
.snext:
        inc  dx
        cmp  dl, [n_sock]
        jb   .scan

; ---- CS report + TSR -----------------------------------------------------
cs_report:
        cmp  byte [cfged], 0
        je   .nocard
        mov  ax, [arg_sock]
        mov  [rep_sock], al
        mov  al, [r_irq]
        mov  [rep_irq], al
        mov  byte [wcount], 0         ; no window line in CS mode
        call do_report
        call do_extras                ; post, /T, /PLAY
        jmp  cs_tsr
.nocard:
        mov  si, m_nocard
        call prstr
        cmp  byte [hndoff], 0
        jne  cs_tsr
        cmp  byte [sawopt], 0         ; our card, options it can't take:
        je   .stay                    ; a resident copy would refuse it on
        mov  al, CS_DEREG             ; every insert too - leave instead
        xor  bx, bx
        xor  cx, cx
        mov  dx, [handle]
        call cs_call
        mov  ax, 4C02h
        int  21h
.stay:
        mov  si, m_resident
        call prstr
cs_tsr:
        cmp  byte [hndoff], 0
        jne  .exit                    ; handoff run: the OLD copy stays
        mov  byte [live], 1           ; callback now acts on events itself
        call res_keep                 ; family TSR extras (XG /DIN)
        mov  dx, (RESEND - $$ + 100h + 15) >> 4   ; paragraphs incl. PSP
        mov  ax, 3100h
        int  21h
.exit:
        mov  ax, 4C00h
        int  21h

; ---- cs_handoff: drive the resident copy with the new options -----------
cs_handoff:
        cld
        cmp  byte [o_off], 0          ; a card is held and options change:
        jne  .go                      ; judge them against its identity here
        mov  es, [res_seg]            ; first, so a bad option cannot
        cmp  byte [es:cfged], 0       ; release a working card
        je   .go
        push ds
        push cs
        pop  es
        mov  si, arg_sock
        mov  di, arg_sock
        mov  ds, [res_seg]
        mov  cx, R_LEN
        rep  movsb
        pop  ds
        call identify
        jnc  .go
        mov  al, [r_err]
        or   al, al
        jz   .go
        jmp  opt_fatal
.go:    mov  es, [res_seg]            ; options in (same binary = offsets)
        mov  si, o_sock
        mov  di, o_sock
        mov  cx, O_LEN
        rep  movsb
        mov  ax, [res_off]
        mov  [fptr], ax
        mov  ax, [res_seg]
        mov  [fptr+2], ax
        call far [fptr]               ; resident releases + reconfigures
        push ds                       ; results back: resident -> our vars
        push cs
        pop  es
        mov  si, arg_sock
        mov  di, arg_sock
        mov  ds, [res_seg]
        mov  cx, R_LEN
        rep  movsb
        mov  al, [cfged]
        mov  [es:cfged], al
        pop  ds
        mov  byte [hndoff], 1
        cmp  byte [o_off], 0
        jne  .offmsg
        mov  si, m_via
        call prstr
        jmp  cs_report
.offmsg:
        mov  si, m_offok
        call prstr
        mov  ax, 4C00h
        int  21h

; ---- find_resident: MCB walk for a process block carrying our sig -------
;      CF clear + res_seg/res_off set when found (same version AND same
;      /CARD= filter); res_badver notes a version-mismatched copy, or a
;      parent enabler's resident (reboot to replace). ---------------------
find_resident:
        mov  ah, 52h
        int  21h                      ; ES:BX -> DOS List of Lists
        mov  ax, [es:bx-2]            ; first MCB segment
        mov  cx, 300                  ; chain-walk guard
.w:
        mov  es, ax
        mov  dl, [es:0]               ; 'M' = more, 'Z' = last
        cmp  dl, 'M'
        je   .chk
        cmp  dl, 'Z'
        jne  .no                      ; broken chain - stop
.chk:
        mov  si, [es:1]               ; owner PSP
        mov  di, ax
        inc  di                       ; block data = MCB + 1
        cmp  si, di                   ; a program block owns itself
        jne  .next
        mov  bx, cs
        cmp  di, bx                   ; skip our own image
        je   .next
        push es
        mov  es, di
        cmp  word [es:103h], 'AU'
        jne  .leg
        cmp  word [es:105h], 'GO'
        jne  .leg
        cmp  word [es:107h], AGVER    ; exact version match required
        jne  .bv
        mov  bl, [es:10Bh]            ; same /CARD= filter
        cmp  bl, [o_card]
        jne  .pn
        cmp  byte [es:cur_mode], MODE_CS ; (a PCIC /DIN TSR carries the
        jne  .pn                      ;  signature too, with no CS client)
        mov  ax, [es:109h]
        pop  es
        mov  [res_seg], di
        mov  [res_off], ax
        push cs
        pop  es
        clc
        ret
.leg:
        mov  si, legsigs              ; a parent enabler's resident?
.lg:    mov  bx, [si]
        or   bx, bx
        jz   .pn
        cmp  [es:103h], bx
        jne  .lgn
        mov  bx, [si+2]
        cmp  [es:105h], bx
        je   .bv
.lgn:   add  si, 4
        jmp  .lg
.bv:
        mov  byte [res_badver], 1     ; note it, keep walking
.pn:
        pop  es
.next:
        cmp  dl, 'Z'
        je   .no
        mov  si, [es:3]               ; block size in paragraphs
        add  ax, si
        inc  ax                       ; next MCB
        dec  cx
        jz   .no
        jmp  .w
.no:
        push cs
        pop  es
        stc
        ret

; parents' resident signatures (their CS clients cannot share the stack
; with ours for the same card): ES1688GO, CARDGO, CS1688GO, SCP55GO,
; VEW21XGO, EXPGXGO, PCC10XGO, MC8KGO, IBMAUDGO
legsigs: dw 'ES','GO', 'CD','GO', 'CS','68', 'S5','GO', 'VW','GO'
         dw 'GX','GO', 'XG','GO', 'M8','GO', 'IA','GO', 0

; ---- cs_repsock: one-line verdict for the socket just probed ------------
cs_repsock:
        mov  al, [r_stage]
        cmp  al, ST_OK
        je   .r                       ; success: main summary reports it
        cmp  al, ST_CHIP
        je   .r                       ; chip verdict: main summary
        cmp  al, ST_NOCARD
        jne  .n6
        mov  si, m_s_tup              ; empty socket / unreadable CIS
        call prstr
        mov  ax, [r_code]
        call prhex4
        jmp  .nl
.n6:
        cmp  al, ST_WRONG
        jne  .n3
        mov  si, m_s_wrong
        call prstr
        mov  si, m_ind
        call prstr
        call pr_ident
        jmp  .nl
.n3:
        cmp  al, ST_OPT
        jne  .n2
        mov  si, m_s_opt
        call prstr
        mov  si, [k_name]
        call prstr
        mov  al, ':'
        call prchar
        call crlf
        mov  al, [r_err]
        call pr_err
        ret
.n2:
        cmp  al, ST_IO
        jne  .n4
        mov  si, m_s_io
        call prstr
        mov  ax, [r_code]
        call prhex4
        jmp  .nl
.n4:
        mov  si, m_s_cfg
        call prstr
        mov  ax, [r_code]
        call prhex4
.nl:
        call crlf
.r:
        ret

; ---- drain_queue: act on events queued during the registration window ---
drain_queue:
        push es
        cli
        mov  cl, [qcnt]
        mov  byte [qcnt], 0
        push cs                       ; snapshot the queue with events masked
        pop  es                       ; so a mid-drain callback can't clobber
        push cx                       ; entries we are still reading
        mov  si, queue
        mov  di, qcopy
        mov  cx, 8
        rep  movsw
        pop  cx
        sti
        pop  es
        xor  ch, ch
        jcxz .r
        mov  si, qcopy
.e:
        lodsw                         ; AL = event, AH = socket
        cmp  al, EV_INSERT
        jne  .skip
        cmp  byte [cfged], 0
        jne  .skip
        push cx
        push si
        mov  al, ah
        xor  ah, ah
        mov  [arg_sock], ax
        call cs_configure
        pop  si
        pop  cx
.skip:
        loop .e
.r:
        ret
