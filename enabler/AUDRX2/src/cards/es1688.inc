; Modified 2026-12-28 for RX2: Ratoc MPU selection or banner.
;==========================================================================
;  FAMILY ES1688 - RATOC REX-5571/5572, Panasonic/KME KXL-C101, Eiger
;  EPX-AA2000, IBM Portable CD-ROM.  Parent: es1688go 1.8 (lineage
;  ES1688GO.C, CS1688GO, OB1688GO).  Register model proven in all three
;  parents and LX1688GO.
;
;  Indices are CURATED per card, never read from the CIS: the 5572's CIS
;  default (22h) selects its SCSI side; the sound index 20h appears
;  nowhere in its CIS.  The OB index differs for the C101 (24h = the
;  card's self-decoded fixed 220h, verified on the 425; 20h relocatable
;  everywhere else).  The COR *base* comes from each card's CISTPL_CONFIG
;  (Eiger: 3F0h).  GPO: combo cards gating their output amp off an ES1688
;  GPO at base+7 (IBM: GPO0 high or silent).  C101/Eiger carry no JOY: the
;  C101 cannot do joystick, and the IBM box's glue decodes 201h onto its
;  FM DATA register - a game's trigger writes would scribble on the OPL.
;
;  Feature defaults per backend are the verified parents':
;    PCIC  exactly the named add-ons, or FM + MPU
;    CS    FM; /MPU opts in; /JOY folds the gameport into range 1
;    OB    everything the card supports, degrading SB > FM > MPU > JOY
;    LX    as CS: FM; /MPU takes the second window (FM stays at SB+0/+8);
;          /JOY folds the gameport into the SB window.  The COR indices
;          are LX1688GO's, proven on a 200LX: 22h for the 5572 (its CIS
;          entry), and the C101's base-select 24h-27h (220h-280h).
;==========================================================================
F_MPU   equ 01h                       ; card has a usable MPU-401
F_JOY   equ 02h                       ; card decodes a gameport at 201h

ESM_FORCED equ 0
ESM_5572   equ 1
ESM_5571   equ 2
ESM_RATOC  equ 3
ESM_C101   equ 4
ESM_EPX    equ 5
ESM_IBMCD  equ 6

; per-card results (rfam)
es_ob     equ rfam+0                  ; OB-mode COR index
es_kf     equ rfam+1                  ; F_MPU / F_JOY
es_gpo    equ rfam+2                  ; amp-enable GPO byte (FFh = none)
en_fm     equ rfam+3                  ; effective feature plan
en_mpu    equ rfam+4
en_joy    equ rfam+5
essirq    equ rfam+6                  ; ES1688 reg40 MPU IRQ code (0 = none)
r_vmaj    equ rfam+7                  ; DSP version
r_vmin    equ rfam+8
r_mpuok   equ rfam+9                  ; MPU FEh ACK seen
r_fmok    equ rfam+10                 ; OPL timer detect passed
r_nompu   equ rfam+11                 ; MPU dropped: card has no usable MPU
r_nojoy   equ rfam+12                 ; PCIC: /JOY dropped (no 201h decode)
es_n2     equ rfam+13                 ; CS: range-2 candidate count
es_r2     equ rfam+14                 ; CS: 4 x (base dw, size db, mbit db)

; model table: cor, OB cor, flags, gpo
es_models:
        db 20h, 20h, F_MPU|F_JOY, 0FFh ; 5572
        db 20h, 20h, F_MPU|F_JOY, 0FFh ; 5571
        db 20h, 20h, F_MPU|F_JOY, 0FFh ; RATOC (either)
        db 20h, 24h, 0, 0FFh           ; KXL-C101
        db 20h, 20h, 0, 0FFh           ; EPX-AA2000
        db 01h, 01h, 0, 01h            ; IBM CD-ROM combo

; ---- es_setup ------------------------------------------------------------
es_setup:
        push bx
        push si
        mov  al, [o_irq]              ; IRQ: /I, default 5
        cmp  al, 0FFh
        jne  .i1
        mov  al, 5
.i1:    mov  [k_irq], al
        mov  ax, [o_mpu]              ; MPU port must be 3x0h
        and  ax, 0FF0Fh
        cmp  ax, 0300h
        je   .mok
        mov  al, E_MPU
        jmp  .bad
