;==========================================================================
;  KNOWN-CARD MANIFEST (resident: the CS hot-plug path identifies too)
;
;  record: +0 manf, +2 card, +4 VERS_1 substring (0 = any), +6 family,
;          +7 model (family meaning), +8 name (transient string)
;  A record with manf = card = 0 is for a card with NO CISTPL_MANFID: it
;  matches only a CIS without one, on its VERS_1 substring.  MANFID
;  records come first; VERS_1-only records last, most specific first.
;==========================================================================
KREC     equ 10
ktab:
        dw 0C015h, 00001h, v_c72
        db FAM_ES, ESM_5572
        dw n_5572
        dw 0C015h, 00001h, v_c71
        db FAM_ES, ESM_5571
        dw n_5571
        dw 0C015h, 00001h, 0
        db FAM_ES, ESM_RATOC
        dw n_rato
        dw 00032h, 00204h, 0
        db FAM_ES, ESM_C101
        dw n_c101
        dw 00004h, 02000h, v_epx
        db FAM_ES, ESM_EPX
        dw n_epx
        dw 000A4h, 0002Dh, v_ibmcd
        db FAM_ES, ESM_IBMCD
        dw n_ibmcd
        dw 0C00Ch, 00001h, 0
        db FAM_SCP, 0
        dw n_scp
        dw 00032h, 00001h, 0
        db FAM_VEW, 0
        dw n_vew
        dw 00032h, 00501h, 0
        db FAM_VEW, K_212
        dw n_v212
        dw 00032h, 00701h, 0
        db FAM_VEW, K_JSC|K_FIX530
        dw n_jsc
        dw 000A4h, 00022h, 0
        db FAM_IBM, 0
        dw n_ibm
        dw 00105h, 00100h, v_mw84
        db FAM_TDK, 1
        dw n_tdk9
        dw 00105h, 00100h, 0
        db FAM_TDK, 0
        dw n_tdk8
        dw 0, 0, v_j04
        db FAM_VEW, K_NOFM|K_FIXF40
        dw n_j04
        dw 0, 0, v_xg
        db FAM_XG, 0
        dw n_xg
        dw 0, 0, v_joy
        db FAM_JOY, 0
        dw n_joy
        dw 0, 0, v_g3
        db FAM_EXP, 1
        dw n_g3
        dw 0, 0, v_game
        db FAM_EXP, 0
        dw n_gfam
        dw 0, 0, 0                    ; end of table (family 0)
        db 0, 0
        dw 0
v_c72:   db 'CARD 72',0
v_c71:   db 'CARD 71',0
v_epx:   db 'EPX-AA2000',0
v_ibmcd: db 'CD-ROM',0
v_mw84:  db 'MW-84',0
v_j04:   db 'PC-9801N-J04',0
v_xg:    db 'PCC10XG',0
v_joy:   db 'PCJOY2',0
v_g3:    db 'GAME/MIDI',0
v_game:  db 'GAME',0

;==========================================================================
;  FAMILY TABLE  (see core/equ.inc FD_*)
;==========================================================================
famtab:
        db FD_OB|FD_LX|FD_TONE|FD_MPU ; LX: LX1688GO's four cards (200LX)
        dw t_es, es_setup, es_plan, es_bring, es_report, 0, 0400h, f_es, 0
        dw 0
        db FD_LX|FD_MPU               ; SCP-55: 8-bit on the OmniBook (425);
        dw t_scp, scp_setup, scp_plan, scp_bring, scp_report, scp_post
        dw 0400h, f_scp, w_scp, 0     ; the 200LX slot is 8-bit itself
        db FD_OB|FD_LX|FD_TONE        ; LX: LXVEWGO's 211 and 212 (200LX)
        dw t_vew, vew_setup, vew_plan, vew_bring, vew_report, 0, 0200h, f_vew
        dw 0, 0
        db 0                          ; IBM Audio: enables, never plays (425)
        dw t_ibm, ibm_setup, ibm_plan, ibm_bring, ibm_report, 0, 0FFF0h
        dw f_ibm, w_ibm, wl_16bit
        db FD_OB
        dw t_tdk, tdk_setup, tdk_plan, tdk_bring, tdk_report, 0, 0100h
        dw f_tdk, 0, wl_16bit
        db 0
        dw t_exp, exp_setup, exp_plan, exp_bring, exp_report, 0, 0100h
        dw f_exp, w_8bit, wl_untried
        db 0
        dw t_xg, xg_setup, xg_plan, xg_bring, xg_report, xg_post, 0200h
        dw f_xg, w_8bit, wl_xg
        db FD_LX|FD_MPU               ; PCJOY2: odd MPU status on the OB;
        dw t_joy, joy_setup, joy_plan, joy_bring, joy_report, 0, 0200h
        dw f_joy, w_8bit, 0           ; the 200LX slot is 8-bit itself
