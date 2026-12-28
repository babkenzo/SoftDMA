;==========================================================================
;  OB MODE - HP OmniBook 300/425/430 Socket Services direct.
;  Quirks probed on the 425 (doc/RECON-425.md): Vcc/Vpp power-table
;  indices are 1-BASED; SetWindow DH bit0 is INVERTED from RBIL (memory
;  windows want it clear = 0Eh, I/O windows set = 05h); socket status
;  RDY/WP bits float - a socket is "in use by the OS" iff an enabled
;  COMMON-memory window maps it.  4 I/O windows (4-7, 16 bytes max, pow2
;  size, bases <= 3FFh), politely allocated: optional ranges degrade when
;  they run out.  The SS refuses IRQ steering OFF on the I/O interface, so
;  an IRQ is always steered (the family's choice when none was asked).
;  Only sockets 1-2 are probed: 3/4 hold the machine's permanently
;  attached storage cards, and its C: drive is nothing to gamble with.
;
;  The adapter steers both byte lanes of a 16-bit bus: an 8-bit card only
;  answers even host addresses.  Families without FD_OB (EXP, XG, JOY -
;  8-bit cards with odd registers) are refused here by name.
;==========================================================================
FW_NOCARD  equ 0
FW_DRIVE   equ 1
FW_UNKNOWN equ 2

ob_mode:
        mov  word [o_wseg], OB_ATTRSEG ; CIS/COR window fixed here (probed)
        cmp  byte [o_off], 0
        je   .noff
        mov  si, m_obnooff
        jmp  errout
.noff:
        ; ---- Socket Services present? ------------------------------------
        call chk_ss
        jnc  .ssok
        mov  si, m_noss
        jmp  errout
.ssok:
        ; ---- find + bring up a card --------------------------------------
        mov  al, [o_sock]             ; user slots ONLY: sockets 3/4 hold
        cmp  al, 0FFh                 ; the permanently attached storage
        je   .scan                    ; cards - never probe or claim them
        cmp  al, 1
        jb   .badsock
        cmp  al, 2
        ja   .badsock
        mov  [sock], al
        call ob_try
        jc   .failx
        jmp  ob_got
.badsock:
        mov  si, m_obbadsock
        jmp  errout
.failx: call rej_why
        cmp  byte [failwhy], FW_DRIVE
        jne  .fw
        mov  si, m_socket
        call prstr
        mov  al, [sock]
        call prdec99
        mov  si, m_indrive
        call prstr
        int  20h
.fw:    call pr_sockwhy
        int  20h
.scan:
        mov  byte [sock], 1
.next:
        call ob_try
        jnc  ob_got
        call rej_why
        cmp  byte [failwhy], FW_DRIVE
        jne  .nd
        mov  byte [told], 1
        mov  si, m_socket
        call prstr
        mov  al, [sock]
        call prdec99
        mov  si, m_indrive
        call prstr
.nd:    inc  byte [sock]
        cmp  byte [sock], 2
        jbe  .next
        call pr_nofind
        int  20h

; ---------- card accepted: window 0 still mapped on attr space -----------
ob_got:
        xor  ax, ax
        call plan_call
        mov  al, E_NOTHING
        jc   .nsafe
        cmp  byte [pl_n], 0
        je   .nsafe
        call plan_check
        jnc  .safe
.nsafe:
        push ax
        call ob_restw0
        pop  ax
        jmp  opt_fatal
.safe:
        mov  bx, [cfgbase]
        cmp  bx, 3FF0h
        jbe  .cw
        call ob_corwin                ; COR above the window: re-point it
.cw:
        mov  es, [o_wseg]
        mov  al, [pl_obcor]
        mov  [es:bx], al              ; write the COR
        mov  [r_corrb], al
        mov  cx, 1
        call ticks
        mov  al, [es:bx]
        mov  [r_corrb], al
        mov  ah, [pl_obcor]
        call cor_judge
        mov  al, [pl_ccsr]
        cmp  al, 0FFh
        je   .noccsr
        mov  [es:bx+2], al
.noccsr:
        mov  si, [pl_cor2]
        or   si, si
        jz   .nocor2
        mov  al, [pl_pccor]
        mov  [es:bx+si], al
        mov  cx, 1
        call ticks
        mov  al, [es:bx+si]
        mov  [r_cor2rb], al
.nocor2:
        push cs
        pop  es
        call ob_restw0

        ; ---- socket to I/O interface + IRQ steering ----------------------
        mov  al, [k_irq]
        cmp  al, 0FFh
        jne  .irq
        mov  al, [pl_obirq]
.irq:   mov  [ob_irq], al
        mov  bh, 0C0h
        mov  bl, [sock]
        mov  cx, 0111h                ; Vcc idx 1 (5V), Vpp 1/1 - 1-BASED
        xor  dx, dx
        mov  si, 0002h                ; I/O interface
        mov  di, 8000h                ; IRQ steering on, level
        xor  ah, ah
        or   di, ax
        mov  ax, 8E00h
        call ob_ssvc
        jc   ob_esserr

        ; ---- I/O windows (politely) + chip ------------------------------
        call ob_map_all               ; degrades/exits internally
        mov  si, [famptr]
        call [si+FD_BRING]
        jnc  .chipok
        mov  byte [r_stage], ST_CHIP
.chipok:
        mov  al, [k_irq]
        mov  [rep_irq], al
        mov  al, [sock]
        mov  [rep_sock], al
        jmp  finish

; ---- ob_try: probe socket [sock].  CF=0 accepted (window 0 left mapped,
;      identity set).  CF=1 rejected, [failwhy] = reason. -----------------
ob_try:
        mov  byte [failwhy], FW_NOCARD
        mov  byte [r_err], 0
        mov  byte [nosup], 0
        mov  bl, [sock]
        call ob_getstat
        test al, 80h                  ; card detect
        jz   .no
        mov  byte [sawcard], 1
        mov  byte [drvmap], 0         ; the ROM maps an unrecognised card in
        call ob_chkdrive              ; a user slot as a memory-card drive:
        jnc  .safe                    ; note it, and let the CIS decide
        mov  byte [drvmap], 1
        jmp  .safe
.no:
        stc
        ret
.safe:
        mov  ax, 8E00h                ; power 5V, memory IF for CIS phase
        mov  bh, 0C0h                 ; (a re-run finds our card in I/O mode:
        mov  bl, [sock]               ;  its CIS reads only in memory mode)
        mov  cx, 0111h
        xor  dx, dx
        mov  si, 0001h
        xor  di, di
        call ob_ssvc
        jc   .no
        cmp  byte [drvmap], 0         ; the ROM has this socket up as a drive:
        jne  .rdyok                   ; no reset, only read the CIS
        mov  cx, 4                    ; ~220ms settle
        call ticks
        mov  ax, 9000h                ; ResetCard
        xor  bh, bh
        mov  bl, [sock]
        call ob_ssvc
        jc   .no
        mov  bp, 40
.rdy:
        mov  cx, 1
        call ticks
        mov  bl, [sock]
        call ob_getstat
        test al, 40h                  ; READY
        jnz  .rdyok
        dec  bp
        jnz  .rdy
        jmp  .no
.rdyok:
        mov  ax, 8800h                ; save window 0 state
        xor  bx, bx
        call ob_ssvc
        jc   .no
        mov  [w0_bl], bl
        mov  [w0_cx], cx
        mov  [w0_dx], dx
        mov  [w0_si], si
        mov  [w0_di], di
        mov  byte [w0held], 1         ; window 0 is ours until ob_restw0
        call ob_attrwin               ; map window 0 on attr space @ D0000
        jc   .no
        call cis_read                 ; settle, pull, dead check, parse
        call ob_vcis                  ; /V: what the CIS said
        call card_accept
        jnc  .ours
        mov  byte [failwhy], FW_UNKNOWN
.rej:   cmp  byte [nosup], 0          ; ours, but not for this host: that
        jne  .rj2                     ; verdict, not the drive one
        cmp  byte [drvmap], 0         ; not ours and mapped as a drive: the
        je   .rj2                     ; system's, hands off
        mov  byte [failwhy], FW_DRIVE
.rj2:   call ob_restw0
        stc
        ret
.ours:  cmp  byte [drvmap], 0         ; ours: the ROM's drive mapping on
        je   .ok                      ; this user slot goes off first.  The
        mov  byte [reclaim], 1        ; 425's SS refuses to switch a memory
        call ob_dropdrive             ; window off (BAD_TYPE); then it stays
        jnc  .ok                      ; mapped over the card's common memory,
        mov  byte [reclaim], 2        ; which the audio does not use
.ok:
        clc
        ret

; ---- ob_attrwin: window 0 -> socket's attribute page DI (4 KB units) ----
ob_attrwin:
        xor  di, di
ob_attrpg:
        mov  ax, 8900h
        xor  bh, bh
        mov  bl, [sock]
        mov  cx, 0004h
        mov  dh, OB_WIN_ATTR
        mov  dl, OB_SPEED
        mov  si, 00D0h
        call ob_ssvc
        ret

; ---- ob_corwin: window 0 at the COR's own 4 KB page (page in DI, same
;      units as SI).  UNVERIFIED: no OmniBook has run a card with a COR
;      this high.  out: BX = the COR's offset within the window.
ob_corwin:
        push ax
        push cx
        push dx
        push si
        push di
        mov  di, [cfgbase]
        mov  cl, 12
        shr  di, cl                   ; card page (4 KB units)...
        and  di, 0FFFCh               ; ...aligned to the 16 KB window: the SS
        call ob_attrpg                ; refuses an unaligned one (BAD_OFFSET,
        jc   ob_esserr                ; AH=07, seen at FFF0h on the 425)
        pop  di
        pop  si
        pop  dx
        pop  cx
        pop  ax
        mov  bx, [cfgbase]
        and  bx, 3FFFh                ; the COR's offset in the window
        ret