.mok:
        ; ---- identity -> COR indices, flags, GPO ----------------------------
        mov  bl, [k_model]
        or   bl, bl
        jnz  .known
        mov  al, [o_cfg]              ; /FORCE: /C index (default 20h)
        or   al, al
        jnz  .fc
        mov  al, 20h
.fc:    mov  [k_cor], al
        mov  [es_ob], al
        mov  byte [es_kf], F_MPU|F_JOY
        mov  byte [es_gpo], 0FFh
        jmp  .plan
.known: dec  bl
        xor  bh, bh
        shl  bx, 1
        shl  bx, 1
        mov  al, [es_models+bx]
        mov  [k_cor], al
        mov  al, [es_models+bx+1]
        mov  [es_ob], al
        mov  al, [es_models+bx+2]
        mov  [es_kf], al
        mov  al, [es_models+bx+3]
        mov  [es_gpo], al
        cmp  byte [cur_mode], MODE_OB
        jne  .lxc
        mov  al, [es_ob]
        mov  [k_cor], al
        jmp  .plan
.lxc:   cmp  byte [cur_mode], MODE_LX
        jne  .plan
        call es_lxcor                 ; the indices proven on the palmtop
        jc   .bad
.plan:
        ; ---- feature plan per backend ----------------------------------------
        mov  al, [cur_mode]
        cmp  al, MODE_CS
        je   .pcs
        cmp  al, MODE_LX              ; LX: as CS (two windows, no span)
        je   .pcs
        cmp  al, MODE_OB
        je   .pob
        mov  al, [o_fmon]             ; PCIC: named add-ons, or FM + MPU
        or   al, [o_mpuon]
        or   al, [o_joyon]
        jnz  .named
        mov  byte [en_fm], 1
        mov  byte [en_mpu], 1
        mov  byte [en_joy], 0
        jmp  .subs
.named: mov  al, [o_fmon]
        mov  [en_fm], al
        mov  al, [o_mpuon]
        mov  [en_mpu], al
        mov  al, [o_joyon]
        mov  [en_joy], al
        jmp  .subs
.pcs:   mov  byte [en_fm], 1          ; CS: FM; /MPU opts in; /JOY folds
        mov  al, [o_mpuon]
        mov  [en_mpu], al
        mov  al, [o_joyon]
        mov  [en_joy], al
        jmp  .subs
.pob:   mov  byte [en_fm], 1          ; OB: everything, card flags gate
        mov  byte [en_mpu], 1
        mov  byte [en_joy], 1
.subs:  cmp  byte [o_nofm], 0
        je   .s1
        mov  byte [en_fm], 0
.s1:    cmp  byte [o_nompu], 0
        je   .s2
        mov  byte [en_mpu], 0
.s2:    cmp  byte [o_nojoy], 0
        je   .s3
        mov  byte [en_joy], 0
.s3:    ; ---- card capability ---------------------------------------------------
        test byte [es_kf], F_MPU      ; no MIDI jack, or the port aliases
        jnz  .c1
        cmp  byte [en_mpu], 0
        je   .c1
        mov  byte [en_mpu], 0
        mov  byte [r_nompu], 1
.c1:    test byte [es_kf], F_JOY      ; glue can't decode 201h
        jnz  .c2
        cmp  byte [en_joy], 0
        je   .c2
        mov  byte [en_joy], 0
        cmp  byte [cur_mode], MODE_PCIC
        jne  .c2
        mov  byte [r_nojoy], 1        ; PCIC asked by name: say why
.c2:
        cmp  byte [cur_mode], MODE_PCIC
        jne  .cs2
        call es_pcchk                 ; PCIC port sanity
        jc   .bad
.cs2:   cmp  byte [cur_mode], MODE_CS
        jne  .ok
        call es_cslist                ; CS range-2 candidates
.ok:    pop  si
        pop  bx
        clc
        ret
.bad:   pop  si
        pop  bx
        stc
        ret

; ---- es_lxcor: the COR index LX1688GO proved on the 200LX.  The 5572 ran
;      there on 22h, its CIS's sound + SCSI entry (20h, the sound-only index
;      the other backends use, has not been tried on the palmtop).  The
;      C101's index picks its SB base there: 24h-27h = 220h/240h/260h/280h.
;      Other cards keep the table's index. ------------------------------
es_lxcor:
        mov  bl, [k_model]
        cmp  bl, ESM_5572
        jne  .c101
        mov  byte [k_cor], 22h
        clc
        ret
