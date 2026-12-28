;==========================================================================
;  SHARED SUMMARY PIECES  (each family's report is built from these)
;==========================================================================
; "<name>[ (FORCED)]: socket n[ (auto)]"   (no CRLF: families append)
rep_head:
        mov  si, [k_name]
        call prstr
        cmp  byte [matched], 0
        jne  .n1
        mov  si, m_forcedtag
        call prstr
.n1:
        mov  si, m_sock1
        call prstr
        mov  al, [rep_sock]
        call prdec99
        cmp  byte [o_sock], 0FFh
        jne  .n2
        mov  si, m_auto
        call prstr
.n2:    ret

; "   CIS: <vers>[  (MANFID xxxx/xxxx)]"
rep_cis:
        mov  si, m_cis
        call prstr
        call pr_vers                  ; CX = its width
        mov  ax, [manfid]
        or   ax, [manfid+2]
        jz   .nl
        add  cx, 8+20                 ; "   CIS: " + "  (MANFID xxxx/xxxx)"
        cmp  cx, 79
        jbe  .one
        call crlf                     ; long strings: MANFID on its own line
        mov  si, m_ind3
        call prstr
.one:   mov  si, m_manf1
        call prstr
        mov  ax, [manfid]
        call prhex4
        mov  al, '/'
        call prchar
        mov  ax, [manfid+2]
        call prhex4
        mov  al, ')'
        call prchar
.nl:    call crlf
        ret

; "   COR @ xxxh index xx[ (verified)| (MISMATCH: readback xx)]"
rep_cor:
        mov  si, m_corat
        call prstr
        mov  ax, [cfgbase]
        call prhexadr
        mov  si, m_index
        call prstr
        mov  al, [k_cor]
        call prhex2
        call rep_corvf
        call crlf
        ret

rep_corvf:
        cmp  byte [r_corvf], 1
        jb   .r
        ja   .mis
        mov  si, m_corok
        call prstr
        ret
.mis:   mov  si, m_cormis
        call prstr
        mov  al, [r_corrb]
        call prhex2
        mov  al, ')'
        call prchar
.r:     ret

; "  IRQ n" / "  no IRQ"
rep_irqln:
        cmp  byte [rep_irq], 0FFh
        je   .no
        mov  si, m_irq
        call prstr
        mov  al, [rep_irq]
        call prdec99
        ret
.no:    mov  si, m_noirq
        call prstr
        ret

; "   Vpp 5V: ..." when the BAD_VPP rung fired (CS)
rep_vpp:
        cmp  byte [r_vpp5], 0
        je   .r
        mov  si, m_vpp5
        call prstr
.r:     ret

; OB steers an IRQ even when none was asked for (the SS refuses none)
rep_obirq:
        cmp  byte [cur_mode], MODE_OB
        jne  .r
        cmp  byte [k_irq], 0FFh
        jne  .r
        mov  si, m_obirq1
        call prstr
        mov  al, [ob_irq]
        call prdec99
        mov  si, m_obirq2
        call prstr
.r:     ret

; "   I/O windows: win4 220-22F, win5 388-38B, ..."
rep_wins:
        cmp  byte [wcount], 0
        je   .done
        mov  si, m_wins
        call prstr
        xor  bx, bx
.w5:
        cmp  bl, [wcount]
        jae  .nl
        or   bx, bx
        jz   .w5f
        mov  si, m_comma
        call prstr
.w5f:
        mov  si, m_win
        call prstr
        mov  al, [wnum+bx]            ; (LX: windows 9 and 10)
        call prdec99
        mov  al, ' '
        call prchar
        push bx
        shl  bx, 1
        mov  ax, [wbase+bx]
        push ax
        call prhex3
        mov  al, '-'
        call prchar
        pop  ax
        add  ax, [wsize+bx]
        dec  ax
        call prhex3
        pop  bx
        inc  bx
        jmp  .w5
.nl:
        call crlf
.done:  ret

; "   <text>xxxh" helper: SI = text, AX = port
rep_port:
        call prstr
        call prhex3
        ret
