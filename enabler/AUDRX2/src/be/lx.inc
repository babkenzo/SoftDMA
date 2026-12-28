;==========================================================================
;  LX MODE - HP 100LX/200LX palmtop, through the ROM's own Socket Services
;  1.01 and CardBIOS (INT 1Ah), the interfaces HP documents, so the System
;  Manager and CIC100 keep their state.  Parents: lx1688go (LX1688GO 1.1)
;  and lxvewgo (LXVEWGO 1.0), both proven on a 200LX.  Sources: the HP
;  100LX/200LX Developer's Guide (chapters 13-15) and HP's CICDEMO example;
;  the CardBIOS packet layout as in Stefan Peichl's free CARD.ASM.
;
;  One socket (SS socket 1) on an 8-bit slot.  Two I/O windows (SS 9 and
;  10), 1-256 bytes, a power of two, the base a multiple of the size: the
;  registers read back whatever was written, but the decode masks the low
;  bits (LXWTEST), so windows are fitted here and never trusted from a
;  readback.  Each window is switched off before it is set, and a window
;  over one of the palmtop's own ports is refused before anything is
;  written.  The memory windows belong to the System Manager: the CIS and
;  the configuration registers go through CardBIOS, which saves and
;  restores them and counts attribute memory in even bytes (card address
;  / 2).  Vpp: the ROM holds both pins at 5 V on every inserted card and
;  its power table has no lower level; the state GetSocket reports is
;  passed through unchanged, anything else is refused.  No IRQ is steered
;  unless /I= names one (3, 5, 6 or 7): FM, MIDI out and PIO playback need
;  none, and a level IRQ nobody services would storm.  Families without
;  FD_LX are refused by name.
;==========================================================================
lx_mode:
        call chk_lx
        jnc  .hp
        mov  si, m_nolx
        jmp  errout
.hp:    call lx_cal                   ; port-80h reads per ms, measured
        mov  byte [sock], LX_SOCK
        mov  byte [rep_sock], LX_SOCK
        mov  al, [o_sock]
        cmp  al, 0FFh
        je   .s1
        cmp  al, LX_SOCK
        je   .s1
        mov  si, m_lxbadsock
        jmp  errout
.s1:    call lx_vpp                   ; the power state as the ROM holds it
        cmp  byte [o_off], 0
        je   .on
        jmp  lx_off
.on:    call lx_cis                   ; CardBIOS -> cisbuf, parsed
        jc   .why
        call card_accept
        jnc  lx_got
        call rej_why                  ; bad options: fatal; no LX: verdict
.why:   call pr_sockwhy
        int  20h

; ---- lx_cal: [msloop] = port-80h reads per millisecond on this palmtop,
;      the best of six BIOS ticks (54.9 ms each).  An undecoded-port read is
;      slow there and the 80186's speed is not a given (100LX or 200LX,
;      clock mods); a fixed figure played MIDI files too fast.  No tick
;      edge within a few seconds: keep LX_MSLOOP.  /V prints the figure.
lx_cal:
        push ax
        push bx
        push cx
        push dx
        push es
        mov  word [msloop], LX_MSLOOP
        mov  ax, 40h
        mov  es, ax
        mov  dx, 4000                 ; edge wait cap, in blocks of 100
        mov  bx, [es:6Ch]
.e:     mov  cx, 100
.e1:    in   al, 80h
        loop .e1
        cmp  bx, [es:6Ch]
        jne  .go
        dec  dx
        jnz  .e
        jmp  .r
.go:    mov  byte [lx_try], 6         ; at an edge: six whole ticks, the
        mov  word [lx_head], 0        ; best one counts (serial traffic -
.t:     mov  bx, [es:6Ch]             ; COMRADE's own echo at 9600 - eats
        xor  dx, dx                   ; the 80186 and undercounts a tick)
.b:     mov  cx, 100
.b1:    in   al, 80h
        loop .b1
        inc  dx
        jz   .r
        cmp  bx, [es:6Ch]
        je   .b
        cmp  dx, [lx_head]
        jbe  .nt
        mov  [lx_head], dx
.nt:    dec  byte [lx_try]
        jnz  .t
        mov  ax, [lx_head]            ; blocks x 100 / 55 = reads per ms
        mov  cx, 100
        mul  cx
        mov  cx, 55
        div  cx
        cmp  ax, 10
        jb   .r
        mov  [msloop], ax
.r:     cmp  byte [o_verb], 0
        je   .q
        mov  si, m_lxcal
        call prstr
        mov  ax, [msloop]
        call prdec16
        mov  si, m_lxcal2
        call prstr
