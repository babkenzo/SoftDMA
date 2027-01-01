;==========================================================================
;  PCJOY2 SUMMARY  (transient)
;  "   JOY 201  MPU 330[(?)]  IRQ 5"
;==========================================================================
joy_report:
        call rep_head
        call crlf
        call rep_cis
        call rep_cor
        mov  si, m_jpfx
        call prstr
        test byte [mapflags], M_JOY
        jz   .m
        mov  si, m_joy
        call prstr
.m:     test byte [mapflags], M_MPU
        jz   .i
        mov  si, m_mpu
        mov  ax, [k_io1]
        call rep_port
        cmp  byte [joy_mpu], 0
        jne  .i
        mov  si, m_query
        call prstr
.i:     call rep_irqln
        call crlf
        call rep_vpp
        call rep_wins
        ret

m_jpfx:    db ' ',0
