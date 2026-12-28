;==========================================================================
;  PCIC MODE - Intel 82365-class point enabler.
;  Modified 2026-12-16 in 1.1-RX1 for REX-5572 COR write ordering.
;
;  Two I/O windows at most (the controller has two); the family plan fits
;  itself into them.  The CIS probe picks a host segment no other card has
;  a memory window on, so scanning never collides with a card another
;  enabler has running (ThinkPad 235 two-card lesson).  An I/O window's
;  enable bit in reg 06h is cleared BEFORE its start/stop registers are
;  written: a window rewritten in place has spanned the COMrade link (COM1)
;  and killed a box before.
;==========================================================================
pc_mode:
        ; ---- /OFF: power the socket down and exit ------------------------
        cmp  byte [o_off], 0
        je   .noff
        mov  al, [o_sock]
        cmp  al, 0FFh
        jne  .osk
        xor  al, al
.osk:
        mov  [sock], al
        call pc_select
        call pc_present
        jnc  .offok
        jmp  pc_nochip
.offok:
        call pc_down
        mov  si, m_socket
        call prstr
        mov  al, [sock]
        call prdec99
        mov  si, m_offdone
        call prstr
        int  20h
.noff:
        ; ---- unless /W pinned it, pick a probe segment no other card has
        ;      a memory window on ----------------------------------------
        cmp  byte [o_wgiven], 0
        jne  .wok
        call pc_findfree
.wok:
        ; ---- identify the card; only the match is left powered + mapped --
        mov  al, [o_sock]
        cmp  al, 0FFh
        je   .scan
        mov  [sock], al
        call pc_select
        call pc_present
        jnc  .p1
        jmp  pc_nochip
.p1:
        call pc_probe
        jnc  .got
        call rej_why                  ; bad options: fatal
        call pr_sockwhy
        int  20h
.got:   jmp  pc_found
.scan:
        mov  byte [any_chip], 0
        mov  byte [sock], 0
.sc1:
        mov  al, [sock]
        call pc_select
        call pc_present
        jc   .sc2
        mov  byte [any_chip], 1
        call pc_probe
        jnc  .got
        call rej_why
.sc2:
        inc  byte [sock]
        cmp  byte [sock], 7
        jbe  .sc1
        cmp  byte [any_chip], 0
        jne  .nomatch
        mov  si, m_nopcic
        jmp  errout
.nomatch:
        call pr_nofind
        int  20h

; ---------- card accepted: attr window still mapped ----------------------
pc_found:
        xor  ax, ax
        call plan_call
        mov  al, E_NOTHING
        jc   .nsafe
        cmp  byte [pl_n], 0
        je   .nsafe
        mov  al, E_WIN
        cmp  byte [pl_n], 2           ; the controller has two I/O windows
        ja   .nsafe
        call plan_check
        jnc  .safe
.nsafe:
        cmp  byte [wasup], 0          ; (a card someone else powered keeps
        jne  .nsf                     ;  its power)
        push ax
        call pc_down
        pop  ax
.nsf:   jmp  opt_fatal
.safe:
        ; REX-5572 on the ThinkPad 560: in memory mode the sound COR
        ; write (20h) reads back 40h, leaving the DSP inaccessible.
        ; Enter I/O mode first, keeping attribute memory live for COR.
        ; Leave IRQ steering and I/O windows off until ranges are set.
        cmp  byte [k_fam], FAM_ES
        jne  .cor
        cmp  byte [k_model], ESM_5572
        jne  .cor
        mov  al, 06h
        call pc_rd
        and  al, 3Fh
        mov  ah, al
        mov  al, 06h
        call pc_wr
        mov  ax, 6003h                ; reset released, I/O card, no IRQ
        call pc_wr
        mov  ax, 5
        call ms_delay
.cor:
        ; ---- COR via the attribute window pc_probe left mapped.  A COR
        ;      above the 16 KB probe window re-points the window at the
        ;      COR's own 4 KB page first (IBM Audio: FFF0h).
        mov  bx, [cfgbase]
        cmp  bx, 3FF0h
        jbe  .cw
        call pc_corwin                ; BX = offset of the COR in the window
.cw:
        mov  es, [o_wseg]
        mov  al, [pl_pccor]
        mov  [es:bx], al
        mov  [r_corrb], al
        call cor_check                ; 5 ms, read back, judge index bits
        mov  al, [pl_ccsr]
        cmp  al, 0FFh
        je   .noccsr
        mov  [es:bx+2], al
        mov  ax, 2
        call ms_delay