.q:     pop  es
        pop  dx
        pop  cx
        pop  bx
        pop  ax
        ret

; ---------- card accepted -------------------------------------------------
lx_got:
        xor  ax, ax
        call plan_call
        mov  al, E_NOTHING
        jc   .fat
        cmp  byte [pl_n], 0
        je   .fat
        call plan_check
        jc   .fat
        call lx_irqchk
        jc   .fat
        call lx_geom                  ; windows fitted and checked: nothing
        jnc  .cfg                     ; is written before this has passed
.fat:   jmp  opt_fatal
.cfg:
        ; ---- COR (+CCSR, +second COR) through CardBIOS --------------------
        mov  bx, [cfgbase]
        mov  al, [pl_lxcor]
        call lx_attrwr
        jc   .cbf
        mov  ax, 5
        call ms_delay
        mov  bx, [cfgbase]
        call lx_attrrd                ; read back for the report
        jc   .nrb
        mov  [r_corrb], al
        mov  ah, [pl_lxcor]
        call cor_judge
.nrb:   mov  al, [pl_ccsr]
        cmp  al, 0FFh
        je   .nccsr
        mov  bx, [cfgbase]
        add  bx, 2
        call lx_attrwr
        jc   .cbf
.nccsr: mov  bx, [pl_cor2]
        or   bx, bx
        jz   .ncor2
        add  bx, [cfgbase]
        mov  al, [pl_lxcor]
        call lx_attrwr
        jc   .cbf
        mov  ax, 5
        call ms_delay
        mov  bx, [cfgbase]
        add  bx, [pl_cor2]
        call lx_attrrd
        jc   .ncor2
        mov  [r_cor2rb], al
.ncor2:
        ; ---- SetSocket: I/O card, Vcc 5 V, Vpp as found, the card-detect
        ;      SCI kept for the ROM, an IRQ only when /I named one ----------
        xor  di, di
        mov  al, [lx_irq]
        cmp  al, 0FFh
        je   .ni
        xor  ah, ah
        mov  di, ax
        or   di, 8000h
.ni:    mov  ah, SS_SETSOCK
        xor  al, al                   ; adapter 0
        mov  bh, 80h                  ; card-detect SCI
        mov  bl, LX_SOCK
        mov  ch, 01h                  ; Vcc: power-table entry 1 = 5 V
        mov  cl, [lx_vppi]            ; Vpp exactly as the ROM had it
        xor  dx, dx
        mov  si, 2                    ; I/O card
        call lx_ss
        jc   lx_sserr
        call lx_spkset                ; /SPKR=n: the speaker drive level
        call lx_map                   ; windows: off, then on
        mov  si, [famptr]
        call [si+FD_BRING]
        jnc  .chipok
        mov  byte [r_stage], ST_CHIP
.chipok:
        mov  al, [lx_irq]
        mov  [rep_irq], al
        jmp  finish
.cbf:   mov  si, m_lxcbw
        call prstr
        mov  ax, [lx_cbax]
        call prhex4
        mov  si, m_lxcbw2
        call prstr
        int  20h

; ---- /OFF: the Audio bit off for a card of ours (in memory-card mode the
;      same pin is BVD2), both windows off, the socket back to memory-card
;      mode with the ROM's own Vpp. ---------------------------------------
lx_off:
        call lx_cis
        jc   .w
        call identify
        jc   .w
        mov  si, [famptr]
        test byte [si+FD_FLAGS], FD_LX
        jz   .w
        mov  bx, [cfgbase]
        add  bx, 2
        xor  al, al
        call lx_attrwr                ; (errors ignored)
.w:     mov  byte [lx_wn], LX_WIN
.wo:    mov  si, 0388h                ; any legal geometry: the window
        mov  cx, 4                    ; goes off (errors ignored)
        mov  dh, 1
        call lx_setwin
        inc  byte [lx_wn]
        cmp  byte [lx_wn], LX_WIN+1
        jbe  .wo
        mov  ah, SS_SETSOCK
        xor  al, al
        mov  bh, 80h
        mov  bl, LX_SOCK
        mov  ch, 01h
        mov  cl, [lx_vppi]
        xor  dx, dx
        mov  si, 1                    ; memory card
        xor  di, di
        call lx_ss
        jc   lx_sserr
        mov  si, m_lxoff
        call prstr
        int  20h

