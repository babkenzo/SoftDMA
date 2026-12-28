;==========================================================================
;  VEW SUMMARY + EXTRAS  (transient)
;==========================================================================
vew_report:
        call rep_head
        call crlf
; line 2: CIS status - dead, or (with /V) the full VERS_1
        cmp  byte [cisdead], 0
        je   .cnorm
        mov  si, m_cisdead            ; dead: running on built-in config
        call prstr
        mov  al, [cisfill]
        call prhex2
        mov  si, m_cisdead2
        call prstr
        jmp  .cisdone
.cnorm:
        cmp  byte [o_verb], 0         ; a healthy CIS says nothing by
        je   .cisdone                 ; default - the card name covers it
        mov  ax, [manfid]
        or   ax, [manfid+2]
        jz   .nomf
        mov  si, m_cis
        call prstr
        mov  si, m_manf2
        call prstr
        mov  ax, [manfid]
        call prhex4
        mov  al, '/'
        call prchar
        mov  ax, [manfid+2]
        call prhex4
        call crlf
.nomf:  mov  si, m_cisfull            ; one field per line: joined, the
        call prstr                    ; 211's strings run to 84 columns
        call crlf
        call pr_verslines
.cisdone:
; COR detail: verbose, or whenever the readback disagrees
        cmp  byte [o_verb], 0
        jne  .corshow
        cmp  byte [r_corvf], 2
        jne  .cordone
.corshow:
        call rep_cor
.cordone:
; second config block (JSC101): verbose, or whenever it did not land
        cmp  byte [vew_cor2], 0
        je   .cor2done
        mov  al, [r_cor2rb]
        and  al, 3Fh
        cmp  al, [k_cor]
        jne  .cor2show
        cmp  byte [o_verb], 0
        je   .cor2done
.cor2show:
        mov  si, m_cor2at
        call prstr
        mov  ax, [cfgbase]
        mov  bl, [vew_cor2]
        xor  bh, bh
        add  ax, bx
        call prhexadr
        mov  si, m_index
        call prstr
        mov  al, [k_cor]
        call prhex2
        cmp  word [r_cor2st], 0
        je   .cor2rb
        mov  si, m_cor2cs             ; CS refused the write: say the status
        call prstr
        mov  ax, [r_cor2st]
        call prhex4
        mov  al, ')'
        call prchar
        jmp  .cor2nl
.cor2rb:
        mov  al, [r_cor2rb]
        and  al, 3Fh
        cmp  al, [k_cor]
        jne  .cor2mis
        mov  si, m_corok
        call prstr
        jmp  .cor2nl
.cor2mis:
        mov  si, m_cormis
        call prstr
        mov  al, [r_cor2rb]
        call prhex2
        mov  al, ')'
        call prchar
.cor2nl:
        call crlf
.cor2done:
; "   WSS 534   FM 388 OPL3   IRQ 7"   ("   MPU 330 ..." after /MIDI)
        cmp  byte [vew_midi], 0       ; index 26h exposes the MPU and NOT
        je   .wss                     ; the codec - naming a WSS base would
        mov  si, m_vmpu               ; report a port that is not there
        call prstr
        jmp  .fmq
.wss:
        mov  si, m_wss
        mov  ax, [k_io1]
        add  ax, 4
        call rep_port
        cmp  byte [vew_cod], 0        ; a silent codec always gets said
        jne  .cq
        mov  si, m_vnoresp
        call prstr
        jmp  .cidv
.cq:
        cmp  byte [o_verb], 0
        je   .fmq
.cid:
        mov  si, m_cidtag
        call prstr
.cidv:  mov  al, [vew_cid]
        call prhex2
        mov  al, ')'
        call prchar
.fmq:
        test byte [mapflags], M_FM
        jz   .fmoff
        mov  si, m_vfm
        call prstr
        mov  si, m_opl4               ; the 212's FM core lives inside a
        test byte [k_model], K_212    ; YMF278B, and we map its wave pair
        jnz  .fmp
        mov  si, m_opl3
        cmp  byte [vew_oplv], 3
        je   .fmp
        mov  si, m_opl2
        cmp  byte [vew_oplv], 2
        je   .fmp
        mov  si, m_oplno