.c101:  cmp  bl, ESM_C101
        jne  .ok
        mov  ax, [o_sb]
        sub  ax, 220h
        jb   .bad
        cmp  ax, 60h
        ja   .bad
        test al, 1Fh
        jnz  .bad
        mov  cl, 5
        shr  ax, cl
        add  al, 24h
        mov  [k_cor], al
.ok:    clc
        ret
.bad:   mov  al, E_SBLX
        stc
        ret

; ---- es_pcchk: PCIC window sanity (the ES1688GO.C checks) -----------------
es_pcchk:
        mov  ax, [o_sb]
        cmp  ax, 200h
        jb   .badsb
        add  ax, 15
        jc   .badsb
        cmp  ax, PCIC_BASE
        jb   .v2
.badsb: mov  al, E_SB
        stc
        ret
.v2:    cmp  byte [en_fm], 0
        je   .v3
        mov  ax, [o_fm]
        cmp  ax, 200h
        jb   .badfm
        add  ax, 3
        jc   .badfm
        cmp  ax, PCIC_BASE
        jb   .v3
.badfm: mov  al, E_FM
        stc
        ret
.v3:    xor  ax, ax
        call es_plan                  ; overlap: w0s <= w1e && w1s <= w0e
        cmp  byte [pl_n], 2
        jb   .ok
        mov  ax, [pl_base+2]
        add  ax, [pl_size+2]
        dec  ax                       ; w1e
        cmp  ax, PCIC_BASE
        jb   .v4
        mov  al, E_WIN
        stc
        ret
.v4:    cmp  [pl_base], ax
        ja   .ok
        mov  ax, [pl_base]
        add  ax, [pl_size]
        dec  ax                       ; w0e
        cmp  [pl_base+2], ax
        ja   .ok
        mov  al, E_WOVL
        stc
        ret
.ok:    clc
        ret

; ---- es_cslist: the CS range-2 candidates, most generous first.  FM by
;      default; MPU swaps it in after first trying a span covering both
;      (works on hosts whose I/O pool has no holes between them).  4-port
;      FM first (ESFM native needs +2/+3), then the AdLib-only 2. --------
es_cslist:
        push di
        mov  di, es_r2
        mov  byte [es_n2], 0
        cmp  byte [en_mpu], 0
        je   .fmq
        cmp  byte [en_fm], 0
        je   .mpu
        mov  ax, [o_fm]               ; span only if the geometry is sane
        sub  ax, [o_mpu]
        jbe  .mpu                     ; FM not above MPU
        cmp  ax, 0F0h
        ja   .mpu                     ; size byte would overflow
        add  al, 4
        mov  cl, al
        mov  ah, M_FM|M_MPU
        mov  bx, [o_mpu]
        call .put                     ; MPU..FM+3
        sub  cl, 2
        call .put                     ; MPU..FM+1
.mpu:   mov  bx, [o_mpu]
        mov  cl, 2
        mov  ah, M_MPU
        call .put
        jmp  .none
.fmq:   cmp  byte [en_fm], 0
        je   .none
        mov  bx, [o_fm]
        mov  cl, 4
        mov  ah, M_FM
        call .put
        mov  cl, 2
        call .put
.none:  xor  bx, bx
        xor  cl, cl
        xor  ah, ah
        call .put
        pop  di
        ret
.put:   mov  [di], bx
        mov  [di+2], cl
        mov  [di+3], ah
        add  di, 4
        inc  byte [es_n2]
        ret

; ---- es_plan: AX = try ----------------------------------------------------
es_plan:
        push bx
        push cx
        push dx
        push si
        push ax
        call plan_clear
        mov  byte [pl_r03], 70h       ; IRQ always steered (default 5)
        mov  al, [k_cor]
        mov  [pl_pccor], al           ; plain index: no level bit on the PCIC
        mov  [pl_lxcor], al           ; ...nor on the LX (LX1688GO)
        or   al, 40h
        mov  [pl_cscor], al           ; CS: index | level IRQ
        mov  al, [es_ob]
        cmp  byte [o_pulse], 0
        jne  .obp
        or   al, 40h                  ; OB: LevlREQ unless /P
.obp:   mov  [pl_obcor], al
        mov  word [pl_irqmsk], 06A0h  ; IRQs 5,7,9,10 (MPU-routable)
        pop  ax
        mov  bl, [cur_mode]
        cmp  bl, MODE_CS
        je   .cs
        or   ax, ax
        jz   .t0
        jmp  .end
