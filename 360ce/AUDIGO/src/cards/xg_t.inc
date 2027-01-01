;==========================================================================
;  XG SUMMARY + /DIN  (transient)
;==========================================================================
xg_report:
        call rep_head
        call crlf
        call rep_cis
        call rep_cor
; "   card 390-397 (tone generator awake, DIN UART ready)  no IRQ"
        mov  si, m_xcard
        mov  ax, [k_io1]
        call rep_port
        mov  al, '-'
        call prchar
        mov  ax, [k_io1]
        add  ax, 7
        call prhex3
        mov  si, m_tgok
        cmp  byte [xg_tg], 0
        jne  .tg
        mov  si, m_tgno
.tg:    call prstr
        mov  si, m_xuok
        cmp  byte [xg_uart], 0
        jne  .ua
        mov  si, m_xuno
.ua:    call prstr
        call rep_irqln
        call crlf
        call rep_vpp
        call rep_wins
        cmp  byte [o_spkr], 0         ; speaker feed note
        je   .nspk
        mov  si, m_spkon
        call prstr
.nspk:  ret

; ---- xg_post: PCIC /DIN - install the INT 2Fh service and stay resident
;      (the CS install does it from res_keep instead) -------------------
xg_post:
        cmp  byte [cur_mode], MODE_PCIC
        jne  .out
        cmp  byte [o_din], 0
        je   .out
        call din_install
        cmp  byte [o_din], 0          ; cleared if the id is taken
        je   .out
        mov  dx, (RESEND - $$ + 100h + 15) >> 4
        mov  ax, 3100h
        int  21h
.out:   ret

; ---- din_install: hook INT 2Fh on [mux_id].  Refuses if something already
;      answers that id, so two synths cannot fight over it. ---------------
din_install:
        mov  ah, [mux_id]             ; already taken?
        xor  al, al
        int  2Fh
        cmp  al, 0FFh
        jne  .free
        mov  si, m_dintaken
        call prstr
        mov  byte [o_din], 0
        ret
.free:
        push es
        mov  ax, 352Fh                ; save the old vector
        int  21h
        mov  word [old2f], bx
        mov  word [old2f+2], es
        pop  es
        mov  dx, din_int2f
        mov  ax, 252Fh
        int  21h
        call din_panic                ; nothing left hanging on the module
        mov  si, m_dinon
        call prstr
        ret

m_xcard:   db '   card ',0
m_tgok:    db ' (tone generator awake',0
m_tgno:    db ' (tone generator DID NOT WAKE',0
m_xuok:    db ', DIN UART ready)',0
m_xuno:    db ', DIN UART not ready)',0
m_spkon:   db '   card audio -> host speaker line (CCSR audio bit set)',13,10,0
m_dinon:   db 'DIN MIDI out resident on INT 2Fh id BDh.',13,10,0
m_dintaken: db 'Something already answers INT 2Fh id BDh - /DIN not installed.',13,10,0