.noccsr:
        mov  si, [pl_cor2]            ; CF-JSC101: second block's COR
        or   si, si
        jz   .nocor2
        mov  al, [pl_pccor]
        mov  [es:bx+si], al
        mov  ax, 5
        call ms_delay
        mov  al, [es:bx+si]
        mov  [r_cor2rb], al
.nocor2:
        push cs
        pop  es

        ; ---- socket power as the family wants it (normally 0B0h) ---------
        mov  ah, [pl_pwr]             ; (a socket someone else powered
        cmp  ah, 0B0h                 ;  keeps its power state)
        je   .pw
        cmp  byte [wasup], 0
        jne  .pw
        mov  al, 02h
        call pc_wr
.pw:
        ; ---- I/O windows: enable bits OFF, then program, then on ---------
        mov  al, 06h
        call pc_rd
        and  al, 3Fh
        mov  ah, al
        mov  al, 06h
        call pc_wr
        mov  al, 08h                  ; window 0 regs 08h-0Bh
        mov  bx, 0
        call pc_iowin
        cmp  byte [pl_n], 2
        jb   .now1
        mov  al, 0Ch                  ; window 1 regs 0Ch-0Fh
        mov  bx, 2
        call pc_iowin
        call pc_w1off                 ; card offset (EXP /MIDI remap)
.now1:
        mov  ah, [pl_r07]
        mov  al, 07h
        call pc_wr
        mov  ah, [pl_r03]             ; I/O-card mode (+ IRQ steer)
        mov  al, [k_irq]
        cmp  al, 0FFh
        je   .r03
        and  al, 0Fh
        mov  ah, [pl_r03i]
        or   ah, al
.r03:   mov  al, 03h
        call pc_wr
        mov  ah, 40h                  ; enable I/O win0 (+win1); mem win off
        cmp  byte [pl_n], 2
        jb   .en
        or   ah, 80h
.en:    or   ah, [pl_r06x]
        mov  al, 06h
        call pc_wr
        cmp  byte [pl_spk16], 0       ; host-side #SPKR route: Cirrus-style
        je   .nspk                    ; Misc Control 1 bit 4 (latches on the
        mov  al, 16h                  ; '235's bridge; a read-back no-op
        call pc_rd                    ; elsewhere).  1 = on, 2 = off.
        and  al, 0EFh
        cmp  byte [pl_spk16], 1
        jne  .spk
        or   al, 10h
.spk:   mov  ah, al
        mov  al, 16h
        call pc_wr
.nspk:
        ; ---- chip bring-up ----------------------------------------------
        call plan_mf
        mov  si, [famptr]
        call [si+FD_BRING]
        jnc  .chipok
        mov  byte [r_stage], ST_CHIP
.chipok:
        ; ---- window list for the summary ---------------------------------
        call plan_wins
        mov  al, [sock]
        mov  [rep_sock], al
        mov  al, [k_irq]
        mov  [rep_irq], al
        jmp  finish

; ---- pc_iowin: AL = first window register, BX = plan slot*2 -------------
pc_iowin:
        push ax
        push cx
        mov  cl, al
        mov  ah, [pl_base+bx]
        call pc_wr
        inc  al
        mov  ah, [pl_base+bx+1]
        call pc_wr
        push dx
        mov  dx, [pl_base+bx]
        add  dx, [pl_size+bx]
        dec  dx
        inc  al
        mov  ah, dl
        call pc_wr
        inc  al
        mov  ah, dh
        call pc_wr
        pop  dx
        pop  cx
        pop  ax
        ret

; ---- pc_w1off: win1 offset regs (Cirrus/Ricoh 82365 superset, 38h/39h):
;      card address = host address + offset.  Written when the plan asks
;      (0 natively, to scrub a stale offset).  A remap is verified; a
;      vanilla PCIC without the registers falls back to the native base. -
pc_w1off:
        mov  ax, [pl_w1off]
        or   ax, ax
        jnz  .go
        cmp  byte [pl_w1set], 0
        jne  .go
        ret
.go:    mov  [pw_pg], ax
        mov  al, 38h
        mov  ah, [pw_pg]
        call pc_wr
        mov  al, 39h
        mov  ah, [pw_pg+1]
        call pc_wr
        cmp  word [pw_pg], 0
        je   .ok
        mov  al, 38h
        call pc_rd
        cmp  al, [pw_pg]
        jne  .bad
        mov  al, 39h
        call pc_rd
        cmp  al, [pw_pg+1]
        je   .ok