; ---- lx_cis: the dense CIS through CardBIOS reads (attribute memory, even
;      bytes) into cisbuf, then the shared dead check and parse.  CardBIOS
;      misfires for a moment after a wake or a card swap: up to four tries,
;      150 ms apart, each gated like the PCIC/OB read (byte 0 not FFh, the
;      first bytes the same in a second read 20 ms later).
;      CF set = no card, or a CIS that never read. ------------------------
lx_cis:
        mov  byte [lx_try], 4
.t:     call lx_cisget
        jc   .again
        cmp  byte [cisbuf], 0FFh
        je   .again
        mov  ax, 20
        call ms_delay
        call lx_cishead               ; bytes 0-3 again -> lx_head
        jc   .again
        mov  ax, [cisbuf]
        cmp  ax, [lx_head]
        jne  .again
        mov  ax, [cisbuf+2]
        cmp  ax, [lx_head+2]
        jne  .again
        mov  byte [sawcard], 1
        call cis_digest               ; dead check + parse
        clc
        ret
.again: dec  byte [lx_try]
        jz   .fail
        mov  ax, 150
        call ms_delay
        jmp  .t
.fail:  stc
        ret

lx_cisget:                            ; CISLEN bytes, 128 a call
        xor  bx, bx
.c:     mov  ax, bx
        add  ax, cisbuf
        mov  cx, 128
        mov  dl, CB_READ
        call lx_cbmem
        jc   .r
        add  bx, 128
        cmp  bx, CISLEN
        jb   .c
        clc
.r:     ret

lx_cishead:
        xor  bx, bx
        mov  ax, lx_head
        mov  cx, 4
        mov  dl, CB_READ
        jmp  lx_cbmem

; ---- lx_cbmem: CardBIOS memory op on attribute memory.  BX = card offset
;      in even bytes (attribute address / 2), CX = length, AX = buffer,
;      DL = function.  CF set = refused, [lx_cbax] = its AX. --------------
lx_cbmem:
        mov  [lm_func], dl
        mov  [lm_coff], bx
        mov  word [lm_coff+2], 0
        mov  [lm_tlen], cx
        mov  [lm_bptr], ax
        mov  [lm_bseg], cs
        push bx
        push cx
        push dx
        push si
        push di
        push ds
        push es
        push bp
        push cs
        pop  es
        mov  bx, lx_mpkt
        mov  ax, 0B000h
        int  1Ah
        pop  bp
        pop  es
        pop  ds
        pop  di
        pop  si
        pop  dx
        pop  cx
        pop  bx
        mov  [lx_cbax], ax
        or   ax, ax
        jz   .ok
        stc
        ret
.ok:    clc
        ret

; ---- lx_attrwr: AL -> attribute address BX.  CF set = refused. ----------
lx_attrwr:
        mov  [lx_val], al
        push ax
        push bx
        push cx
        push dx
        shr  bx, 1                    ; CardBIOS counts even bytes
        mov  cx, 1
        mov  ax, lx_val
        mov  dl, CB_WRITE
        call lx_cbmem
        pop  dx
        pop  cx
        pop  bx
        pop  ax
        ret

; ---- lx_attrrd: attribute address BX -> AL.  CF set = refused. ----------
lx_attrrd:
        push bx
        push cx
        push dx
        shr  bx, 1
        mov  cx, 1
        mov  ax, lx_val
        mov  dl, CB_READ
        call lx_cbmem
        mov  al, [lx_val]
        pop  dx
        pop  cx
        pop  bx
        ret

; ---- lx_vpp: GetSocket -> [lx_vppi], the Vpp1|Vpp2 indices the socket is
;      at.  Only the ROM's resting 5 V state (11h) is carried into
;      SetSocket; anything else (12 V on a pin) is refused. --------------
lx_vpp:
        mov  ah, SS_GETSOCK
        xor  al, al
        mov  bl, LX_SOCK
        call lx_ss
        jc   lx_sserr
        mov  [lx_vppi], cl
        cmp  cl, LX_VPP
        jne  .odd
        ret
.odd:   mov  si, m_lxvpp1
        call prstr
        mov  al, [lx_vppi]
        call prhex2
        mov  si, m_lxvpp2
        call prstr
        int  20h

; ---- lx_irqchk: the IRQ to steer: only one /I= names (else FFh = none),
;      and one the palmtop routes. -----------------------------------------
lx_irqchk:
        mov  byte [lx_irq], 0FFh
        mov  al, [o_irq]
        cmp  al, 0FFh
        je   .ok
        or   al, al                   ; /I=0: none
        jz   .ok
        mov  si, lx_irqs
        call irq_in
        jc   .bad
        mov  [lx_irq], al
.ok:    clc
        ret
