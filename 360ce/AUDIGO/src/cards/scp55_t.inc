;==========================================================================
;  SCP-55 SUMMARY + MIDI EXTRAS  (transient)
;==========================================================================
scp_report:
        call rep_head
        call crlf
        call rep_cis
        call rep_cor
; "   MPU-401 330 (UART ready)  codec 338 (responding, ID A0)  IRQ 5"
        mov  si, m_smpu
        mov  ax, [k_io1]
        call rep_port
        mov  si, m_smpuok
        cmp  byte [scp_mpu], 0
        jne  .mp
        mov  si, m_smpuno
.mp:    call prstr
        mov  si, m_scodec
        mov  ax, [k_io1]
        add  ax, 8
        call rep_port
        mov  si, m_sresp
        cmp  byte [scp_cod], 0
        jne  .cr
        mov  si, m_snoresp
.cr:    call prstr
        mov  al, [scp_cid]
        call prhex2
        mov  al, ')'
        call prchar
        call rep_irqln
        call crlf
        call rep_vpp
        call rep_wins
        call rep_obirq
        cmp  byte [o_line], 8         ; /LINE asked?
        ja   .nline
        mov  si, m_lineok
        cmp  byte [scp_line], 0
        jne  .lp
        mov  si, m_lineno
.lp:    call prstr
        mov  al, [o_line]
        call prdec99
        mov  si, m_line8
        call prstr
.nline:
        cmp  byte [o_reset], 0
        je   .nrst
        cmp  byte [scp_mpu], 0
        je   .nrst
        mov  si, m_gsreset
        call prstr
.nrst:
        ret

;==========================================================================
;  MIDI EXTRAS  (after the enable + report)
;  /MIDI=file (or /PLAY=file) and /MT32 fire a Standard MIDI File once
;  through the shared player (core/smf.inc); /SYSEX sends the
;  parsed hex bytes.  One Canvas action per run: file > SysEx > reset
;  (settled in init, before the resident bring-up could send the reset).
;==========================================================================
scp_post:
        cmp  word [o_fname], 0        ; a file here is this routine's: the
        je   .nf                      ; shared /PLAY player stays away
        mov  byte [played], 1
.nf:    cmp  byte [scp_mpu], 0
        jne  .up
        cmp  word [o_fname], 0
        jne  .nompu
        cmp  word [syx_len], 0
        jne  .nompu
        ret
.nompu:
        mov  si, m_mpudown
        call prstr
        ret
.up:
        mov  ax, [k_io1]              ; (a handoff run never ran the setup
        mov  [mpu_port], ax           ;  here: take the base from R_LEN)
        cmp  word [o_fname], 0
        jne  .file
        cmp  word [syx_len], 0
        jne  .syx
        ret
.file:
        call midi_send_file           ; prints its own verdict
        ret
.syx:
        mov  si, sysexbuf
        mov  cx, [syx_len]
        call send_raw
        mov  si, m_syx1
        call prstr
        mov  ax, [syx_len]
        call prdec16
        mov  si, m_syx2
        call prstr
        ret

m_smpu:    db '   MPU-401 ',0
m_smpuok:  db ' (UART ready)',0
m_smpuno:  db ' (no ACK)',0
m_scodec:  db '  codec ',0
m_sresp:   db ' (responding, ID ',0
m_snoresp: db ' (NOT responding, ID ',0
m_lineok:  db '   line-in pass-through ON (gain ',0
m_lineno:  db '   line-in requested but NOT confirmed (gain ',0
m_line8:   db '/8)',13,10,0
m_gsreset: db '   Sound Canvas: GS reset sent',13,10,0
m_mpudown: db '   (MPU-401 not ready - MIDI send skipped)',13,10,0
m_syx1:    db '   Sound Canvas: sent ',0
m_syx2:    db '-byte SysEx',13,10,0
n_mt32fn:  db 'MT32EMUL.MID',0