; ---- ob_chkdrive: CF=1 if an enabled common-mem window maps [sock] ------
ob_chkdrive:
        mov  byte [gw_n], 1
.w:
        mov  ax, 8800h
        mov  bh, [gw_n]
        call ob_ssvc
        jc   .nx
        cmp  bl, [sock]
        jne  .nx
        test dh, 04h                  ; enabled
        jz   .nx
        test dh, 02h                  ; attribute space? then not a drive map
        jnz  .nx
        stc
        ret
.nx:
        inc  byte [gw_n]
        cmp  byte [gw_n], 3
        jbe  .w
        clc
        ret

; ---- ob_dropdrive: switch off every enabled COMMON-memory window 1-3 the
;      ROM mapped onto [sock] (its memory-card drive for a card it did not
;      recognise; the drive letter stays Not ready).  Each window is read
;      back: CF=1 if one is still enabled (then the socket stays refused).
ob_dropdrive:
        mov  byte [gw_n], 1
.w:     mov  ax, 8800h
        mov  bh, [gw_n]
        call ob_ssvc
        jc   .nx
        cmp  bl, [sock]
        jne  .nx
        test dh, 04h                  ; enabled
        jz   .nx
        test dh, 02h                  ; attribute space: ours, leave it
        jnz  .nx
        and  dh, 0FBh                 ; same window, enable bit off
        mov  ax, 8900h
        mov  bh, [gw_n]
        call ob_ssvc
        mov  [vw_ah], ah              ; (/V trace: SetWindow status...)
        mov  byte [vw_cf], 0
        jnc  .sok
        mov  byte [vw_cf], 1