.bad:   mov  al, E_IRQ
        stc
        ret

; ---- lx_geom: fit each planned range into one window (a power of two at
;      a multiple of itself, grown until it covers the range), check it
;      against the palmtop's ports, and note an optional range that does
;      not fit.  Nothing is written.  CF + AL = E_* when a range the card
;      needs cannot be mapped. --------------------------------------------
lx_geom:
        mov  byte [lw_n], 0
        mov  byte [lg_i], 0
.r:     mov  bl, [lg_i]
        cmp  bl, [pl_n]
        jb   .go
        cmp  byte [lw_n], 0
        jne  .ok
        mov  al, E_NOTHING
        stc
        ret
.ok:    clc
        ret
.go:    xor  bh, bh
        mov  dl, [pl_attr+bx]
        mov  dh, [pl_mbit+bx]
        shl  bx, 1
        mov  si, [pl_base+bx]
        mov  cx, [pl_size+bx]
        mov  ax, [pl_note+bx]
        mov  [lg_note], ax
        call lx_fit
        jc   .nowin
        call lx_unsafe
        jc   .port
        cmp  byte [lw_n], 2
        jae  .nowin
        xor  bx, bx
        mov  bl, [lw_n]
        mov  [lw_mbit+bx], dh
        shl  bx, 1
        mov  [lw_base+bx], si
        mov  [lw_size+bx], cx
        inc  byte [lw_n]
        jmp  .nx
.port:  mov  ax, E_LXPORT << 8        ; AL 0: a palmtop port
        jmp  .skip
.nowin: mov  ax, (E_LXWIN << 8) | 1   ; AL 1: out of windows
.skip:  test dl, PA_OPT
        jz   .fatal
        mov  bx, [lg_note]
        call lx_noteskip
.nx:    inc  byte [lg_i]
        jmp  .r
.fatal: mov  al, ah
        stc
        ret

; ---- lx_fit: SI = base, CX = size -> SI/CX = the smallest window that
;      covers it.  CF set = it would need more than 256 ports. ----------
lx_fit:
        push ax
        push bx
        push dx
        mov  dx, si
        add  dx, cx
        dec  dx                       ; DX = the range's last port
        mov  ax, 1
.p:     cmp  ax, cx                   ; smallest power of two >= the size
        jae  .t
        shl  ax, 1
        jmp  .p
.t:     cmp  ax, 256
        ja   .big
        mov  bx, ax
        dec  bx
        not  bx
        and  bx, si                   ; at a multiple of itself
        push bx
        add  bx, ax
        dec  bx                       ; BX = the window's last port
        cmp  bx, dx
        pop  bx
        jae  .ok
        shl  ax, 1                    ; straddles a boundary: next size up
        jmp  .t
.ok:    mov  si, bx
        mov  cx, ax
        pop  dx
        pop  bx
        pop  ax
        clc
        ret
.big:   pop  dx
        pop  bx
        pop  ax
        stc
        ret

; ---- lx_unsafe: SI = base, CX = size.  CF set = the window covers a port
;      the palmtop keeps for itself: the Developer's Guide's built-in
;      Cougar hardware (8259 + Hornet index/data + power control, PIT,
;      PPI, both display blocks), plus 3E0h-3E7h and the UART at 3F8h
;      (COM1, the serial link) via unsafe.  HP's factory test-rig ranges
;      (300h-31Fh, 348h-34Fh, 358h-35Fh) are not the palmtop's: allowed.
lx_unsafe:
        push ax
        push bx
        push di
        call unsafe
        jc   .r
        mov  bx, si
        add  bx, cx
        dec  bx                       ; BX = the window's last port
        mov  di, lx_bad
.n:     cmp  word [di], 0FFFFh
        je   .ok
        cmp  bx, [di]                 ; ends below this range
        jb   .nx
        cmp  si, [di+2]               ; starts above it
        ja   .nx
        stc
        jmp  .r
.nx:    add  di, 4
        jmp  .n
.ok:    clc
.r:     pop  di
        pop  bx
        pop  ax
        ret
lx_bad: dw 0020h, 002Fh, 0040h, 0043h, 0060h, 0062h
        dw 03B0h, 03BFh, 03D0h, 03DFh, 0FFFFh

; ---- lx_noteskip: BX -> feature name (0 = generic), AL = 0 a palmtop
;      port, 1 out of windows --------------------------------------------
lx_noteskip:
        push ax
        mov  si, m_note
        call prstr
        mov  si, bx
        or   si, si
        jnz  .n
        mov  si, s_range