.bad:   mov  byte [r_mfall], 1        ; no offset support here
        mov  ax, [pl_w1off]
        add  ax, [pl_base+2]          ; host window = the card's native base
        push si
        push cx
        mov  si, ax
        mov  cx, [pl_size+2]
        call unsafe
        pop  cx
        pop  si
        jnc  .bok
        xor  ax, ax                   ; unsafe native base: window 1 stays
        mov  word [pl_w1off], ax      ; off (06h is written by the caller
        mov  byte [pl_n], 1           ; from pl_n)
        mov  al, 38h
        call pc_wr
        mov  al, 39h
        call pc_wr
        ret
.bok:   mov  [pl_base+2], ax
        mov  word [pl_w1off], 0
        mov  al, 0Ch
        mov  bx, 2
        call pc_iowin
        mov  al, 38h
        xor  ah, ah
        call pc_wr
        mov  al, 39h
        xor  ah, ah
        call pc_wr
.ok:    ret

; ---- pc_down: socket off (06h, 03h, 02h) ---------------------------------
pc_down:
        mov  al, 06h
        xor  ah, ah
        call pc_wr
        mov  al, 03h
        xor  ah, ah
        call pc_wr
        mov  al, 02h
        xor  ah, ah
        call pc_wr
        ret

; ---- pc_corwin: re-point memory window 0 at the COR's own 4 KB page.
;      The window enable is dropped before the offset registers are
;      touched.  out: BX = the COR's offset within [o_wseg]
pc_corwin:
        push ax
        push cx
        push dx
        mov  al, 06h
        call pc_rd
        and  al, 0FEh                 ; mem win0 off while it is retargeted
        mov  ah, al
        mov  al, 06h
        call pc_wr
        mov  dx, [cfgbase]
        mov  cl, 12
        shr  dx, cl                   ; card page (A23..A12)
        mov  ax, [o_wseg]
        mov  cl, 8
        shr  ax, cl                   ; host page
        sub  dx, ax                   ; offset = card - host
        and  dx, 3FFFh
        or   dx, 4000h                ; REG# = attribute space
        mov  al, 14h
        mov  ah, dl
        call pc_wr
        mov  al, 15h
        mov  ah, dh
        call pc_wr
        mov  al, 06h
        call pc_rd
        or   al, 01h
        mov  ah, al
        mov  al, 06h
        call pc_wr
        mov  ax, 5
        call ms_delay
        mov  bx, [cfgbase]
        and  bx, 0FFFh
        pop  dx
        pop  cx
        pop  ax
        ret

pc_nochip:
        mov  si, m_nochip1
        call prstr
        mov  al, [sock]
        call prdec99
        mov  si, m_nochip2
        call prstr
        mov  ax, [pc_idx]
        call prhex3
        mov  al, ')'
        call prchar
        call crlf
        int  20h

; ---- PCIC register access ------------------------------------------------
pc_select:                            ; AL = socket 0..7
        push ax
        push bx
        mov  bl, al
        xor  bh, bh
        and  bl, 0FEh                 ; chip base = 3E0h + (s & ~1)
        add  bx, PCIC_BASE
        mov  [pc_idx], bx
        mov  byte [pc_off], 0         ; bank B of a chip sits at +40h
        test al, 1
        jz   .r
        mov  byte [pc_off], 40h
.r:
        pop  bx
        pop  ax
        ret

pc_rd:                                ; AL = reg -> AL = value
        push dx
        add  al, [pc_off]
        mov  dx, [pc_idx]
        out  dx, al
        inc  dx
        in   al, dx
        pop  dx
        ret

pc_wr:                                ; AL = reg, AH = value
        push ax
        push dx
        add  al, [pc_off]
        mov  dx, [pc_idx]
        out  dx, al
        inc  dx
        mov  al, ah
        out  dx, al
        pop  dx
        pop  ax
        ret

pc_present:                           ; CF clear = 82365-class ID answers
        push ax
        mov  al, 0                    ; identification/revision register
        call pc_rd
        and  al, 0C0h
        cmp  al, 80h
        je   .yes
        pop  ax
        stc
        ret
.yes:
        pop  ax
        clc
        ret

