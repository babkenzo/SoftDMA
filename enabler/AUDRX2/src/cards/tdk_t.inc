;==========================================================================
;  TDK SUMMARY  (transient)
;  "   EMU block 240h (decoding)  DIN UART 320h (idle 16550)  CCSR 02  no IRQ"
;==========================================================================
tdk_report:
        call rep_head
        call crlf
        call rep_cis
        call rep_cor
        mov  si, m_emu
        mov  ax, [k_io1]
        call rep_port
        mov  si, m_emuok
        cmp  byte [tdk_w0], 0
        jne  .em
        mov  si, m_emuno
.em:    call prstr
        mov  si, m_uart
        mov  ax, [k_io2]
        call rep_port
        mov  si, m_uartok
        cmp  byte [tdk_uart], 0
        jne  .ua
        mov  si, m_uartno
.ua:    call prstr
        mov  si, m_ccsr               ; (a constant: the plan is not in
        call prstr                    ;  the handoff blocks)
        call rep_irqln
        call crlf
        call rep_vpp
        cmp  byte [wcount], 0
        je   .w
        cmp  byte [pl_r07], 09h       ; an /IOW= override is worth seeing
        je   .w
        cmp  byte [cur_mode], MODE_PCIC
        jne  .w
        mov  si, m_ctl
        call prstr
        mov  al, [pl_r07]
        call prhex2
        mov  al, 'h'
        call prchar
        call crlf
.w:     call rep_wins
        call rep_obirq
        ret

m_emu:     db '   EMU block ',0
m_emuok:   db 'h (decoding)',0
m_emuno:   db 'h (FF WALL - not decoding)',0
m_uart:    db '  DIN UART ',0
m_uartok:  db 'h (idle 16550)',0
m_uartno:  db 'h (NO 16550 signature)',0
m_ccsr:    db '  CCSR 02',0
m_ctl:     db '   PCIC I/O control 07h = ',0