.t0:    cmp  bl, MODE_OB
        je   .ob
        cmp  bl, MODE_LX
        je   .lx
        ; ---- PCIC: win0 = SB block (with /JOY stretched down over 201h, so
        ;      the gameport runs alongside FM and MPU); win1 spans FM/MPU.
        mov  si, [o_sb]
        mov  cx, 16
        xor  ah, ah
        cmp  byte [en_joy], 0
        je   .p0
        mov  cx, si
        add  cx, 16
        sub  cx, 200h
        mov  si, 200h
        mov  ah, M_JOY
.p0:    xor  al, al
        xor  dx, dx
        call plan_add
        mov  si, 3FFh                 ; win1 = [lo, hi] over MPU and FM
        mov  bx, 200h
        xor  ah, ah
        cmp  byte [en_mpu], 0
        je   .p1
        or   ah, M_MPU
        mov  si, [o_mpu]
        mov  bx, si
        inc  bx
.p1:    cmp  byte [en_fm], 0
        je   .p2
        or   ah, M_FM
        mov  cx, [o_fm]
        cmp  cx, si
        jae  .p1a
        mov  si, cx
.p1a:   add  cx, 3                    ; FM is a 4-PORT window (388-38Bh): the
        cmp  cx, bx                   ; ESFM enable lives at +2/+3; the old
        jbe  .p2                      ; 2-port window made game ESFM silent
        mov  bx, cx
.p2:    or   ah, ah
        jz   .ok
        mov  cx, bx
        sub  cx, si
        inc  cx
        xor  al, al
        call plan_add
        jmp  .ok
.lx:    ; ---- LX: window 9 = SB block (with /JOY stretched down over 201h);
        ;      window 10 = the MPU-401 if asked, else FM at 388h.  One window
        ;      can't span both: every power-of-two window over 330h-38Bh
        ;      reaches COM1 at 3F8h.
        mov  si, [o_sb]
        mov  cx, 16
        xor  ah, ah
        cmp  byte [en_joy], 0
        je   .l0
        mov  cx, si
        add  cx, 16
        sub  cx, 200h
        mov  si, 200h
        mov  ah, M_JOY
.l0:    xor  al, al
        xor  dx, dx
        call plan_add
        cmp  byte [en_mpu], 0
        je   .l1
        mov  si, [o_mpu]
        mov  cx, 2
        mov  ax, (M_MPU << 8) | PA_OPT
        mov  dx, s_mpu
        call plan_add
        jmp  .ok
.l1:    cmp  byte [en_fm], 0
        je   .ok
        mov  si, [o_fm]
        mov  cx, 4
        mov  ax, (M_FM << 8) | PA_OPT
        mov  dx, s_fm
        call plan_add
        jmp  .ok
.ob:    ; ---- OB: one small window each, SB required -------------------------
        mov  si, [o_sb]
        mov  cx, 16
        xor  ax, ax
        xor  dx, dx
        call plan_add
        cmp  byte [en_fm], 0
        je   .o1
        mov  si, [o_fm]
        mov  cx, 4
        mov  ax, (M_FM << 8) | PA_OPT
        mov  dx, s_fm
        call plan_add
.o1:    cmp  byte [en_mpu], 0
        je   .o2
        mov  si, [o_mpu]
        mov  cx, 2
        mov  ax, (M_MPU << 8) | PA_OPT
        mov  dx, s_mpu
        call plan_add
.o2:    cmp  byte [en_joy], 0
        je   .ok
        mov  si, 201h
        mov  cx, 1
        mov  ax, (M_JOY << 8) | PA_OPT
        mov  dx, s_joy
        call plan_add
        jmp  .ok
.cs:    ; ---- CS: try t -> (fold, range-2 candidate) --------------------------
        mov  cl, [es_n2]
        xor  ch, ch
        mov  dl, 0                    ; fold
        test byte [en_joy], 0FFh
        jz   .nf
        cmp  word [o_sb], 2F0h        ; the fold is one range whose size is
        jae  .nf2                     ; a byte: SB 2F0h+ cannot fold
        mov  cl, [es_n2]
        cmp  ax, cx
        jae  .unf
        mov  dl, 1
        jmp  .pick
.unf:   sub  ax, cx
        jmp  .nf
