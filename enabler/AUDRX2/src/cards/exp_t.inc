;==========================================================================
;  EXP SUMMARY  (transient)
;==========================================================================
exp_report:
        call rep_head
        call crlf
        call rep_cis
        call rep_cor
; "   I/O 200-207 gameport (201 reads FF) + 250-257 MIDI, 8-bit, no IRQ"
        mov  si, m_io1
        mov  ax, [k_io1]
        call rep_port
        mov  al, '-'
        call prchar
        mov  ax, [k_io1]
        add  ax, 7
        call prhex3
        mov  si, m_io2
        mov  ax, [k_io1]
        inc  ax
        call rep_port
        mov  si, m_io3
        call prstr
        mov  al, [exp_joy]
        call prhex2
        cmp  byte [exp_midi], 0       ; gameport-only sibling: stop here
        jne  .midi
        mov  si, m_io6
        call prstr
        jmp  .tail
.midi:
        mov  si, m_io4
        mov  ax, [exp_host]
        call rep_port
        mov  al, '-'
        call prchar
        mov  ax, [exp_host]
        add  ax, 7
        call prhex3
        mov  si, m_io5
        call prstr
; "   MIDI UART 330 -> card 250 (31250 8N1, LSR 60 = ready)"
        mov  si, m_emidi
        mov  ax, [exp_host]
        call rep_port
        mov  ax, [exp_host]
        cmp  ax, [k_io2]
        je   .mnat
        mov  si, m_remap
        mov  ax, [k_io2]
        call rep_port
.mnat:
        mov  si, m_midi2
        call prstr
        mov  al, [exp_lsr]
        call prhex2
        mov  si, m_midi3
        cmp  byte [exp_lsr], 60h
        je   .mok
        mov  si, m_midi4
.mok:   call prstr
        cmp  byte [r_mfall], 0
        je   .tail
        mov  si, m_mfall
        call prstr
.tail:  call rep_vpp
        call rep_wins
        cmp  byte [exp_atcs], 0
        je   .r
        mov  si, m_atcs
        call prstr
.r:     ret

m_io1:     db '   I/O ',0
m_io2:     db ' gameport (',0
m_io3:     db ' reads ',0
m_io4:     db ') + ',0
m_io5:     db ' MIDI, 8-bit, no IRQ',13,10,0
m_io6:     db '), 8-bit, no IRQ',13,10,0
m_emidi:   db '   MIDI UART ',0
m_midi2:   db ' (31250 8N1, LSR ',0
m_midi3:   db ' = ready)',13,10,0
m_midi4:   db ' - NOT the 60h idle value)',13,10,0
m_remap:   db ' -> card ',0
m_mfall:   db '   (this PCIC has no window offset registers: MIDI stays at its'
           db 13,10,'   native base)',13,10,0
m_atcs:    db '   Note: /MIDI rides the PCIC window offset regs - CS ignores'
           db ' it.',13,10,0