.fmp:
        call prstr
        jmp  .irq
.fmoff:
        mov  si, m_fmoff
        call prstr
.irq:
        cmp  byte [rep_irq], 0FFh
        je   .noirq
        mov  si, m_irq
        call prstr
        mov  al, [rep_irq]
        call prdec99
        jmp  .irqnl
.noirq:
        cmp  byte [o_verb], 0
        je   .irqnl
        mov  si, m_vnoirq
        cmp  byte [cur_mode], MODE_LX
        jne  .nip
        mov  si, m_vnoirqlx
.nip:   call prstr
.irqnl:
        call crlf
        call rep_vpp
        call rep_wins
        cmp  byte [vew_midi], 0       ; explain where the audio comes from
        je   .w5done
        mov  si, m_midiline
        call prstr
.w5done:
        call rep_obirq
; mixer detail: verbose only
        cmp  byte [o_verb], 0
        je   .mixdone
        mov  si, m_mix
        call prstr
        mov  al, [o_vol]
        mov  bl, 15
        mul  bl                       ; AX = vol * 15 (tenths of a dB)
        mov  bl, 10
        div  bl                       ; AL = whole dB, AH = tenth digit
        push ax
        call prdec99
        mov  al, '.'
        call prchar
        pop  ax
        mov  al, ah
        add  al, '0'
        call prchar
        mov  si, m_mix2
        cmp  byte [vew_linin], 0      ; 212/JSC101: the FM comes in through
        je   .mixs                    ; the line input we opened
        mov  si, m_mix3
.mixs:  call prstr
.mixdone:
        cmp  byte [vew_iofix], 0
        je   .nfx
        mov  si, m_iofix
        call prstr
.nfx:
        cmp  byte [o_spkr], 0
        je   .nspk
        cmp  byte [cur_mode], MODE_LX ; palmtop: its speaker and the level
        jne  .spc
        call lx_spkrep
        jmp  .nspk
.spc:   mov  si, m_spkr
        cmp  byte [r_noccsr], 0
        je   .spk
        mov  si, m_spkrcs
.spk:   call prstr
.nspk:
        cmp  byte [vew_cor2], 0       ; JSC101: say what was left alone
        je   .nscsi
        mov  si, m_jscscsi
        call prstr
.nscsi:
        cmp  byte [cur_mode], MODE_PCIC
        je   .nmidi
        cmp  byte [o_midi], 0         ; /MIDI on CS/OB: say it did not run
        je   .nmidi
        test byte [k_model], K_212
        jz   .nmidi
        mov  si, m_midipc
        call prstr
.nmidi:
        cmp  byte [o_tone], 0
        je   .r
        cmp  byte [vew_oplv], 0
        je   .r
        mov  si, m_toned              ; announce BEFORE the ding: the amp
        call prstr                    ; settle + ring is ~3.4 s of silence
        cmp  byte [cur_mode], MODE_CS ; (CS: it rang during the probe)
        je   .r
        call fm_tone
.r:     ret

;==========================================================================
;  vew_midiflip - /MIDI: hand the CF-VEW212 to the vendor OPL4 MIDI stack
;  (PCIC only).  The 212 has two COMPLEMENTARY personalities:
;    index 23h = codec + OPL4        index 26h = MPU-401 + OPL4
;  The OPL4's analog output is wired into the codec's line input, which
;  powers up muted and is only reachable while a codec index is set:
;  configure 26h from cold and the card is digitally perfect and audibly
;  DEAD.  So this runs LAST, after the 23h bring-up has un-muted the line
;  input: COR to 26h, then I/O window 0 re-pointed from the codec block to
;  the MPU at 330h.  The mixer keeps its values.  Same two-phase
;  choreography as the vendor's own DOS enabler (parent doc/DUMP212-ENB).
;==========================================================================
vew_midiflip:
        push ax
        push bx
        push cx
        push es
        mov  al, 06h                  ; --- re-open the attribute window
        call pc_rd                    ;     just long enough for the COR
        mov  [mf_save], al
        or   al, 01h
        mov  ah, al
        mov  al, 06h
        call pc_wr
        mov  cx, [o_wseg]
        mov  es, cx
        mov  bx, [cfgbase]
        mov  al, MIDI_IDX             ; plain index; the card pins LevlREQ
        mov  [es:bx], al
        mov  ax, 5
        call ms_delay
        mov  al, [es:bx]
        mov  [vew_mcor], al
        mov  [r_corrb], al            ; the COR line reports the 26h write
        mov  ah, MIDI_IDX
        call cor_judge
        mov  ah, [mf_save]            ; --- close it again
        mov  al, 06h
        call pc_wr
        mov  ah, [mf_save]            ; --- both I/O windows OFF before any
        and  ah, 3Fh                  ;     start/end byte is touched
        mov  al, 06h
        call pc_wr
        mov  word [pl_base], MPU_BASE
        mov  word [pl_size], 4
        mov  al, 08h
        xor  bx, bx
        call pc_iowin
        mov  ah, [mf_save]            ; --- windows back on
        mov  al, 06h
        call pc_wr
        mov  byte [vew_midi], 1
        mov  byte [k_cor], MIDI_IDX
        pop  es
        pop  cx
        pop  bx
        pop  ax
        ret

