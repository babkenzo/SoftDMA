;==========================================================================
;  ES1688 SUMMARY  (the ES1688GO output design)
;==========================================================================
es_report:
        cmp  byte [r_stage], ST_CHIP
        jne  .alive
        mov  si, m_nodsp              ; configured but no DSP handshake
        call prstr
        mov  ax, [o_sb]
        call prhex3
        call crlf
        ret
.alive:
; line 1: <name>[ (FORCED)]: socket n[ (auto)]  DSP vM.mm
        call rep_head
        mov  si, m_dspv
        call prstr
        mov  al, [r_vmaj]
        add  al, '0'
        call prchar
        mov  al, '.'
        call prchar
        mov  al, [r_vmin]
        call prdec2
        call crlf
        call rep_cis
        call rep_cor
; line 4: "   SB 220  FM 388[(?)]  MPU 330[(?)]  JOY 201  IRQ n"
        mov  si, m_sb
        mov  ax, [o_sb]
        call rep_port
        test byte [mapflags], M_FM
        jz   .f4
        mov  si, m_fm
        mov  ax, [o_fm]
        call rep_port
        cmp  byte [r_fmok], 0
        jne  .f4
        mov  si, m_query
        call prstr
.f4:
        test byte [mapflags], M_MPU
        jz   .m4
        mov  si, m_mpu
        mov  ax, [o_mpu]
        call rep_port
        cmp  byte [r_mpuok], 0
        jne  .m4
        mov  si, m_query
        call prstr
.m4:
        test byte [mapflags], M_JOY
        jz   .j4
        mov  si, m_joy
        call prstr
.j4:
        cmp  byte [rep_irq], 0FFh
        je   .i4
        mov  si, m_irq
        call prstr
        mov  al, [rep_irq]
        call prdec99
.i4:
        call crlf
        call rep_vpp
        call rep_wins
; optional: "   amp-enable: GPO 227h <- nn[ (override)]"
        cmp  byte [o_gpoov], 0
        jne  .g6
        cmp  byte [es_gpo], 0FFh
        je   .g6done
.g6:
        mov  si, m_amp
        mov  ax, [o_sb]
        add  ax, 7
        call rep_port
        mov  si, m_arrow
        call prstr
        mov  al, [o_gpoval]
        cmp  byte [o_gpoov], 0
        jne  .gv
        mov  al, [es_gpo]
.gv:
        call prhex2
        cmp  byte [o_gpoov], 0
        je   .g6nl
        mov  si, m_ovr
        call prstr
.g6nl:
        call crlf
.g6done:
        cmp  byte [o_tone], 0
        je   .t6
        mov  si, m_test
        call prstr
.t6:
        test byte [mapflags], M_MPU
        jz   .q7
        cmp  byte [r_mpuok], 0
        jne  .q7
        mov  si, m_mpunote
        call prstr
.q7:
        cmp  byte [r_nompu], 0
        je   .q8
        mov  si, m_nompu
        call prstr
.q8:
        cmp  byte [r_nojoy], 0
        je   .q9
        mov  si, m_nojoy
        call prstr
.q9:
        cmp  byte [cur_mode], MODE_LX ; LX /MPU: FM lost its 388h window
        jne  .q10
        cmp  byte [en_fm], 0
        je   .q10
        test byte [mapflags], M_FM
        jnz  .q10
        mov  si, m_lxfmsb
        call prstr
.q10:
        ret
m_lxfmsb: db '   FM at SB+0/+8 only: the MPU-401 has the second window.',13,10,0
