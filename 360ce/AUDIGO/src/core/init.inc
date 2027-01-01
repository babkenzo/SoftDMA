;==========================================================================
;  INIT  (transient: discarded when /CS mode goes TSR)
;==========================================================================
init:
        cld
        mov  si, m_banner
        call prstr

        mov  si, 81h
        call parse_args

        ; ---- global sanity ----------------------------------------------
        cmp  byte [o_force], 0        ; /FORCE needs /S and /CARD= in every
        je   .fok                     ; mode: without a readable CIS only the
        cmp  byte [o_sock], 0FFh      ; user can say which card it is
        je   .fbad
        cmp  byte [o_card], 0
        jne  .fok
.fbad:  mov  si, m_fneeds
        jmp  errout
.fok:
        ; ---- SCP-55: one Canvas action per run, file > SysEx > reset.
        ;      Settled here: the reset is sent by the resident bring-up.
        cmp  byte [en_mt32], 0        ; /MT32 defaults the filename
        je   .nmt
        cmp  word [o_fname], 0
        jne  .nmt
        mov  word [o_fname], n_mt32fn
        mov  byte [mt32tag], 1
.nmt:   cmp  word [o_fname], 0
        jne  .nrst
        cmp  word [syx_len], 0
        je   .pick
.nrst:  mov  byte [o_reset], 0
.pick:
        ; ---- pick the host backend.  The palmtop first: its ROM's Socket
        ;      Services would pass the OmniBook check. -------------------
        mov  al, [o_mode]
        or   al, al
        jnz  .known
        call chk_lx
        jnc  .a_lx
        call chk_cs
        jnc  .a_cs
        call chk_ss
        jnc  .a_ob
        call chk_pcic
        jnc  .a_pc
        mov  si, m_nomode
        jmp  errout
.a_lx:  mov  al, MODE_LX
        jmp  .dset
.a_cs:  mov  al, MODE_CS
        jmp  .dset
.a_ob:  mov  al, MODE_OB
        jmp  .dset
.a_pc:  mov  al, MODE_PCIC
.dset:  mov  [o_mode], al
.known: mov  [cur_mode], al
        ; ---- PCC10XG: the RTC must run before the socket is powered (not
        ;      on the palmtop: the XG family is refused there, untouched) --
        cmp  byte [o_card], FAM_XG
        jne  .dispatch
        cmp  al, MODE_LX
        je   .dispatch
        call rtc_on
.dispatch:
        mov  al, [cur_mode]
        cmp  al, MODE_CS
        jne  .d2
        mov  si, m_hostcs
        call prstr
        jmp  cs_mode
.d2:
        cmp  al, MODE_OB
        jne  .d3
        mov  si, m_hostob
        call prstr
        mov  ah, FD_OB                ; /CARD= names an 8-bit card: say so
        call early_nosup              ; before touching the host
        jmp  ob_mode
.d3:
        cmp  al, MODE_LX
        jne  .d4
        mov  si, m_hostlx
        call prstr
        mov  ah, FD_LX
        call early_nosup
        jmp  lx_mode
.d4:
        mov  si, m_hostpc
        call prstr
        jmp  pc_mode