.nf2:   mov  cl, [es_n2]
.nf:    cmp  ax, cx
        jae  .end
.pick:  mov  bx, ax
        shl  bx, 1
        shl  bx, 1
        add  bx, es_r2
        mov  si, [o_sb]
        mov  cx, 16
        xor  ah, ah
        or   dl, dl
        jz   .c1
        mov  cx, si                   ; SB + gameport in one 48-byte range
        add  cx, 16
        sub  cx, 200h
        mov  si, 200h
        mov  ah, M_JOY
.c1:    xor  al, al
        xor  dx, dx
        call plan_add
        mov  cl, [bx+2]
        or   cl, cl
        jz   .ok
        xor  ch, ch
        mov  si, [bx]
        mov  ah, [bx+3]
        xor  al, al
        call plan_add
.ok:    pop  si
        pop  dx
        pop  cx
        pop  bx
        clc
        ret
.end:   pop  si
        pop  dx
        pop  cx
        pop  bx
        stc
        ret

; ---- es_bring: ES1688 bring-up at [o_sb] with this run's mapflags --------
es_bring:
        mov  al, [k_irq]
        cmp  byte [cur_mode], MODE_CS
        jne  .i
        mov  al, [r_irq]              ; CS: what the stack granted
.i:     call essirq_calc              ; FFh -> essirq 0 (no MPU routing)
        jmp  es_chip

;==========================================================================
;  SHARED ES1688 BRING-UP  (resident: the CS hot-plug path runs it too)
;  in:  [o_sb]/[o_fm]/[o_mpu], [mapflags], [essirq], [es_gpo],
;       [o_gpoov]/[o_gpoval], [o_tone]
;  out: CF set = DSP reset failed (nothing else done);
;       [r_vmaj]/[r_vmin]/[r_mpuok]/[r_fmok]
;==========================================================================
es_chip:
        push ax
        push bx
        push cx
        push dx
        push si
        push bp
        call dsp_reset
        jnc  .up
        jmp  .dead
.up:
        mov  al, 0E1h                 ; DSP version
        call dsp_cmd
        call dsp_get
        mov  [r_vmaj], al
        call dsp_get
        mov  [r_vmin], al

        ; unmute: SB Pro mixer master/FM/voice
        mov  al, 22h
        mov  ah, 0DDh
        call mix_write
        mov  al, 26h
        mov  ah, 0DDh
        call mix_write
        mov  al, 04h
        mov  ah, 0DDh
        call mix_write

        ; ES1688 ext mode + mixer reg 40h: bit1=OPL enable, bit0=legacy
        ; 388h/gameport decode, bits[4:3]=MPU port, bits[7:5]=MPU IRQ.
        mov  al, 0C6h                 ; extended commands on
        call dsp_cmd
        mov  al, 40h
        call mix_read                 ; AL = current mixer 40h
        and  al, 04h                  ; preserve bit2
        or   al, 02h                  ; ESFM/OPL enable
        test byte [mapflags], M_FM|M_JOY
        jz   .no40leg
        or   al, 01h                  ; legacy 388h + gameport decode
.no40leg:
        test byte [mapflags], M_MPU
        jz   .no40mpu
        mov  ah, [essirq]
        ; RX2: REX-5572 PCIC I5. Keep the socket on 5. Select code 4
        ; for the ESS MIDI receive pin. MIDI OUT uses polling at 330h.
        cmp  byte [cur_mode], MODE_PCIC
        jne  .rx2done
        cmp  byte [k_model], ESM_5572
        jne  .rx2done
        cmp  ah, 5
        jne  .rx2done
        mov  ah, 4
.rx2done:
        or   ah, ah
        jz   .no40mpu
        mov  cl, 5
        shl  ah, cl                   ; IRQ code -> bits 7:5
        or   al, ah
        mov  bx, [o_mpu]
        and  bl, 0F0h
        shr  bl, 1                    ; (mpu & F0) >> 1 == port nibble << 3
        or   al, bl
.no40mpu:
        mov  ah, al
        mov  al, 40h
        call mix_write

        ; ---- MPU sanity: UART reset, expect FEh ACK ----------------------
        mov  byte [r_mpuok], 0
        test byte [mapflags], M_MPU
        jz   .nompu
        cmp  byte [essirq], 0
        je   .nompu
        call es_mpuprobe
        jc   .nompu
        mov  byte [r_mpuok], 1
