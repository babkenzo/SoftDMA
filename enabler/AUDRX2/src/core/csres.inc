;==========================================================================
;  cs_call - invoke Card Services (INT 1Ah, AH=AFh; SystemSoft binding).
;  in:  AL=function, BX=packet offset, CX=ArgLength, DX=handle
;  out: CF + AX status.  Preserves BX/CX/DX/SI/DI/ES.
;==========================================================================
cs_call:
        push bp
        push es
        push bx
        push cx
        push dx
        push si
        push di
        mov  ah, 0AFh
        push cs
        pop  es
        int  1Ah
        pop  di
        pop  si
        pop  dx
        pop  cx
        pop  bx
        pop  es
        pop  bp
        ret

;==========================================================================
;  cs_callback - Card Services event handler (FAR).
;  AL=event, CX=socket, ES:BX=buffer.  Returns AX=0, CF clear.
;==========================================================================
cs_callback:
        pushf
        push bx
        push cx
        push dx
        push si
        push di
        push bp
        push ds
        push es
        push cs
        pop  ds
        cld                           ; (popf restores the caller's DF)

        cmp  al, EV_REGCOMPLETE
        jne  .n1
        mov  byte [regdone], 1
        jmp  .done
.n1:
        cmp  al, EV_CLIENTINFO
        jne  .n2
        mov  word [es:bx+2], 0        ; returned-info length = 0
        jmp  .done
.n2:
        cmp  al, EV_INSERT
        je   .ins
        cmp  al, EV_REMOVAL
        je   .rem
        jmp  .done
.ins:
        cmp  byte [live], 0
        je   .queue
        cmp  byte [inbusy], 0
        jne  .done
        cmp  byte [o_off], 0
        jne  .done                    ; /OFF'd: stay dormant until re-enabled
        cmp  byte [cfged], 0
        jne  .done                    ; already driving a card
        mov  al, [o_sock]             ; /S pins hot-plug to one socket too
        cmp  al, 0FFh
        je   .insgo
        xor  ah, ah
        cmp  ax, cx
        jne  .done
.insgo: mov  [arg_sock], cx
        call cs_configure             ; resident, no DOS calls inside
        jmp  .done
.rem:
        cmp  byte [live], 0
        je   .queue
        cmp  byte [cfged], 0
        je   .done
        cmp  cx, [oursock]
        jne  .done
        call release_all
        mov  byte [cfged], 0
        jmp  .done
.queue:
        mov  dl, [qcnt]
        cmp  dl, 8
        jae  .done
        xor  dh, dh
        mov  si, dx
        shl  si, 1
        mov  [queue+si], al           ; event
        mov  [queue+si+1], cl         ; socket (low byte)
        inc  byte [qcnt]
.done:
        pop  es
        pop  ds
        pop  bp
        pop  di
        pop  si
        pop  dx
        pop  cx
        pop  bx
        popf
        clc
        xor  ax, ax
        retf

;==========================================================================
;  cs_configure - full CS bring-up of the card in [arg_sock].
;  Resident-safe: INT 1A + port I/O only.  Results in r_*; r_stage=0 ok.
;==========================================================================
cs_configure:
        push ax
        push bx
        push cx
        push dx
        push si
        push di
        push bp
        mov  byte [inbusy], 1
        xor  ax, ax
        mov  [r_stage], al
        mov  [r_err], al
        mov  [mapflags], al
        mov  [matched], al
        mov  [r_vpp5], al
        mov  [r_corvf], al
        mov  [r_cor2rb], al
        mov  [r_mfall], al
        mov  [r_noccsr], al
        mov  [r_cor2st], ax
        mov  [r_ir1], ax
        mov  [r_ir2], ax
        mov  [manfid], ax
        mov  [manfid+2], ax
        mov  [verslen], ax
        mov  [cfgbase], ax
        mov  byte [r_irq], 0FFh

        mov  ax, [arg_sock]           ; stamp the socket into every packet
        mov  [p_tup], ax
        mov  [p_io], ax
        mov  [p_irq], ax
        mov  [p_cfg], ax
        mov  [p_rel], ax
        mov  [p_rirq], ax
        mov  [p_acr], ax

        ; ---- CIS identity: MANFID (optional) + VERS_1 ----------------------
        ; A card without a MANFID tuple is normal (EXP, PCC10XG, PCJOY2,
        ; J04); only NO_CARD (14h), or neither tuple readable, is empty.
        mov  byte [p_tup+4], 20h      ; CISTPL_MANFID
        call tup_get
        jnc  .midok
        mov  [r_code], ax
        cmp  ax, 14h
        jne  .vers
        jmp  .nocard
.midok: mov  ax, [tdata]
        mov  [manfid], ax
        mov  ax, [tdata+2]
        mov  [manfid+2], ax
.vers:
        mov  byte [p_tup+4], 15h      ; CISTPL_VERS_1 strings
        call tup_get
        jc   .novers
        mov  cx, [p_tup+12h]          ; returned data length
        cmp  cx, 2
        jbe  .novers
        sub  cx, 2                    ; skip the major/minor bytes
        cmp  cx, VBMAX
        jbe  .vc
        mov  cx, VBMAX
.vc:
        mov  [verslen], cx
        push es
        push cs
        pop  es
        mov  si, tdata+2
        mov  di, versbuf
        cld
        rep  movsb
        pop  es
.novers:
        mov  ax, [manfid]
        or   ax, [manfid+2]
        or   ax, [verslen]
        jnz  .cfgt
        mov  ax, [r_code]             ; the MANFID refusal says the most
        jmp  .nocard
.cfgt:
        ; ---- CISTPL_CONFIG -> COR base (0 = family default) ---------------
        mov  byte [p_tup+4], 1Ah
        call tup_get
        jc   .cfb
        mov  al, [tdata]              ; TPCC_SZ: bits1:0 = RADR size - 1
        and  ax, 3
        mov  dl, [tdata+2]            ; RADR low
        xor  dh, dh
        test ax, ax
        jz   .cfs
        mov  dh, [tdata+3]            ; RADR high (rasz >= 2)
.cfs:
        mov  [cfgbase], dx
.cfb:
        call identify
        jnc  .known
        mov  byte [r_stage], ST_WRONG
        cmp  byte [r_err], 0
        je   .out1
        mov  byte [r_stage], ST_OPT
.out1:  jmp  .out
.known:
        mov  ax, [cfgbase]
        mov  [p_cfg_cb], ax
        mov  word [p_cfg_cb+2], 0

        ; ---- RequestIO: walk the family's candidate plans ------------------
        xor  bp, bp
.plan:
        mov  ax, bp
        mov  si, [famptr]
        call [si+FD_PLAN]
        jnc  .pl1
        mov  byte [r_stage], ST_IO    ; every candidate refused
        jmp  .out
.pl1:   call plan_check
        jnc  .pl2
        mov  [r_err], al
        mov  byte [r_stage], ST_OPT
        jmp  .out
.pl2:   xor  ax, ax
        mov  [p_io_b2], ax
        mov  [p_io_s2], al
        mov  [p_io+9], al
        mov  ax, [pl_base]
        mov  [p_io+2], ax
        mov  al, [pl_size]
        mov  [p_io+4], al
        mov  al, [pl_attr]
        call cs_attr
        mov  [p_io+5], al
        cmp  byte [pl_n], 2
        jb   .one
        mov  ax, [pl_base+2]
        mov  [p_io_b2], ax
        mov  al, [pl_size+2]
        mov  [p_io_s2], al
        mov  al, [pl_attr+1]
        call cs_attr
        mov  [p_io+9], al
.one:   mov  al, [pl_lines]
        mov  [p_io+0Ah], al
        call req_io
        jnc  .io_done
        mov  [r_code], ax             ; remember the last refusal
        inc  bp
        jmp  .plan
.io_done:
        xor  al, al                   ; mapflags = what this candidate carries
        mov  ah, [pl_mbit]
        or   al, ah
        cmp  byte [pl_n], 2
        jb   .mf
        or   al, [pl_mbit+1]
.mf:    mov  [mapflags], al

        ; ---- RequestIRQ ladder (only for an IRQ the family wants):
        ;      (1) specific IRQ, (2) a bitmap holding ONLY that IRQ -
        ;      separates "bad packet format" from "IRQ unavailable",
        ;      (3) any IRQ the card can use. ----------------------------------
        cmp  byte [k_irq], 0FFh
        je   .noirq
        mov  word [p_irq+2], 0
        mov  al, [k_irq]
        and  al, 0Fh
        or   al, 20h                  ; level + specific IRQ
        mov  [p_irq_i1], al
        mov  word [p_irq_i2], 0
        mov  al, CS_REQIRQ
        mov  bx, p_irq
        mov  cx, P_IRQ_LEN
        mov  dx, [handle]
        call cs_call
        jnc  .irqok
        mov  [r_ir1], ax
        mov  byte [p_irq_i1], 30h     ; level + use bitmap
        mov  cl, [k_irq]
        mov  ax, 1
        shl  ax, cl
        mov  [p_irq_i2], ax           ; bitmap = only the preferred IRQ
        mov  al, CS_REQIRQ
        mov  cx, P_IRQ_LEN
        call cs_call
        jnc  .irqok
        mov  [r_ir2], ax
        mov  ax, [pl_irqmsk]
        or   ax, ax
        jz   .noirq
        mov  byte [p_irq_i1], 30h
        mov  [p_irq_i2], ax
        mov  al, CS_REQIRQ
        call cs_call
        jc   .noirq
.irqok:
        mov  al, [p_irq+4]
        mov  [r_irq], al
.noirq:

        ; ---- RequestConfiguration ------------------------------------------
        mov  al, [pl_cscor]
        cmp  byte [pl_cslvl], 0
        je   .op
        cmp  byte [r_irq], 0FFh
        je   .op
        or   al, 40h                  ; level-mode IREQ with the IRQ
.op:    mov  [p_cfg_op], al
        mov  word [p_cfg_at], 0002h   ; IRQ active
        cmp  byte [r_irq], 0FFh
        jne  .cat
        mov  word [p_cfg_at], 0
.cat:
        mov  byte [p_cfg_st], 0
        mov  byte [p_cfg_pr], 01h     ; present: option register only
        mov  al, [pl_ccsr]
        cmp  al, 0FFh
        je   .vpp
        mov  [p_cfg_st], al
        mov  byte [p_cfg_pr], 03h     ; option + status (CCSR)
.vpp:
        mov  byte [p_cfg_vc], 50
        mov  byte [p_cfg_v1], 0       ; Vpp OFF first: we never program
        mov  byte [p_cfg_v2], 0
.again:
        call try_cfg                  ; walks candidate ArgLengths (1Bh dance)
        jnc  .cfgok
        cmp  ax, 0Fh                  ; BAD_VPP = this SS has no Vpp-off level
        jne  .n1                      ; (OmniBook table is 5V/12V only): the
        cmp  byte [r_vpp5], 0         ; rail is on and unswitchable, so 5V is
        jne  .n1                      ; the only value the stack can index.
        mov  byte [p_cfg_v1], 50
        mov  byte [p_cfg_v2], 50
        mov  byte [r_vpp5], 1
        jmp  .again
.n1:    cmp  byte [p_cfg_pr], 03h     ; stack dislikes the CCSR write:
        jne  .cfgfail                 ; COR only
        mov  byte [p_cfg_pr], 01h
        mov  byte [r_noccsr], 1
        jmp  .again
.cfgfail:
        mov  [r_code], ax
        mov  byte [r_stage], ST_CFG
        call rel_io_irq               ; undo the partial claim
        jmp  .out
.cfgok:
        mov  al, [p_cfg_op]
        mov  [r_corrb], al
        call cs_cor2                  ; second COR (CF: status in r_cor2st)

        ; ---- chip bring-up (the family's; resident, no DOS) ----------------
        mov  si, [famptr]
        call [si+FD_BRING]            ; CF = chip did not answer
        jnc  .alive
        mov  byte [r_stage], ST_CHIP  ; configured but silent - report it
.alive:
        mov  ax, [arg_sock]
        mov  [oursock], ax
        mov  byte [cfged], 1
.out:
        mov  byte [inbusy], 0
        pop  bp
        pop  di
        pop  si
        pop  dx
        pop  cx
        pop  bx
        pop  ax
        ret
.nocard:
        mov  [r_code], ax
        mov  byte [r_stage], ST_NOCARD
        jmp  .out

; ---- cs_attr: PA_* in AL -> RequestIO attribute byte in AL --------------
cs_attr:
        test al, PA_16
        mov  al, 0
        jz   .r
        mov  al, 08h                  ; 16-bit data path
.r:     ret

; ---- tup_get: GetFirstTuple (code in p_tup+4) then GetTupleData ---------
;      out: CF set if either failed (AX = status); data in tdata
tup_get:
        mov  word [p_tup+2], 0        ; attributes
        mov  byte [p_tup+5], 0        ; tuple offset
        mov  al, CS_FIRSTTUPLE
        mov  bx, p_tup
        mov  cx, P_TUP1_LEN
        mov  dx, [handle]
        call cs_call
        jc   .r
        mov  word [p_tup+10h], TDMAX  ; max data to return
        mov  al, CS_TUPLEDATA
        mov  cx, P_TUPD_LEN
        call cs_call
.r:
        ret

; ---- try_cfg: RequestConfiguration, walking candidate ArgLengths --------
;      RBIL says 12h but SystemSoft 2.06 rejects it with 1Bh (bad length);
;      keep trying plausible packet sizes until the answer isn't 1Bh.
try_cfg:
        push si
        mov  si, cfglens
        mov  bx, p_cfg
        jmp  lentry

; ---- acr_call: AccessConfigurationRegister with p_acr, same dance ------
acr_call:
        push si
        mov  si, acrlens
        mov  bx, p_acr
lentry:
.t:
        lodsb
        test al, al
        jz   .exhaust
        mov  cl, al
        xor  ch, ch
        mov  al, CS_REQCFG
        cmp  bx, p_cfg
        je   .c
        mov  al, CS_ACCESSCFG
.c:     mov  dx, [handle]
        call cs_call
        jnc  .out                     ; success (CF clear)
        cmp  ax, 1Bh
        je   .t                       ; wrong length - next candidate
        stc                           ; a real refusal - surface it
        jmp  .out
.exhaust:
        mov  ax, 1Bh
        stc
.out:
        pop  si
        ret

cfglens: db 12h, 11h, 13h, 14h, 10h, 16h, 1Ah, 0Eh, 0
acrlens: db 5, 6, 8, 0

; ---- cs_cor2: second configuration block (CF-JSC101: OPL3 + codec clock
;      live behind a COR at base+20h) via AccessConfigurationRegister.
;      A refusal is recorded, not fatal: the family's bring-up then finds
;      its chip missing and the summary says why. ------------------------
cs_cor2:
        push ax
        push bx
        push cx
        push dx
        push si
        mov  ax, [pl_cor2]
        or   ax, ax
        jz   .done
        mov  [p_acr_o], al
        mov  byte [p_acr_a], 1        ; write
        mov  al, [pl_pccor]           ; plain index; the card pins LevlREQ
        mov  [p_acr_v], al
        call acr_call
        jnc  .rb
        mov  [r_cor2st], ax
        jmp  .done
.rb:    mov  ax, 5
        call ms_delay
        mov  byte [p_acr_a], 0        ; read it back for the summary
        mov  byte [p_acr_v], 0
        call acr_call
        jc   .done
        mov  al, [p_acr_v]
        mov  [r_cor2rb], al
.done:  pop  si
        pop  dx
        pop  cx
        pop  bx
        pop  ax
        ret

; ---- req_io: RequestIO with the current p_io ----------------------------
req_io:
        mov  al, CS_REQIO
        mov  bx, p_io
        mov  cx, P_IO_LEN
        mov  dx, [handle]
        call cs_call
        ret

; ---- release_all / rel_io_irq -------------------------------------------
release_all:
        mov  al, CS_RELCFG
        mov  bx, p_rel
        mov  cx, P_REL_LEN
        mov  dx, [handle]
        call cs_call
rel_io_irq:
        mov  al, CS_RELIO
        mov  bx, p_io                 ; same packet we requested with
        mov  cx, P_IO_LEN
        mov  dx, [handle]
        call cs_call
        mov  al, [r_irq]
        cmp  al, 0FFh
        je   .r
        mov  [p_rirq_i], al
        mov  word [p_rirq+2], 0
        mov  al, CS_RELIRQ
        mov  bx, p_rirq
        mov  cx, P_RIRQ_LEN
        mov  dx, [handle]
        call cs_call
.r:
        ret

;==========================================================================
;  cs_reconfig - FAR control entry for a later AUDIGO run (found via the
;  sig block).  The caller has copied fresh options in.  Release whatever
;  we hold, then - unless /OFF - probe and reconfigure with the new
;  options.  Results land in the r_* block for the caller to copy back.
;==========================================================================
cs_reconfig:
        push ax
        push bx
        push cx
        push dx
        push si
        push di
        push bp
        push ds
        push es
        push cs
        pop  ds
        cld
        cmp  byte [cfged], 0
        je   .go
        call release_all
        mov  byte [cfged], 0
.go:
        cmp  byte [o_off], 0
        jne  .done                    ; /OFF: stay dormant (hot-plug re-arms)
        xor  dx, dx
.p:
        cmp  byte [cfged], 0
        jne  .done
        mov  al, [o_sock]             ; /S pins the probe to one socket
        cmp  al, 0FFh
        je   .any
        cmp  al, dl
        jne  .skip
.any:
        mov  [arg_sock], dx
        push dx
        call cs_configure
        pop  dx
.skip:
        inc  dx
        cmp  dl, [n_sock]
        jb   .p
.done:
        pop  es
        pop  ds
        pop  bp
        pop  di
        pop  si
        pop  dx
        pop  cx
        pop  bx
        pop  ax
        retf