; ---- pc_probe: power socket [sock] (already selected), map its attribute
;      window at [o_wseg], read the CIS, identify.  CF=0: ours (left
;      powered + mapped).  CF=1: put back the way we found it - a card
;      ALREADY running there is restored exactly, not powered off. --------
pc_probe:
        mov  byte [r_err], 0
        mov  byte [nosup], 0
        call pc_present
        jnc  .cd
        jmp  .nope
.cd:
        mov  al, 01h                  ; both card-detect bits?
        call pc_rd
        and  al, 0Ch
        cmp  al, 0Ch
        je   .have
        jmp  .nope
.have:
        mov  byte [sawcard], 1
        mov  al, 01h
        call pc_rd
        and  al, 40h                  ; power already up = a running card
        mov  [p_wason], al
        mov  [wasup], al
        mov  al, 03h                  ; save the regs we borrow
        call pc_rd
        mov  [p_s03], al
        mov  al, 06h
        call pc_rd
        mov  [p_s06], al
        mov  al, 10h
        call pc_rd
        mov  [p_s10], al
        mov  al, 11h
        call pc_rd
        mov  [p_s11], al
        mov  al, 12h
        call pc_rd
        mov  [p_s12], al
        mov  al, 13h
        call pc_rd
        mov  [p_s13], al
        mov  al, 14h
        call pc_rd
        mov  [p_s14], al
        mov  al, 15h
        call pc_rd
        mov  [p_s15], al
        cmp  byte [p_wason], 0
        jne  .waspow
        mov  al, 02h                  ; power up
        mov  ah, 0B0h
        call pc_wr
        ; Poll power-good rather than a fixed wait: the 82365SL asserts it
        ; near instantly, but CardBus-era bridges (ThinkPad 235) ramp Vcc
        ; through a soft power switch and can take a few hundred ms.
        mov  bx, 50
.pw:
        mov  ax, 10
        call ms_delay
        mov  al, 01h
        call pc_rd
        test al, 40h
        jnz  .pgood
        dec  bx
        jnz  .pw
        mov  al, 02h                  ; power never came good
        xor  ah, ah
        call pc_wr
        jmp  .nope
.pgood:
        mov  ax, 100                  ; card settle after power-good
        call ms_delay
.waspow:
        mov  al, 03h                  ; reset off, memory mode
        mov  ah, 40h
        call pc_wr
        mov  ax, 100
        call ms_delay
        mov  bx, 300                  ; READY (01h bit 5), ~1.5 s; carry on
.rdy:   mov  al, 01h                  ; after a timeout - some sockets float
        call pc_rd                    ; the bit
        test al, 20h
        jnz  .rdyok
        mov  ax, 5
        call ms_delay
        dec  bx
        jnz  .rdy
.rdyok:
        ; ---- memory window 0 -> [o_wseg], REG active ---------------------
        mov  al, 06h                  ; mem win0 off while it is programmed
        call pc_rd
        and  al, 0FEh
        mov  ah, al
        mov  al, 06h
        call pc_wr
        mov  ax, [o_wseg]
        mov  cl, 8
        shr  ax, cl                   ; start page (A19..A12)
        mov  [pw_pg], ax
        mov  al, 10h
        mov  ah, [pw_pg]
        call pc_wr
        mov  al, 11h
        mov  ah, [pw_pg+1]
        and  ah, 3Fh
        call pc_wr
        mov  ax, [pw_pg]
        add  ax, 3                    ; 16 KB window
        mov  [pw_pg2], ax
        mov  al, 12h
        mov  ah, [pw_pg2]
        call pc_wr
        mov  al, 13h
        mov  ah, [pw_pg2+1]
        and  ah, 3Fh
        call pc_wr
        mov  ax, [pw_pg]
        neg  ax                       ; offset = (0 - start) & 3FFF, REG bit
        and  ax, 3FFFh
        or   ax, 4000h
        mov  [pw_pg2], ax
        mov  al, 14h
        mov  ah, [pw_pg2]
        call pc_wr
        mov  al, 15h
        mov  ah, [pw_pg2+1]
        call pc_wr
        mov  al, 06h
        call pc_rd
        or   al, 01h                  ; enable mem win0 (keep others)
        mov  ah, al
        mov  al, 06h
        call pc_wr
        mov  ax, 20
        call ms_delay
        call cis_read                 ; settle, pull, dead check, parse
        call card_accept              ; identify / force / refuse
        jnc  .ours