t_es:   db 'ES',0
t_scp:  db 'SCP',0
t_vew:  db 'VEW',0
t_ibm:  db 'IBM',0
t_tdk:  db 'TDK',0
t_exp:  db 'EXP',0
t_xg:   db 'XG',0
t_joy:  db 'JOY',0

;==========================================================================
;  identify - match [manfid] + versbuf against the manifest (honouring the
;  /CARD= filter), then run the family's setup.
;  out: CF clear = usable card: famptr/k_* set, [matched] = 1.
;       CF set, [r_err] = 0: not one of ours.
;       CF set, [r_err] != 0: ours, but the options don't fit it.
;==========================================================================
identify:
        push si
        push ax
        mov  byte [r_err], 0
        mov  byte [k_nosup], 0
        mov  byte [matched], 0
        mov  si, ktab
.next:  mov  al, [si+6]
        or   al, al
        jz   .unk
        mov  ah, [o_card]
        or   ah, ah
        jz   .fam
        cmp  al, ah
        jne  .miss
.fam:   mov  ax, [si]
        cmp  ax, [manfid]
        jne  .miss
        mov  ax, [si+2]
        cmp  ax, [manfid+2]
        jne  .miss
        mov  ax, [si+4]
        or   ax, ax
        jnz  .vers
        mov  ax, [si]                 ; a VERS_1-only record needs a needle
        or   ax, [si+2]
        jz   .miss
        jmp  .hit
.vers:  call vers_has
        jc   .miss
.hit:   mov  al, [si+6]
        mov  ah, [si+7]
        mov  [k_model], ah
        mov  ax, [si+8]
        mov  [k_name], ax
        mov  byte [matched], 1
        mov  al, [si+6]
        pop  si                       ; (AX slot: family id rides in AL)
        pop  si
        jmp  fam_enter
.miss:  add  si, KREC
        jmp  .next
.unk:   pop  ax
        pop  si
        stc
        ret

; ---- force_ident: /FORCE identity (family from /CARD=, validated) --------
force_ident:
        push si
        push ax
        mov  byte [r_err], 0
        mov  byte [k_nosup], 0
        mov  byte [matched], 0
        mov  byte [k_model], 0
        mov  al, [o_card]
        call fam_ptr
        mov  ax, [si+FD_NAME]
        mov  [k_name], ax
        mov  al, [o_card]
        pop  si
        pop  si
        ; fall through with AL = family

; ---- fam_enter: AL = family.  Reset the per-card state, pick the COR base
;      default, run the family setup.  CF/r_err as identify. --------------
fam_enter:
        push si
        push ax
        mov  [k_fam], al
        call fam_ptr
        mov  [famptr], si
        mov  byte [k_nosup], 0
        mov  al, FD_OB                ; a card this backend cannot drive:
        cmp  byte [cur_mode], MODE_OB ; say so before its setup runs
        je   .gate
        mov  al, FD_LX
        cmp  byte [cur_mode], MODE_LX
        jne  .sup
.gate:  test [si+FD_FLAGS], al
        jnz  .sup
        mov  byte [k_nosup], 1
        pop  ax
        pop  si
        stc
        ret
.sup:
        mov  byte [k_irq], 0FFh
        xor  ax, ax
        mov  [k_io1], ax
        mov  [k_io2], ax
        mov  [k_cor], al
        mov  [k_flags], al
        push di
        push cx
        push es
        push cs
        pop  es
        mov  di, rfam
        mov  cx, RFAM
        cld
        rep  stosb
        pop  es
        pop  cx
        pop  di
        cmp  word [cfgbase], 0        ; no CISTPL_CONFIG: family default
        jne  .cb
        mov  ax, [si+FD_COR]
        mov  [cfgbase], ax
.cb:    push bx
        push cx
        push dx
        push di
        push bp
        call [si+FD_SETUP]            ; CF + AL = E_* on bad options
        jc   .se
        xor  ax, ax                   ; the first plan must be safe too:
        mov  si, [famptr]
        call [si+FD_PLAN]             ; refused here, the probe can still
        mov  al, E_NOTHING            ; put the socket back as it was
        jc   .se
        call plan_check
.se:    pop  bp
        pop  di
        pop  dx
        pop  cx
        pop  bx
        jnc  .ok
        mov  [r_err], al
        pop  ax
        pop  si
        stc
        ret
.ok:    pop  ax
        pop  si
        clc
        ret

