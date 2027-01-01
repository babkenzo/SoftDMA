;==========================================================================
;  IBM AUDIO SUMMARY  (transient)
;  "   control 250h ok, data 340h ok, no IRQ"
;==========================================================================
ibm_report:
        call rep_head
        call crlf
        call rep_cis
        call rep_cor
        mov  si, m_ictl
        mov  ax, [k_io1]
        call rep_port
        mov  si, m_iok
        cmp  byte [ibm_w0], 0
        jne  .a
        mov  si, m_ino
.a:     call prstr
        mov  si, m_idata
        mov  ax, [k_io2]
        call rep_port
        mov  si, m_iok
        cmp  byte [ibm_w1], 0
        jne  .b
        mov  si, m_ino
.b:     call prstr
        call rep_irqln
        call crlf
        call rep_vpp
        call rep_wins
        call rep_obirq
        ret

m_ictl:    db '   control ',0
m_idata:   db ', data ',0
m_iok:     db 'h ok',0
m_ino:     db 'h no decode',0