.nompu:

        ; ---- box amp-enable via ES1688 GPO (port base+7) -----------------
        cmp  byte [o_gpoov], 0
        je   .gman
        mov  al, [o_gpoval]
        jmp  .gwr
.gman:
        mov  al, [es_gpo]
        cmp  al, 0FFh
        je   .gdone
.gwr:
        mov  dx, [o_sb]
        add  dx, 7
        out  dx, al
.gdone:

        ; ---- OPL presence at the dedicated FM port (timer test) ----------
        mov  byte [r_fmok], 0
        test byte [mapflags], M_FM
        jz   .nofm
        call es_fmdet
        jc   .nofm
        mov  byte [r_fmok], 1
.nofm:
        cmp  byte [o_tone], 0
        je   .fine
        call es_tone
.fine:
        pop  bp
        pop  si
        pop  dx
        pop  cx
        pop  bx
        pop  ax
        clc
        ret
.dead:
        pop  bp
        pop  si
        pop  dx
        pop  cx
        pop  bx
        pop  ax
        stc
        ret

; ---- essirq_calc: AL = IRQ -> [essirq] (ES1688 reg40 code; 0 = no MPU) --
essirq_calc:
        push ax
        mov  ah, 4
        cmp  al, 9
        je   .set
        mov  ah, 5
        cmp  al, 5
        je   .set
        mov  ah, 6
        cmp  al, 7
        je   .set
        mov  ah, 7
        cmp  al, 10
        je   .set
        mov  ah, 0
.set:   mov  [essirq], ah
        pop  ax
        ret

; ---- DSP helpers (base in [o_sb]) ---------------------------------------
dsp_reset:                            ; CF set = no AAh handshake
        mov  dx, [o_sb]
        add  dx, 6
        mov  al, 1
        out  dx, al
        mov  cx, 200
.d1:    loop .d1
        xor  al, al
        out  dx, al
        mov  bx, 4000
.poll:
        mov  dx, [o_sb]
        add  dx, 0Eh
        in   al, dx
        test al, 80h
        jnz  .avail
        dec  bx
        jnz  .poll
        stc
        ret
.avail:
        mov  dx, [o_sb]
        add  dx, 0Ah
        in   al, dx
        cmp  al, 0AAh
        jne  .bad
        clc
        ret
.bad:   stc
        ret

dsp_cmd:                              ; AL = command
        push bx
        push dx
        mov  bl, al
        mov  dx, [o_sb]
        add  dx, 0Ch
        push cx
        mov  cx, 10000
.w:
        in   al, dx
        test al, 80h
        jz   .go
        loop .w
.go:
        mov  al, bl
        out  dx, al
        pop  cx
        pop  dx
        pop  bx
        ret

dsp_get:                              ; -> AL (FFh on timeout)
        push cx
        push dx
        mov  cx, 10000
.w:
        mov  dx, [o_sb]
        add  dx, 0Eh
        in   al, dx
        test al, 80h
        jnz  .rd
        loop .w
        mov  al, 0FFh
        jmp  .r
.rd:
        mov  dx, [o_sb]
        add  dx, 0Ah
        in   al, dx
.r:
        pop  dx
        pop  cx
        ret

mix_read:                             ; AL = index -> AL = value
        push dx
        mov  dx, [o_sb]
        add  dx, 4
        out  dx, al
        call iod
        inc  dx
        in   al, dx
        pop  dx
        ret

mix_write:                            ; AL = index, AH = value
        push dx
        mov  dx, [o_sb]
        add  dx, 4
        out  dx, al
        call iod
        inc  dx
        mov  al, ah
        out  dx, al
        call iod
        pop  dx
        ret


; ---- es_fmw: AL = OPL reg, AH = value, at the dedicated port [o_fm] ---
es_fmw:
        push cx
        push dx
        mov  dx, [o_fm]
        out  dx, al
        mov  cx, 8
        call iodn
        inc  dx
        mov  al, ah
        out  dx, al
        mov  cx, 30
        call iodn
        pop  dx
        pop  cx
        ret