; ---- fam_ptr: AL = family id -> SI = famtab record ----------------------
fam_ptr:
        push ax
        push dx
        dec  al
        mov  ah, FDREC
        mul  ah
        mov  si, famtab
        add  si, ax
        pop  dx
        pop  ax
        ret

; ---- vers_has: is the ASCIIZ needle at AX a substring of
;      versbuf[0..verslen)?  CF clear = found. ----------------------------
vers_has:
        push ax
        push bx
        push cx
        push dx
        push si
        push di
        mov  dx, ax                   ; needle
        xor  bx, bx                   ; haystack start index
.outer: cmp  bx, [verslen]
        jae  .no
        mov  si, dx
        mov  di, bx
.inner: mov  al, [si]
        or   al, al
        jz   .yes                     ; needle exhausted = match
        cmp  di, [verslen]
        jae  .adv
        cmp  al, [versbuf+di]
        jne  .adv
        inc  si
        inc  di
        jmp  .inner
.adv:   inc  bx
        jmp  .outer
.no:    stc
        jmp  .r
.yes:   clc
.r:     pop  di
        pop  si
        pop  dx
        pop  cx
        pop  bx
        pop  ax
        ret

; ---- irq_in: AL = IRQ, SI -> 0-terminated byte list.  CF clear = in it. --
irq_in:
        push si
        push ax
        mov  ah, al
.l:     lodsb
        or   al, al
        jz   .no
        cmp  al, ah
        jne  .l
        pop  ax
        pop  si
        clc
        ret
.no:    pop  ax
        pop  si
        stc
        ret

lx_irqs: db 3, 5, 6, 7, 0              ; the IRQs the 100LX/200LX routes

; ---- unsafe: SI = base, CX = size.  CF set = the range touches the PCIC
;      index pair (3E0h-3E7h) or COM1 (3F8h-3FFh), or wraps.  Both kill
;      the COMrade link and need a power-cycle to recover. ---------------
unsafe:
        push ax
        push bx
        mov  ax, si
        add  ax, cx
        jc   .bad                     ; wraps
        dec  ax                       ; AX = last port
        mov  bx, 3E0h                 ; overlap iff base <= hi && lo <= last
        cmp  si, 3E7h
        ja   .c2
        cmp  bx, ax
        jbe  .bad
.c2:    mov  bx, 3F8h
        cmp  si, 3FFh
        ja   .ok
        cmp  bx, ax
        jbe  .bad
.ok:    pop  bx
        pop  ax
        clc
        ret
.bad:   pop  bx
        pop  ax
        stc
        ret

; ---- plan_check: every planned range safe?  CF + AL = E_UNSAFE if not. --
plan_check:
        push bx
        push cx
        push si
        xor  bx, bx
.l:     cmp  bl, [pl_n]
        jae  .ok
        push bx
        shl  bx, 1
        mov  si, [pl_base+bx]
        mov  cx, [pl_size+bx]
        pop  bx
        call unsafe
        jc   .bad
        inc  bx
        jmp  .l
.ok:    pop  si
        pop  cx
        pop  bx
        clc
        ret
.bad:   mov  al, E_UNSAFE
        pop  si
        pop  cx
        pop  bx
        stc
        ret

; ---- plan_clear: empty plan with the common defaults ---------------------
plan_clear:
        push ax
        push cx
        push di
        push es
        push cs
        pop  es
        xor  ax, ax
        mov  di, pl_n
        mov  cx, pl_pccor - pl_n
        cld
        rep  stosb
        mov  [pl_pccor], al
        mov  [pl_obcor], al
        mov  [pl_cscor], al
        mov  [pl_cslvl], al
        mov  byte [pl_ccsr], 0FFh
        mov  [pl_cor2], ax
        mov  [pl_irqmsk], ax
        mov  byte [pl_lines], 10
        mov  byte [pl_pwr], 0B0h
        mov  byte [pl_r03], 60h
        mov  byte [pl_r03i], 70h
        mov  [pl_r07], al
        mov  [pl_r06x], al
        mov  [pl_w1off], ax
        mov  [pl_w1set], al
        mov  [pl_spk16], al
        mov  byte [pl_obirq], 10
        mov  [pl_lxcor], al
        pop  es
        pop  di
        pop  cx
        pop  ax
        ret

; ---- plan_add: append a range.  SI = base, CX = size, AL = PA_*,
;      AH = M_* bits, DX = OB skip-note string (0 = none). --------------
plan_add:
        push bx
        xor  bx, bx
        mov  bl, [pl_n]
        mov  [pl_attr+bx], al
        mov  [pl_mbit+bx], ah
        shl  bx, 1
        mov  [pl_base+bx], si
        mov  [pl_size+bx], cx
        mov  [pl_note+bx], dx
        inc  byte [pl_n]
        pop  bx
        ret