.sok:   mov  ax, 8800h                ; read back
        mov  bh, [gw_n]
        call ob_ssvc
        mov  [vw_dh], dh              ; (...and the DH that came back)
        call ob_vdrop
        cmp  byte [vw_cf], 0
        jne  .bad
        test dh, 04h
        jnz  .bad
.nx:    inc  byte [gw_n]
        cmp  byte [gw_n], 3
        jbe  .w
        clc
        ret
.bad:   stc
        ret

; ---- /V traces for the OB probe --------------------------------------------
ob_vcis:
        cmp  byte [o_verb], 0
        je   .r
        mov  si, m_vsock
        call prstr
        mov  al, [sock]
        call prdec99
        mov  si, m_vcis
        call prstr
        call pr_ident
        cmp  byte [drvmap], 0
        je   .nl
        mov  si, m_vdrv
        call prstr
.nl:    call crlf
.r:     ret

ob_vdrop:
        cmp  byte [o_verb], 0
        je   .r
        push dx
        mov  si, m_vwin
        call prstr
        mov  al, [gw_n]
        call prdec99
        mov  si, m_vset
        call prstr
        mov  al, [vw_ah]
        call prhex2
        mov  si, m_vcf
        call prstr
        mov  al, [vw_cf]
        call prdec99
        mov  si, m_vdh
        call prstr
        mov  al, [vw_dh]
        call prhex2
        call crlf
        pop  dx