.n:     call prstr
        pop  ax
        mov  si, m_outwin
        or   al, al
        jnz  .p
        mov  si, m_lxpnote
.p:     call prstr
        ret

; ---- lx_map: the fitted windows onto SS windows 9 and 10, each switched
;      off before it is set (no half-programmed window is ever live); a
;      window this run does not need goes off (a stale one from an earlier
;      run).  Fills the summary list and mapflags. -----------------------
lx_map:
        mov  byte [wcount], 0
        mov  byte [mapflags], 0
        xor  bx, bx
.w:     cmp  bl, 2
        jae  .r
        mov  al, bl
        add  al, LX_WIN
        mov  [lx_wn], al
        cmp  bl, [lw_n]
        jae  .off
        push bx
        shl  bx, 1
        mov  si, [lw_base+bx]
        mov  cx, [lw_size+bx]
        pop  bx
        mov  dh, 1                    ; I/O, disabled
        call lx_setwin
        jc   lx_sserr
        mov  dh, 5                    ; I/O, enabled
        call lx_setwin
        jc   lx_sserr
        mov  al, [lw_mbit+bx]
        or   [mapflags], al
        mov  al, [lx_wn]
        mov  [wnum+bx], al
        push bx
        shl  bx, 1
        mov  [wbase+bx], si
        mov  [wsize+bx], cx
        pop  bx
        inc  byte [wcount]
        jmp  .nx
.off:   mov  si, 0388h
        mov  cx, 4
        mov  dh, 1
        call lx_setwin                ; (errors ignored)
.nx:    inc  bx
        jmp  .w
.r:     ret

; ---- lx_setwin: SetWindow [lx_wn] to SI/CX, DH = 1 off / 5 on.  The ROM
;      may clobber registers: BX/CX/SI come back as they went in. --------
lx_setwin:
        push bx
        push cx
        push si
        mov  ah, SS_SETWIN
        xor  al, al                   ; adapter 0
        mov  bh, [lx_wn]
        mov  bl, LX_SOCK
        mov  dl, 1                    ; WAIT-line monitoring, as the parents
        call lx_ss
        pop  si
        pop  cx
        pop  bx
        ret

; ---- lx_spkset: /SPKR=n sets the palmtop's speaker drive level (Int 15h
;      AH=48h, the Setup app's Set Beeper Volume); with /SPKR on a card
;      that routes its audio there, read the level in effect back for the
;      report.  The card's #SPKR pin is the Hornet's SPKIN, XORed into
;      the piezo: there is no host-side route to open. ------------------
lx_spkset:
        cmp  byte [o_spkr], 0
        je   .r
        cmp  byte [pl_ccsr], 08h      ; the CCSR Audio bit is being set
        jne  .r
        mov  al, [o_spkvol]
        cmp  al, 0FFh
        je   .rd
        mov  ah, 48h
        push ds
        push es
        push bp
        int  15h
        pop  bp
        pop  es
        pop  ds
.rd:    call lx_spkrd
.r:     ret

; ---- lx_spkrd: System Control (Hornet index 1Eh) bits 7:6 -> [lx_vol],
;      0 off / 1 soft / 2 medium / 3 loud.  A read only, interrupts off,
;      the index register put back as found: ROM ISRs share 22h/23h. -----
lx_spkrd:
        push ax
        push bx
        push cx
        pushf
        cli
        in   al, 22h
        mov  bl, al
        mov  al, 1Eh
        out  22h, al
        in   al, 23h
        mov  bh, al
        mov  al, bl
        out  22h, al
        popf
        mov  al, bh
        mov  cl, 6
        shr  al, cl
        mov  [lx_vol], al
        pop  cx
        pop  bx
        pop  ax
        ret

; ---- lx_spkrep: the VEW summary's #SPKR line on the palmtop ------------
lx_spkrep:
        mov  si, m_spkrlx
        call prstr
        mov  bl, [lx_vol]
        xor  bh, bh
        and  bl, 3
        shl  bx, 1
        mov  si, [lx_lvnames+bx]
        call prstr
        call crlf
        ret
lx_lvnames: dw m_lvoff, m_lvsoft, m_lvmed, m_lvloud

lx_ss:                                ; INT 1Ah keeping DS/ES/BP
        push ds
        push es
        push bp
        int  1Ah
        pop  bp
        pop  es
        pop  ds
        ret

lx_sserr:                             ; AH = the Socket Services error
        mov  bl, ah
        mov  si, m_sserr
        call prstr
        mov  al, bl
        call prhex2
        call crlf
        int  20h
