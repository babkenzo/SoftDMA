;==========================================================================
;  FAMILY SCP - Roland SCP-55.  Parent: scp55-enabler (SCP55GO 2.3,
;  lineage GSGO 1.x).
;
;  MANFID C00C/0001, VERS_1 "Roland" "PCMCIA Sound Card".  Config registers
;  at attribute 400h.  The COR index picks the I/O base:
;      idx 1 = 330h (default)   idx 2 = 370h   idx 3 = 3B0h   idx 4 = 3F0h
;  (3F0h would span COM1 at 3F8h - refused by every backend here.)
;  One 16-byte block at the base: MPU-401 UART at +0/+1 (the onboard GS
;  Sound Canvas), CS4231A IAR/IDR at +8/+9 (not the textbook +4).  The
;  codec powers up muted; the synth reaches the output through the
;  codec's Aux inputs, so the un-mute is what makes it audible.  IRQs
;  {5,7,9,10,11,12}; IREQ# is wired to the MPU UART; game MIDI is
;  output-only and needs none (/I=0).  /MPU= selects the base.
;  No OB backend: on an OmniBook 425 the card answers only its even
;  registers (330h, 338h live; 331h and 339h float - measured 2026-09-30
;  with SCP55GO 2.3 and AUDIGO alike), so the MPU cannot be driven and the
;  codec cannot be un-muted.  SCP55GO's 425 run in July confirmed only the
;  enable.
;  LX (HP 100LX/200LX): the palmtop's slot is 8-bit itself, so every
;  register answers; the block takes one 16-byte window, and 3B0h is
;  refused there (the palmtop's display registers).
;==========================================================================
scp_cod   equ rfam+0                  ; 1 = codec un-mute verified
scp_cid   equ rfam+1                  ; I12 chip ID
scp_line  equ rfam+2                  ; 1 = /LINE landed
scp_mpu   equ rfam+3                  ; 1 = UART mode ACK seen
scp_lreg  equ rfam+4

scp_irqs: db 5, 7, 9, 10, 11, 12, 0
scp_bases: dw 0330h, 0370h, 03B0h, 03F0h, 0

scp_setup:
        push si
        mov  al, [o_irq]              ; IRQ: default 5, 0 = none
        cmp  al, 0FFh
        jne  .i1
        mov  al, 5
.i1:    or   al, al
        jnz  .i2
        mov  al, 0FFh
        jmp  .i3
.i2:    mov  si, scp_irqs
        call irq_in
        jnc  .i3
        mov  al, E_IRQ
        jmp  .bad
.i3:    mov  [k_irq], al
        mov  ax, [o_mpu]              ; base -> COR index
        mov  si, scp_bases
        mov  cl, 1
.b:     cmp  word [si], 0
        je   .badb
        cmp  ax, [si]
        je   .bok
        add  si, 2
        inc  cl
        jmp  .b
.badb:  mov  al, E_MPU
        jmp  .bad
.bok:   mov  [k_io1], ax
        mov  [k_cor], cl
        mov  [mpu_port], ax
        pop  si
        clc
        ret
.bad:   pop  si
        stc
        ret

scp_plan:
        or   ax, ax
        jz   .t0
        stc
        ret
.t0:    push si
        push cx
        push dx
        call plan_clear
        mov  al, [k_cor]
        mov  [pl_pccor], al           ; PCIC: plain index (as the verified C)
        mov  [pl_lxcor], al           ; LX: plain as well
        or   al, 40h
        mov  [pl_obcor], al
        mov  [pl_cscor], al
        mov  byte [pl_lines], 16      ; per CIS
        mov  word [pl_irqmsk], 1EA0h  ; 5,7,9,10,11,12 (the CIS set)
        mov  si, [k_io1]
        mov  cx, 16
        mov  ax, (M_MPU << 8) | PA_A10
        xor  dx, dx
        call plan_add
        pop  dx
        pop  cx
        pop  si
        clc
        ret

;  Codec un-mute (write-verified, retried ms-paced), optional line-in
;  pass-through, then the UART enters UART mode; /RESET sends the GS
;  Reset.  CF = the codec never verified (the MPU may still be fine).
scp_bring:
        push ax
        push cx
        push si
        mov  ax, [k_io1]
        mov  [mpu_port], ax
        add  ax, 8
        mov  [cbase], ax
        call ccwait                   ; cold power-on calibration (~20 ms+)
        mov  byte [cc_slow], 0
        call scp_unmute
        call scp_verify
        jnc  .cok
        mov  byte [cc_slow], 1        ; retry ms-paced (cold-codec quirk)
        call scp_unmute
        call scp_verify
        jc   .cbad
.cok:   mov  byte [scp_cod], 1
.cbad:
        mov  al, 0Ch                  ; I12: chip ID (CS4231A: 8Ah/0A0h)
        call ccget
        mov  [scp_cid], al
        cmp  byte [o_line], 8         ; /LINE asked?  (0FFh = off)
        ja   .noline
        call scp_line_in
.noline:
        call scp_mpuinit              ; UART mode + ACK verdict
        cmp  byte [scp_mpu], 0
        je   .done
        cmp  byte [o_reset], 0        ; /RESET: standard GS Reset SysEx
        je   .done
        mov  si, gs_reset
        mov  cx, GSRLEN
        call send_raw
.done:
        cmp  byte [scp_cod], 1        ; CF = codec never verified
        pop  si
        pop  cx
        pop  ax
        ret

; ---- scp_unmute: DAC L/R at 0 dB; Aux1/Aux2 UN-muted at 0 dB (the synth
;      reaches the output through them).  The CS4231 aux gain field is
;      inverted (08h = 0 dB, 00h = max +12 dB, 1.5 dB/step); louder
;      defaults were tried on headphones and 0 dB was the keeper. -------
AUXGAIN equ 08h                       ; 0 dB
scp_unmute:
        push ax
        mov  al, 06h                  ; L DAC out: unmute, 0 dB
        xor  ah, ah
        call ccput
        mov  al, 07h                  ; R DAC out
        xor  ah, ah
        call ccput
        mov  al, 02h                  ; L/R Aux1: unmute, 0 dB
        mov  ah, AUXGAIN
        call ccput
        mov  al, 03h
        mov  ah, AUXGAIN
        call ccput
        mov  al, 04h                  ; L/R Aux2: unmute, 0 dB
        mov  ah, AUXGAIN
        call ccput
        mov  al, 05h
        mov  ah, AUXGAIN
        call ccput
        pop  ax
        ret

; ---- scp_verify: the Aux readback AND the chip-ID nibble (I12 = xAh),
;      belt and braces against a floating bus.  CF clear = it landed. ----
scp_verify:
        push ax
        mov  al, 02h
        call ccget
        and  al, 9Fh                  ; unmuted at AUXGAIN
        cmp  al, AUXGAIN
        jne  .bad
        mov  al, 0Ch                  ; I12 chip ID: low nibble Ah
        call ccget
        and  al, 0Fh
        cmp  al, 0Ah
        jne  .bad
        pop  ax
        clc
        ret
.bad:   pop  ax
        stc
        ret

; ---- scp_line_in: line-in pass-through.  I18/I19 exist only in MODE2
;      (I12 bit6), which a cold codec can silently drop - set it with
;      verify + ms-paced retries, then write the gain.  User gain 0..8
;      (0 = 0 dB .. 8 = +12 dB); the field is inverted: reg = 8 - gain. -
scp_line_in:
        push ax
        push cx
        mov  cx, 4
.m2:
        mov  al, 0Ch
        call ccget
        mov  ah, al
        or   ah, 40h                  ; MODE2 enable
        mov  al, 0Ch
        call ccput_mce
        mov  al, 0Ch
        call ccget
        test al, 40h
        jnz  .m2ok
        mov  byte [cc_slow], 1        ; not latching: go ms-paced
        loop .m2
        jmp  .out                     ; MODE2 never latched
.m2ok:
        mov  al, 8
        sub  al, [o_line]
        mov  [scp_lreg], al
        mov  ah, al
        mov  al, 12h                  ; I18: left Line in - unmute + gain
        call ccput
        mov  ah, [scp_lreg]
        mov  al, 13h                  ; I19: right Line in
        call ccput
        mov  al, 12h
        call ccget
        and  al, 9Fh
        cmp  al, [scp_lreg]
        jne  .out
        mov  byte [scp_line], 1
.out:
        pop  cx
        pop  ax
        ret

; ---- scp_mpuinit: reset (best-effort - its ACK timing varies and a
;      re-run may already be in UART mode), flush pending bytes, then
;      enter UART mode - the 3Fh command's 0FEh ACK is the reliable
;      readiness signal.  (Keep the cmp/jne ADJACENT - the MPU-(?)
;      lesson.) ---------------------------------------------------------
scp_mpuinit:
        push ax
        push cx
        push dx
        call mpu_wrrdy
        jc   .norst
        mov  dx, [mpu_port]
        inc  dx
        mov  al, 0FFh                 ; reset command
        out  dx, al
.norst:
        mov  ax, 40
        call ms_delay
        mov  cx, 16                   ; flush anything pending (old ACKs)
.fl:
        mov  dx, [mpu_port]
        inc  dx
        in   al, dx
        test al, 80h                  ; DSR set = nothing more to read
        jnz  .fldone
        mov  dx, [mpu_port]
        in   al, dx
        loop .fl
.fldone:
        call mpu_wrrdy
        jc   .bad
        mov  dx, [mpu_port]
        inc  dx
        mov  al, 3Fh                  ; enter UART mode
        out  dx, al
        call mpu_rdrdy
        jc   .bad
        mov  dx, [mpu_port]
        in   al, dx                   ; the ACK byte
        cmp  al, 0FEh
        jne  .bad
        mov  byte [scp_mpu], 1
.bad:
        pop  dx
        pop  cx
        pop  ax
        ret

; The GS Reset is an 11-byte published-standard command from the Roland GS
; spec (a protocol constant, like the MPU 0FFh reset - not vendor content).
gs_reset: db 0F0h,41h,10h,42h,12h,40h,00h,7Fh,00h,41h,0F7h
GSRLEN   equ  $-gs_reset