.r:     ret

ob_ssvc:
        push ds
        push es
        push bp
        int  1Ah
        pop  bp
        pop  es
        pop  ds
        ret

ob_getstat:                           ; BL = socket -> AL = card status
        push bx
        mov  ax, 8F00h
        xor  bh, bh
        call ob_ssvc
        pop  bx
        jc   ob_esserr
        mov  al, dl
        ret

ob_restw0:
        mov  byte [w0held], 0
        mov  ax, 8900h
        xor  bh, bh
        mov  bl, [w0_bl]
        mov  cx, [w0_cx]
        mov  dx, [w0_dx]
        mov  si, [w0_si]
        mov  di, [w0_di]
        call ob_ssvc
        ret

ob_esserr:
        push ax                       ; never leave window 0 on our socket:
        cmp  byte [w0held], 0         ; it belongs to the system's storage
        je   .nw                      ; slot when we are not using it
        call ob_restw0
.nw:    pop  ax
        mov  bl, ah
        mov  si, m_sserr
        call prstr
        mov  al, bl
        call prhex2
        call crlf
        int  20h

; ---- polite window allocation --------------------------------------------
; ob_classify: survey I/O windows 4-7 into q* tables.
; qstat: 0 = occupied (another socket, card present), 1 = free, 2 = claimed.
ob_classify:
        mov  byte [cw_i], 0
.next:
        mov  al, [cw_i]
        xor  ah, ah
        mov  di, ax
        mov  bh, al
        add  bh, 4
        mov  ax, 8800h                ; GetWindow
        call ob_ssvc
        jc   .busy                    ; unreadable: occupied, zero range
        push di
        shl  di, 1
        mov  [qbase+di], si
        mov  [qsize+di], cx
        pop  di
        test dh, 04h                  ; disabled -> free
        jz   .free
        cmp  bl, [sock]               ; ours from a previous run -> reclaim
        je   .free
        push di
        call ob_getstat               ; BL socket -> AL card status
        pop  di
        test al, 80h
        jz   .free                    ; enabled but socket empty -> stale
        mov  byte [qstat+di], 0
        jmp  .adv
.busy:
        push di
        shl  di, 1
        mov  word [qsize+di], 0       ; empty range: never matches overlap
        pop  di
        mov  byte [qstat+di], 0
        jmp  .adv
.free:
        mov  byte [qstat+di], 1
.adv:
        inc  byte [cw_i]
        cmp  byte [cw_i], 4
        jb   .next
        ret

; ob_alloc: SI=base, CX=size, [aw_attr]=DH -> map into any free window.
; CF=0 done (recorded for the summary). CF=1: AL=0 conflict with an
; occupied window's range, AL=1 out of free windows.
ob_alloc:
        mov  [aw_base], si
        mov  [aw_size], cx
        mov  byte [aw_i], 0
.chk:
        mov  al, [aw_i]
        xor  ah, ah
        mov  di, ax
        cmp  byte [qstat+di], 0
        jne  .cnext
        shl  di, 1
        mov  ax, [qbase+di]
        add  ax, [qsize+di]
        cmp  si, ax                   ; desired base >= their end?
        jae  .cnext
        mov  ax, si
        add  ax, cx
        cmp  ax, [qbase+di]           ; desired end <= their base?
        jbe  .cnext
        mov  al, 0                    ; overlap
        stc
        ret
.cnext:
        inc  byte [aw_i]
        cmp  byte [aw_i], 4
        jb   .chk
        mov  byte [aw_i], 0