; ---- early_nosup: /CARD= names a family this backend cannot drive (AH =
;      the backend's FD_ flag): its name and why, and exit. ---------------
early_nosup:
        mov  al, [o_card]
        or   al, al
        jz   .r
        call fam_ptr
        test [si+FD_FLAGS], ah
        jnz  .r
        mov  [famptr], si
        mov  ax, [si+FD_NAME]
        mov  [k_name], ax
        call pr_nosup
        int  20h
.r:     ret

; ---- chk_lx: an HP 100LX/200LX palmtop?  CF clear = yes.  Int 15h
;      AX=4DD4h is HP's model check; a BIOS without it leaves BX/CX as
;      they were, so they start at zero. ---------------------------------
chk_lx:
        push bx
        push cx
        xor  bx, bx
        xor  cx, cx
        mov  ax, 4DD4h
        int  15h
        cmp  bx, 4850h                ; 'HP'
        jne  .no
        cmp  cx, 0102h                ; the 100LX/200LX family
        jne  .no
        pop  cx
        pop  bx
        clc
        ret
.no:    pop  cx
        pop  bx
        stc
        ret

; ---- chk_cs: Card Services present?  CF clear = yes ([n_sock] filled) ---
chk_cs:
        mov  word [ibuf], 50h
        mov  word [ibuf+2], 0         ; scrub the signature slot first
        mov  al, CS_INFO
        mov  bx, ibuf
        mov  cx, 50h
        xor  dx, dx
        xor  si, si
        xor  di, di
        call cs_call
        jc   .no
        cmp  word [ibuf+2], 5343h     ; "CS"
        je   .yes
        cmp  word [ibuf+2], 4353h     ; "SC"
        je   .yes
.no:
        stc
        ret
.yes:
        mov  ax, [ibuf+4]
        cmp  ax, 8
        jbe  .ns
        mov  ax, 8
.ns:    mov  [n_sock], al
        clc
        ret

; ---- chk_ss: Socket Services 'SS' signature?  CF clear = yes ------------
chk_ss:
        push cx
        xor  cx, cx                   ; a stopped-clock BIOS must not fake it
        mov  ax, 8000h
        call ob_ssvc
        jc   .no
        cmp  cx, 5353h
        jne  .no
        pop  cx
        clc
        ret
.no:
        pop  cx
        stc
        ret

; ---- chk_pcic: any 82365-class controller at 3E0/3E2/3E4/3E6? -----------
chk_pcic:
        push cx
        mov  cx, 4
        mov  word [pc_idx], PCIC_BASE
        mov  byte [pc_off], 0
.c:
        call pc_present
        jnc  .yes
        add  word [pc_idx], 2
        loop .c
        pop  cx
        stc
        ret
.yes:
        pop  cx
        clc
        ret

;==========================================================================
;  SHARED PROBE VERDICTS  (PCIC + OB)
;==========================================================================
; ---- card_accept: after cis_read.  CF clear = a card we will configure
;      on this backend (famptr/k_* set).  CF set: rejected; [r_err],
;      [nosup], [sawdead], [sawunk] say why. ------------------------------
card_accept:
        cmp  byte [cisdead], 0
        je   .live
        cmp  byte [o_force], 0
        jne  .force
        mov  byte [sawdead], 1
        stc
        ret
.live:
        call identify
        jnc  .hit
        cmp  byte [k_nosup], 0
        jne  .ns
        cmp  byte [r_err], 0
        jne  .no
        mov  ax, [manfid]
        or   ax, [manfid+2]
        or   ax, [verslen]
        jz   .f
        mov  byte [sawunk], 1
.f:     cmp  byte [o_force], 0
        je   .no
.force: call force_ident
        jnc  .ok
        cmp  byte [k_nosup], 0
        je   .no
.ns:    mov  byte [nosup], 1
.no:    stc
        ret
.hit:
.ok:    clc
        ret

; ---- rej_why: after a rejected probe.  Bad options for a card of ours are
;      fatal (named); a card this backend cannot drive gets its verdict and
;      the scan goes on. -------------------------------------------------
rej_why:
        mov  al, [r_err]
        or   al, al
        jz   .n1
        jmp  opt_fatal
.n1:    cmp  byte [nosup], 0
        je   .r
        mov  byte [told], 1
        call pr_sockhd
        call pr_nosup
.r:     ret

pr_sockhd:                            ; "Socket n: "
        mov  si, m_socket
        call prstr
        mov  al, [sock]
        call prdec99
        mov  si, m_colon
        call prstr
        ret

pr_nosup:                             ; "<name>" + why it can't run here
        push bx
        mov  si, [k_name]
        call prstr
        call crlf
        mov  si, [famptr]
        mov  bx, FD_WHY               ; the OmniBook's reason, or the
        cmp  byte [cur_mode], MODE_LX ; palmtop's
        jne  .w
        mov  bx, FD_WHYLX
.w:     mov  si, [si+bx]
        call prstr
        pop  bx
        ret

; ---- pr_sockwhy: the verdict for a /S socket that was rejected ----------
pr_sockwhy:
        cmp  byte [told], 0
        jne  .r
        call pr_sockhd
        cmp  byte [sawdead], 0
        je   .n1
        mov  si, m_deadcis
        call prstr
        ret
.n1:    cmp  byte [sawunk], 0
        je   .n2
        mov  si, m_unrec
        call prstr
        call pr_seen
        ret
.n2:    mov  si, m_nocards
        call prstr
.r:     ret

; ---- pr_nofind: end of a scan with nothing configured ---------------------
pr_nofind:
        cmp  byte [told], 0
        jne  .r
        cmp  byte [sawdead], 0
        je   .n1
        mov  si, m_deadscan
        call prstr
        ret
.n1:    call pr_nohead                ; "No supported card" / "No /CARD=X card"
        cmp  byte [sawunk], 0
        je   .n2
        mov  si, m_found
        call prstr
        call pr_seen
        ret
.n2:    mov  si, m_anysock
        call prstr
.r:     ret

pr_nohead:
        mov  al, [o_card]
        or   al, al
        jnz  .f
        mov  si, m_nosupp
        call prstr
        ret
.f:     mov  si, m_nocardf
        call prstr
        call fam_ptr
        mov  si, [si+FD_TAG]
        call prstr
        mov  si, m_cardw
        call prstr
        ret

; ---- pr_seen: "   MANFID xxxx/xxxx "vers"" + (no filter) the /F hint ------
pr_seen:
        mov  si, m_ind
        call prstr
        call pr_ident
        call crlf
        cmp  byte [o_card], 0         ; with a /CARD= filter the card seen
        jne  .r                       ; may well be supported: no /F hint
        mov  si, m_addman
        call prstr
.r:     ret

; ---- pr_ident: 'MANFID xxxx/xxxx "vers"' (or just the VERS_1 strings) ---
pr_ident:
        mov  ax, [manfid]
        or   ax, [manfid+2]
        jz   .nm
        mov  si, m_manf2
        call prstr
        mov  ax, [manfid]
        call prhex4
        mov  al, '/'
        call prchar
        mov  ax, [manfid+2]
        call prhex4
        mov  al, ' '
        call prchar
.nm:    mov  al, '"'
        call prchar
        call pr_vers
        mov  al, '"'
        call prchar
        ret

; ---- opt_fatal: AL = E_*.  "<card>:" then the reason, and exit -----------
opt_fatal:
        push ax
        mov  si, [k_name]
        call prstr
        mov  al, ':'
        call prchar
        call crlf
        pop  ax
        call pr_err
        int  20h

pr_err:                               ; AL = E_* -> "   <reason>"
        xor  ah, ah
        mov  bx, ax
        shl  bx, 1
        mov  si, m_ind
        call prstr
        mov  si, [errtab+bx]
        call prstr
        ret

; ---- plan_call: AX = try -> the family's plan ------------------------------
plan_call:
        mov  si, [famptr]
        jmp  [si+FD_PLAN]

; ---- plan_mf: mapflags = every planned range's function bits -------------
plan_mf:
        push bx
        xor  bx, bx
        xor  al, al
.l:     cmp  bl, [pl_n]
        jae  .d
        or   al, [pl_mbit+bx]
        inc  bx
        jmp  .l
.d:     mov  [mapflags], al
        pop  bx
        ret

; ---- plan_wins: the PCIC window list for the summary ----------------------
plan_wins:
        push bx
        xor  bx, bx
        mov  [wcount], bl
.l:     cmp  bl, [pl_n]
        jae  .d
        mov  [wnum+bx], bl
        push bx
        shl  bx, 1
        mov  ax, [pl_base+bx]
        mov  [wbase+bx], ax
        mov  ax, [pl_size+bx]
        mov  [wsize+bx], ax
        pop  bx
        inc  bx
        mov  [wcount], bl
        jmp  .l
.d:     pop  bx
        ret

; ---- cor_check: ES:BX = COR just written with [r_corrb].  Wait 5 ms, read
;      it back, judge the index bits only (level bit and SRESET may pin). -
cor_check:
        mov  ax, 5
        call ms_delay
        mov  ah, [r_corrb]
        mov  al, [es:bx]
        mov  [r_corrb], al
cor_judge:                            ; AL = readback, AH = written
        and  al, 3Fh
        and  ah, 3Fh
        mov  byte [r_corvf], 1
        cmp  al, ah
        je   .r
        mov  byte [r_corvf], 2
.r:     ret

; ---- finish: PCIC/OB summary, family extras, exit -------------------------
finish:
        call do_report
        cmp  byte [reclaim], 0
        je   .nr
        mov  si, m_reclaim
        cmp  byte [reclaim], 1
        je   .rc
        mov  si, m_reclaim2
.rc:    call prstr
.nr:    call do_extras                ; post, /T, /PLAY
        int  20h

do_report:
        mov  si, [famptr]
        call [si+FD_REPORT]
        ret

do_post:
        mov  si, [famptr]
        mov  ax, [si+FD_POST]
        or   ax, ax
        jz   .r
        call ax
.r:     ret

; ---- res_keep: CS install - family pieces that live in the resident
;      image beside the CS client (XG /DIN's INT 2Fh service) -----------
res_keep:
        cmp  byte [o_din], 0
        je   .r
        call din_install
.r:     ret