.undo:
        cmp  byte [p_wason], 0
        je   .pdown
        mov  al, 06h                  ; already-running card: restore exactly
        call pc_rd                    ; (mem win0 off before its regs)
        and  al, 0FEh
        mov  ah, al
        mov  al, 06h
        call pc_wr
        mov  al, 10h
        mov  ah, [p_s10]
        call pc_wr
        mov  al, 11h
        mov  ah, [p_s11]
        call pc_wr
        mov  al, 12h
        mov  ah, [p_s12]
        call pc_wr
        mov  al, 13h
        mov  ah, [p_s13]
        call pc_wr
        mov  al, 14h
        mov  ah, [p_s14]
        call pc_wr
        mov  al, 15h
        mov  ah, [p_s15]
        call pc_wr
        mov  al, 06h
        mov  ah, [p_s06]
        call pc_wr
        mov  al, 03h
        mov  ah, [p_s03]
        call pc_wr
        jmp  .nope
.pdown:
        call pc_down                  ; we powered it just to peek
.nope:
        stc
        ret
.ours:
        clc
        ret

; ---- pc_findfree: pick a probe segment no other card has an enabled
;      memory window over (prefers [o_wseg], then the candidate list) -----
pc_findfree:
        mov  ax, [o_wseg]
        mov  [mw_seg], ax
        call mw_overlap
        jc   .hunt
        ret
.hunt:
        mov  si, mw_cands
.c:
        lodsw
        or   ax, ax
        jz   .none
        mov  [mw_seg], ax
        push si
        call mw_overlap
        pop  si
        jnc  .found
        jmp  .c
.found:
        mov  si, m_wbusy1
        call prstr
        mov  ax, [o_wseg]
        call prhex4
        mov  si, m_wbusy2
        call prstr
        mov  ax, [mw_seg]
        call prhex4
        mov  al, '.'
        call prchar
        call crlf
        mov  ax, [mw_seg]
        mov  [o_wseg], ax
.none:
        ret

mw_cands: dw 0D000h, 0CC00h, 0D400h, 0D800h, 0DC00h
          dw 0E000h, 0E400h, 0E800h, 0C800h, 0

; ---- mw_overlap: does [mw_seg]..+16KB overlap an ENABLED memory window on
;      any present socket?  Read-only, so it disturbs nothing.  Memory
;      windows 0..4 = bits 0..4 of the Window-Enable reg (06h); each
;      window's start/stop host page lives in regs 10h+w*8 .. +3.
;      CF set = overlap. -------------------------------------------------
mw_overlap:
        push ax
        push cx
        mov  ax, [mw_seg]
        mov  cl, 8
        shr  ax, cl
        mov  [mw_cs], ax
        add  ax, 3
        mov  [mw_ce], ax
        mov  byte [mw_sk], 0
.sock:
        mov  al, [mw_sk]
        call pc_select
        call pc_present
        jc   .next                    ; unimplemented bank floats 0FFh
        mov  al, 06h
        call pc_rd
        mov  [mw_en], al
        mov  byte [mw_w], 0
.win:
        mov  cl, [mw_w]
        mov  al, 1
        shl  al, cl
        test [mw_en], al
        jz   .nw                      ; window w not enabled
        mov  al, [mw_w]               ; reg base = 10h + w*8
        mov  cl, 3
        shl  al, cl
        add  al, 10h
        mov  [mw_rb], al
        mov  al, [mw_rb]              ; ws = ((rd(b+1)&0F)<<8) | rd(b)
        inc  al
        call pc_rd
        and  al, 0Fh
        mov  [mw_ws+1], al
        mov  al, [mw_rb]
        call pc_rd
        mov  [mw_ws], al
        mov  al, [mw_rb]              ; we = ((rd(b+3)&0F)<<8) | rd(b+2)
        add  al, 3
        call pc_rd
        and  al, 0Fh
        mov  [mw_we+1], al
        mov  al, [mw_rb]
        add  al, 2
        call pc_rd
        mov  [mw_we], al
        mov  ax, [mw_cs]              ; overlap iff cs <= we && ws <= ce
        cmp  ax, [mw_we]
        ja   .nw
        mov  ax, [mw_ws]
        cmp  ax, [mw_ce]
        ja   .nw
        pop  cx                       ; ranges overlap
        pop  ax
        stc
        ret
.nw:
        inc  byte [mw_w]
        cmp  byte [mw_w], 5
        jb   .win
.next:
        inc  byte [mw_sk]
        cmp  byte [mw_sk], 8
        jb   .sock
        pop  cx
        pop  ax
        clc
        ret