; ---- es_fmdet: classic AdLib timer-1 test at [o_fm].  CF clear = OPL. --
es_fmdet:
        push bx
        push cx
        push dx
        mov  al, 04h
        mov  ah, 60h                  ; mask both timers
        call es_fmw
        mov  al, 04h
        mov  ah, 80h                  ; reset IRQ flags
        call es_fmw
        mov  dx, [o_fm]
        in   al, dx
        mov  bl, al                   ; status before
        mov  al, 02h
        mov  ah, 0FFh                 ; timer 1 preset
        call es_fmw
        mov  al, 04h
        mov  ah, 21h                  ; start timer 1
        call es_fmw
        mov  cx, 200
        call iodn
        mov  dx, [o_fm]
        in   al, dx
        mov  bh, al                   ; status after
        mov  al, 04h
        mov  ah, 60h
        call es_fmw
        mov  al, 04h
        mov  ah, 80h
        call es_fmw
        and  bl, 0E0h
        jnz  .no
        and  bh, 0E0h
        cmp  bh, 0C0h
        jne  .no
        clc
        jmp  .r
.no:    stc
.r:     pop  dx
        pop  cx
        pop  bx
        ret

; ---- es_tone: the OB1688GO "ding" via SB-base FM.  Silent modulator +
;      full carrier with a bell envelope (attack F, decay 5, sustain 7,
;      RELEASE 7) - the nonzero release is what lets a bare key-off ring
;      out naturally instead of droning forever (the old sustained-organ
;      patch had release 0 - learned the loud way). ----------------------
es_tone:
        push ax
        push bx
        push cx
        push dx
        push si
        mov  si, es_tonetab
        mov  cx, (es_tonetab_end - es_tonetab) / 2
        call es_fmregs
        mov  bx, 25                   ; ~1 s: 25 x ~40 ms of port-80 reads
.td:
        mov  cx, 40000
.td2:
        in   al, 80h
        loop .td2
        dec  bx
        jnz  .td
        mov  si, es_toneoff
        mov  cx, (es_toneoff_end - es_toneoff) / 2
        call es_fmregs
        pop  si
        pop  dx
        pop  cx
        pop  bx
        pop  ax
        ret

es_fmregs:                              ; write CX (addr,data) pairs from SI
        mov  dx, [o_sb]
        lodsb
        out  dx, al                   ; FM address
        call iod
        inc  dx
        lodsb
        out  dx, al                   ; FM data
        call iod
        call iod
        call iod
        loop es_fmregs
        ret

es_tonetab: db 20h,01h, 40h,3Fh, 60h,0F5h, 80h,77h    ; modulator: silent, mult 1
         db 23h,01h, 43h,00h, 63h,0F5h, 83h,77h    ; carrier: full, bell env
         db 0C0h,01h, 0BDh,00h                      ; additive, rhythm off
         db 0A0h,41h, 0B0h,32h                      ; F-num + key-on
es_tonetab_end:
es_toneoff: db 0B0h,12h                                ; key-off; release 7 rings out
es_toneoff_end:

; ---- es_mpuprobe: UART-mode reset at [o_mpu], expect FEh ACK.  CF=fail.
;      Historical note: CARDGO 1.0/1.1 shipped a one-instruction bug here
;      that impersonated a hardware mystery across three machines: the DX
;      reload between the FEh compare and its branch used INC, which
;      rewrites ZF, so the branch tested INC's flags - every ACK was read
;      (consumed!) and then discarded, and the probe timed out on the
;      now-empty FIFO.  OB1688GO's original used a flag-preserving MOV.
;      Full forensic log: doc/DERIVATION.md 2026-07-18.  Keep conditional
;      branches IMMEDIATELY after their compare. --------------------------
es_mpuprobe:
        mov  dx, [o_mpu]
        inc  dx
        mov  bp, 2000h
.dw:                                  ; wait for DRR (command register free)
        in   al, dx
        test al, 40h
        jz   .cmd
        dec  bp
        jnz  .dw
        stc
        ret
.cmd:
        mov  al, 0FFh                 ; UART reset
        out  dx, al
        mov  bp, 8000h
.dr:                                  ; wait for DSR (data ready)
        in   al, dx
        test al, 80h
        jz   .rd
        dec  bp
        jnz  .dr
        stc
        ret
.rd:
        mov  dx, [o_mpu]
        in   al, dx
        cmp  al, 0FEh
        je   .got                     ; branch FIRST: restoring DX with INC
        mov  dx, [o_mpu]              ; would clobber the compare's ZF (the
        inc  dx                       ; CARDGO 1.0/1.1 bug - every ACK was
        dec  bp                       ; read, consumed, and then discarded)
        jnz  .dr
        stc
        ret
.got:
        clc
        ret