; pr_verslines: print each VERS_1 field on a line of its own.  Joined on
; one line the 211's four strings are 84 characters and wrap.
pr_verslines:
        push ax
        push bx
        push si
        xor  bx, bx
.next:
        cmp  bx, [verslen]
        jae  .done
        mov  al, [versbuf+bx]
        or   al, al
        jz   .adv                     ; skip the separators
        cmp  al, 0FFh
        je   .done
        mov  si, m_versind            ; a field starts here
        call prstr
.ch:
        cmp  bx, [verslen]
        jae  .eol
        mov  al, [versbuf+bx]
        or   al, al
        jz   .eol
        cmp  al, 0FFh
        je   .eol
        call prchar
        inc  bx
        jmp  .ch
.eol:
        call crlf
        jmp  .next
.adv:
        inc  bx
        jmp  .next
.done:
        pop  si
        pop  bx
        pop  ax
        ret

m_cisdead: db '   CIS: DEAD (stuck ',0
m_cisdead2: db ' fill) - using built-in config; repair with VEWCIS',13,10,0
m_cisfull: db '   VERS_1:',0
m_versind: db '      ',0
m_cidtag:  db ' (ID ',0
m_cor2at:  db '   COR2 @ ',0
m_cor2cs:  db ' (NOT WRITTEN: Card Services refused, status ',0
m_jscscsi: db '   SCSI function left unconfigured (sound only).',13,10,0
m_wss:     db '   WSS ',0
m_vmpu:    db '   MPU 330',0
m_opl4:    db 'OPL4',0
m_midiline: db '   codec un-muted, then unmapped: the OPL4 reaches the jack',13,10
           db '   through its line input, which is why 530h reads FF here.',13,10,0
m_vnoresp: db ' (NOT RESPONDING, ID ',0
m_vfm:     db '   FM 388 ',0
m_opl3:    db 'OPL3',0
m_opl2:    db 'OPL2',0
m_oplno:   db '(not detected)',0
m_fmoff:   db '  FM off',0
m_vnoirq:  db 13,10,'   no IRQ (/I=7|9|10|11 to route one)',0
m_vnoirqlx: db 13,10,'   no IRQ (/I=3|5|6|7 to route one)',0
m_mix:     db '   mixer: DAC -',0
m_mix2:    db 'dB, Aux1/Aux2 muted (FM sums after the codec)',13,10,0
m_mix3:    db 'dB, Aux1/2 muted, line-in open (FM comes through the codec)',13,10,0
m_iofix:   db '   Note: this card has one fixed codec base - /IO'
           db ' overridden.',13,10,0
m_spkr:    db '   #SPKR audio ON - card mixer routed to host speaker',13,10,0
m_toned:   db '   TEST: FM tone sent',13,10,0
m_spkrcs:  db '   #SPKR NOT set: Card Services refused the CCSR write',13,10,0
m_midipc:  db '   /MIDI needs the PCIC backend - card left on the codec',13,10
           db '   config (index 23h).  Re-run with /PCIC for the MPU.',13,10,0