.find:
        mov  al, [aw_i]
        xor  ah, ah
        mov  di, ax
        cmp  byte [qstat+di], 1
        je   .take
        inc  byte [aw_i]
        cmp  byte [aw_i], 4
        jb   .find
        mov  al, 1                    ; no free window
        stc
        ret
.take:
        mov  bh, [aw_i]
        add  bh, 4
        mov  ax, 8900h
        mov  bl, [sock]
        mov  si, [aw_base]
        mov  cx, [aw_size]
        mov  dh, [aw_attr]            ; I/O windows want DH bit0=1 (+08h 16-bit)
        mov  dl, [aw_dl]
        xor  di, di
        call ob_ssvc
        jc   ob_esserr
        mov  al, [aw_i]
        xor  ah, ah
        mov  di, ax
        mov  byte [qstat+di], 2
        mov  al, [wcount]
        xor  ah, ah
        mov  bx, ax
        mov  al, [aw_i]
        add  al, 4
        mov  [wnum+bx], al
        shl  bx, 1
        mov  ax, [aw_base]
        mov  [wbase+bx], ax
        mov  ax, [aw_size]
        mov  [wsize+bx], ax
        inc  byte [wcount]
        clc
        ret

; ob_map_all: every planned range into a window.  A range that is not
; optional is fatal when it cannot be mapped; an optional one is noted
; and skipped.  PA_A10: the card decodes 10 address lines and the SS
; refuses bases above 3FFh, so the window goes at base & 3FFh (the card
; sees the same port).  Sizes round up to a power of two, max 16.
ob_map_all:
        mov  byte [wcount], 0
        mov  byte [mapflags], 0
        call ob_classify
        mov  byte [om_i], 0
.r:     mov  bl, [om_i]
        cmp  bl, [pl_n]
        jb   .go
        ret
.go:    xor  bh, bh
        mov  al, OB_WIN_IO
        test byte [pl_attr+bx], PA_16
        jz   .a8
        or   al, 08h                  ; 16-bit characteristic
.a8:    mov  [aw_attr], al
        mov  al, OB_SPEED
        test byte [pl_attr+bx], PA_WAIT
        jz   .sp
        mov  al, OB_WAIT              ; wait states (the card needs them)
.sp:    mov  [aw_dl], al
        mov  dl, [pl_attr+bx]
        mov  dh, [pl_mbit+bx]
        shl  bx, 1
        mov  si, [pl_base+bx]
        mov  cx, [pl_size+bx]
        mov  ax, [pl_note+bx]
        mov  [om_note], ax
        mov  ax, 1                    ; size -> power of two
.p2:    cmp  ax, cx
        jae  .p2d
        shl  ax, 1
        jmp  .p2
.p2d:   mov  cx, ax
        mov  ax, cx
        dec  ax
        not  ax
        and  si, ax                   ; natural alignment
        test dl, PA_A10
        jz   .na
        and  si, 03FFh
.na:    call unsafe                   ; the window as it will be mapped
        jnc  .sf
        mov  al, 0                    ; (reported as a port conflict)
        test dl, PA_OPT
        jz   .fatal
        mov  bx, [om_note]
        call ob_noteskip
        jmp  .nx
.sf:    push dx
        call ob_alloc
        pop  dx
        jnc  .ok
        test dl, PA_OPT
        jz   .fatal
        mov  bx, [om_note]
        call ob_noteskip
        jmp  .nx
.ok:    or   [mapflags], dh
.nx:    inc  byte [om_i]
        jmp  .r
.fatal: push ax
        mov  si, m_iofail
        call prstr
        pop  ax
        or   al, al
        jnz  .nowin
        mov  si, m_conflict
        call prstr
        int  20h
.nowin:
        mov  si, m_outwin
        call prstr
        int  20h

; ob_noteskip: BX -> feature name (0 = generic), AL = ob_alloc reason
ob_noteskip:
        push ax
        mov  si, m_note
        call prstr
        mov  si, bx
        or   si, si
        jnz  .n
        mov  si, s_range
.n:     call prstr
        pop  ax
        or   al, al
        jnz  .nowin
        mov  si, m_conflict
        call prstr
        ret
.nowin:
        mov  si, m_outwin
        call prstr
        ret
