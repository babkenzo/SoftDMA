;==========================================================================
;  COMMAND LINE
;  '/NAME' or '-NAME' (a dash only at the start of a word), value after
;  '=' or ':'.  Names are looked up whole in swtab; unknown switches are
;  reported and ignored.  Every parent's spelling is accepted; a switch
;  whose meaning differs per card (/MIDI) is stored raw and read by the
;  card's family after identification.
;==========================================================================
parse_args:
        mov  byte [pa_prev], ' '
.loop:
        lodsb
        cmp  al, 0Dh
        je   .done
        cmp  al, '/'
        je   .sw
        cmp  al, '-'
        jne  .nx
        cmp  byte [pa_prev], ' '
        je   .sw
.nx:    mov  [pa_prev], al
        jmp  .loop
.done:
        dec  si
        ret
.sw:
        mov  [pa_tok], si             ; token start (for the unknown echo)
        mov  di, pa_name              ; name: letters, digits, '?'
        xor  cx, cx
.nm:    mov  al, [si]
        cmp  al, '?'
        je   .take
        cmp  al, '0'
        jb   .nend
        cmp  al, '9'
        jbe  .take
        and  al, 0DFh
        cmp  al, 'A'
        jb   .nend
        cmp  al, 'Z'
        ja   .nend
.take:  inc  si
        cmp  cx, 7
        jae  .nm
        mov  [di], al
        inc  di
        inc  cx
        jmp  .nm
.nend:  mov  byte [di], 0
        mov  bx, swtab                ; look the name up
.lk:    mov  ax, [bx]
        or   ax, ax
        jz   .unknown
        push si
        mov  si, ax
        mov  di, pa_name
.cmp:   mov  al, [si]
        cmp  al, [di]
        jne  .ne
        or   al, al
        jz   .eq
        inc  si
        inc  di
        jmp  .cmp
.ne:    pop  si
        add  bx, 4
        jmp  .lk
.eq:    pop  si
        call [bx+2]                   ; handler: SI just past the name
        mov  byte [pa_bare], 0
        call pa_skip                  ; rest of the token
        mov  byte [pa_prev], ' '
        jmp  .loop
.unknown:
        cmp  byte [pa_bare], 0        ; already retried: really unknown
        jne  .unk2
        mov  di, pa_name              ; a value glued on (/I5, /S1, /SB220,
        inc  di                       ; /FM388)?  Cut the name at its first
.dg:    mov  al, [di]                 ; digit, point SI there, look again
        or   al, al
        jz   .unk2
        cmp  al, '0'
        jb   .dn
        cmp  al, '9'
        jbe  .cut
.dn:    inc  di
        jmp  .dg
.cut:   mov  byte [di], 0
        mov  si, di
        sub  si, pa_name
        add  si, [pa_tok]
        mov  byte [pa_bare], 1
        mov  bx, swtab
        jmp  .lk
.unk2:  mov  byte [pa_bare], 0
        push si
        mov  si, m_ignsw
        call prstr
        pop  si
        mov  si, [pa_tok]
        dec  si
        lodsb                         ; the switch character itself
        call prchar
.uecho:
        lodsb                         ; echo the offending token
        cmp  al, 0Dh
        je   .uend
        cmp  al, ' '
        je   .unl
        cmp  al, '/'                  ; a switch glued on behind it
        je   .uslash
        call prchar
        jmp  .uecho
.unl:
        call crlf
        mov  byte [pa_prev], ' '
        jmp  .loop
.uend:
        call crlf
        dec  si
        jmp  .loop
.uslash:
        call crlf
        dec  si
        mov  byte [pa_prev], ' '
        jmp  .loop

; ---- pa_skip: advance SI to the next space, '/' or CR --------------------
pa_skip:
        mov  al, [si]
        cmp  al, 0Dh
        je   .r
        cmp  al, ' '
        je   .r
        cmp  al, '/'
        je   .r
        inc  si
        jmp  pa_skip
.r:     ret

; ---- pa_val: CF clear = a value follows ('=' or ':' eaten) --------------
pa_val:
        cmp  byte [pa_bare], 0        ; glued value: no '=' to eat
        je   .v
        clc
        ret
.v:     mov  al, [si]
        cmp  al, '='
        je   .y
        cmp  al, ':'
        je   .y
        stc
        ret
.y:     inc  si
        clc
        ret

swtab:
        dw sw_q, h_help,     sw_h, h_help,     sw_help, h_help
        dw sw_pcic, h_pcic,  sw_pc, h_pcic,    sw_cs, h_cs
        dw sw_ob, h_ob,      sw_lx, h_lx,      sw_off, h_off
        dw sw_card, h_card
        dw sw_c, h_c,        sw_p, h_pulse,    sw_pulse, h_pulse
        dw sw_f, h_force,    sw_force, h_force, sw_fm, h_fm
        dw sw_s, h_s,        sw_sb, h_sb,      sw_spkr, h_spkr
        dw sw_sp, h_spkr,    sw_sysex, h_sysex, sw_i, h_i
        dw sw_io, h_io1,     sw_io1, h_io1,    sw_io2, h_io2
        dw sw_iow, h_iow,    sw_w, h_w,        sw_mpu, h_mpu
        dw sw_nompu, h_nompu, sw_nofm, h_nofm, sw_nojoy, h_nojoy
        dw sw_nortc, h_nortc, sw_joy, h_joy,   sw_g, h_g
        dw sw_gpo, h_g,      sw_t, h_tone,     sw_tone, h_tone
        dw sw_line, h_line,  sw_reset, h_reset, sw_mt32, h_mt32
        dw sw_midi, h_midi,  sw_play, h_play,  sw_din, h_din
        dw sw_vol, h_vol
        dw sw_v, h_verb,     sw_irq, h_i,    sw_sock, h_s
        dw sw_socket, h_s,  0
sw_q:     db '?',0
sw_h:     db 'H',0
sw_help:  db 'HELP',0
sw_pcic:  db 'PCIC',0
sw_pc:    db 'PC',0
sw_cs:    db 'CS',0
sw_ob:    db 'OB',0
sw_lx:    db 'LX',0
sw_off:   db 'OFF',0
sw_card:  db 'CARD',0
sw_c:     db 'C',0
sw_p:     db 'P',0
sw_pulse: db 'PULSE',0
sw_f:     db 'F',0
sw_force: db 'FORCE',0
sw_fm:    db 'FM',0
sw_s:     db 'S',0
sw_sb:    db 'SB',0
sw_spkr:  db 'SPKR',0
sw_sp:    db 'SP',0
sw_sysex: db 'SYSEX',0
sw_i:     db 'I',0
sw_io:    db 'IO',0
sw_io1:   db 'IO1',0
sw_io2:   db 'IO2',0
sw_iow:   db 'IOW',0
sw_w:     db 'W',0
sw_mpu:   db 'MPU',0
sw_nompu: db 'NOMPU',0
sw_nofm:  db 'NOFM',0
sw_nojoy: db 'NOJOY',0
sw_nortc: db 'NORTC',0
sw_joy:   db 'JOY',0
sw_g:     db 'G',0
sw_gpo:   db 'GPO',0
sw_t:     db 'T',0
sw_tone:  db 'TONE',0
sw_line:  db 'LINE',0
sw_reset: db 'RESET',0
sw_mt32:  db 'MT32',0
sw_midi:  db 'MIDI',0
sw_play:  db 'PLAY',0
sw_din:   db 'DIN',0
sw_vol:   db 'VOL',0
sw_v:     db 'V',0
sw_irq:   db 'IRQ',0
sw_sock:  db 'SOCK',0
sw_socket: db 'SOCKET',0

; ---- handlers ---------------------------------------------------------------
h_help:  mov  si, m_help
         call prstr
         int  20h
h_pcic:  mov  byte [o_mode], MODE_PCIC
         ret
h_cs:    mov  byte [o_mode], MODE_CS
         ret
h_ob:    mov  byte [o_mode], MODE_OB
         ret
h_lx:    mov  byte [o_mode], MODE_LX
         ret
h_off:   mov  byte [o_off], 1
         ret
h_pulse: mov  byte [o_pulse], 1
         ret
h_force: mov  byte [o_force], 1
         ret
h_spkr:                               ; /SPKR[=0..3]: =n also sets the
        mov  byte [o_spkr], 1         ; palmtop's speaker level (LX)
        call pa_val
        jc   .r
        mov  al, [si]
        cmp  al, '0'
        jb   .r
        cmp  al, '9'
        ja   .r
        call decnum
        cmp  dx, 3
        ja   .bad
        mov  [o_spkvol], dl
.r:     ret
.bad:   mov  si, m_badspk
        jmp  errout
h_nompu: mov  byte [o_nompu], 1
         ret
h_nofm:  mov  byte [o_nofm], 1
         ret
h_nojoy: mov  byte [o_nojoy], 1
         ret
h_nortc: mov  byte [o_nortc], 1
         ret
h_joy:   mov  byte [o_joyon], 1
         ret
h_tone:  mov  byte [o_tone], 1
         ret
h_reset: mov  byte [o_reset], 1
         ret
h_mt32:  mov  byte [en_mt32], 1
         ret
h_din:   mov  byte [o_din], 1
         ret
h_verb:  mov  byte [o_verb], 1
         ret

h_card:                               ; /CARD=ES|SCP|VEW|IBM|TDK|EXP|XG|JOY
        call pa_val
        jc   .bad
        mov  di, pa_name
        xor  cx, cx
.c:     mov  al, [si]
        and  al, 0DFh
        cmp  al, 'A'
        jb   .e
        cmp  al, 'Z'
        ja   .e
        inc  si
        cmp  cx, 7
        jae  .c
        mov  [di], al
        inc  di
        inc  cx
        jmp  .c
.e:     mov  byte [di], 0
        mov  al, 1
.f:     push ax
        push si
        call fam_ptr
        mov  si, [si+FD_TAG]
        mov  di, pa_name
.k:     mov  ah, [si]
        cmp  ah, [di]
        jne  .kn
        or   ah, ah
        jz   .hit
        inc  si
        inc  di
        jmp  .k
.kn:    pop  si
        pop  ax
        inc  al
        cmp  al, NFAM
        jbe  .f
.bad:   mov  si, m_badcard
        jmp  errout
.hit:   pop  si
        pop  ax
        mov  [o_card], al
        ret

h_c:                                  ; /C=hex force config index
        call pa_val
        jc   .r
        call hexnum
        test dx, dx
        jz   .r
        and  dl, 3Fh
        mov  [o_cfg], dl
.r:     ret

h_fm:
        mov  byte [o_fmon], 1
        call pa_val
        jc   .r
        call hexnum
        test dx, dx
        jz   .r
        mov  [o_fm], dx
.r:     ret

h_mpu:
        mov  byte [o_mpuon], 1
        call pa_val
        jc   .r
        call hexnum
        test dx, dx
        jz   .r
        mov  [o_mpu], dx
        mov  byte [o_mpugv], 1
.r:     ret

h_sb:
        call pa_val
        jc   .r
        call hexnum
        test dx, dx
        jz   .r
        mov  [o_sb], dx
.r:     ret

h_s:                                  ; /S=dec socket
        call pa_val
        jc   .r
        mov  al, [si]
        cmp  al, '0'
        jb   .r
        cmp  al, '9'
        ja   .r
        call decnum
        cmp  dx, 7
        ja   .bad
        mov  [o_sock], dl
.r:     ret
.bad:   mov  si, m_badsock
        jmp  errout

h_i:                                  ; /I=dec IRQ
        call pa_val
        jc   .r
        mov  al, [si]
        cmp  al, '0'
        jb   .r
        cmp  al, '9'
        ja   .r
        call decnum
        cmp  dx, 15
        ja   .bad
        mov  [o_irq], dl
.r:     ret
.bad:   mov  si, m_badirq
        jmp  errout

h_io1:
        call pa_val
        jc   .r
        call hexnum
        test dx, dx
        jz   .r
        mov  [o_io1], dx
        mov  byte [o_io1gv], 1
.r:     ret

h_io2:
        call pa_val
        jc   .r
        call hexnum
        test dx, dx
        jz   .r
        mov  [o_io2], dx
        mov  byte [o_io2gv], 1
.r:     ret

h_iow:
        call pa_val
        jc   .r
        call hexnum
        test dx, dx
        jz   .r
        mov  [o_iow], dl
.r:     ret

h_w:
        call pa_val
        jc   .r
        call hexnum
        test dx, dx
        jz   .r
        mov  [o_wseg], dx
        mov  byte [o_wgiven], 1
.r:     ret

h_g:                                  ; /G[PO]=hex (00 is a valid value)
        call pa_val
        jc   .r
        mov  al, [si]
        call ishex
        jc   .r
        call hexnum
        mov  [o_gpoval], dl
        mov  byte [o_gpoov], 1
.r:     ret

h_line:                               ; /LINE[=0..8], bare = 8
        mov  byte [o_line], 8
        call pa_val
        jc   .r
        mov  al, [si]
        cmp  al, '0'
        jb   .r
        cmp  al, '9'
        ja   .r
        call decnum
        cmp  dx, 8
        jbe  .s
        mov  dx, 8
.s:     mov  [o_line], dl
.r:     ret

h_vol:                                ; /VOL=0..63
        call pa_val
        jc   .r
        mov  al, [si]
        cmp  al, '0'
        jb   .r
        cmp  al, '9'
        ja   .r
        call decnum
        cmp  dx, 63
        jbe  .s
        mov  dx, 63
.s:     mov  [o_vol], dl
.r:     ret

h_play:                               ; /PLAY=file: a MIDI file for the
        mov  byte [o_play], 1         ; card's MPU-401 (core/smf.inc)
        call pa_val
        jc   .r
        call pa_fname
.r:     ret

h_midi:                               ; /MIDI[=value] - read per card:
        mov  byte [o_midi], 1         ;   EXP: host base (hex), SCP-55: a
        call pa_val                   ;   MIDI file, VEW212: flag only
        jc   .r
        mov  [pa_tok], si
        call pa_fname
        jcxz .r
        push si                       ; the token's end
        mov  si, [pa_tok]             ; all hex?  then it is a port too
        call hexnum
        mov  al, [si]
        pop  si
        cmp  al, ' '
        je   .hx
        cmp  al, 0Dh
        jne  .r
.hx:    mov  [o_mhost], dx
.r:     ret

; ---- pa_fname: the raw token at SI -> fnamebuf (and [o_fname] when it is
;      not empty).  out: CX = its length, SI at its end. -----------------
pa_fname:
        mov  di, fnamebuf
        xor  cx, cx
.c:     mov  al, [si]
        cmp  al, ' '
        je   .e
        cmp  al, 0Dh
        je   .e
        cmp  cx, FNMAX-1
        jae  .sk
        mov  [di], al
        inc  di
        inc  cx
.sk:    inc  si
        jmp  .c
.e:     mov  byte [di], 0
        jcxz .r
        mov  word [o_fname], fnamebuf
.r:     ret

h_sysex:                              ; /SYSEX=hex bytes: nibbles pair up,
        call pa_val                   ; anything not hex is ignored
        jc   .r
        mov  di, sysexbuf
        xor  cx, cx                   ; bytes stored
        xor  dx, dx                   ; DH = 1: high nibble held in DL
.b:     mov  al, [si]
        cmp  al, ' '
        je   .r
        cmp  al, 0Dh
        je   .r
        cmp  al, '/'
        je   .r
        inc  si
        call hexval
        jc   .b
        or   dh, dh
        jnz  .lo
        mov  dl, al
        mov  dh, 1
        jmp  .b
.lo:    push cx
        mov  cl, 4
        shl  dl, cl
        pop  cx
        or   dl, al
        xor  dh, dh
        cmp  cx, SYXMAX               ; extra bytes are dropped
        jae  .b
        mov  [di], dl
        inc  di
        inc  cx
        mov  [syx_len], cx
        jmp  .b
.r:     ret                           ; an odd trailing nibble is dropped

hexval:                               ; AL hex digit -> AL value, CF = not hex
        cmp  al, '0'
        jb   .no
        cmp  al, '9'
        jbe  .d
        and  al, 0DFh
        cmp  al, 'A'
        jb   .no
        cmp  al, 'F'
        ja   .no
        sub  al, 'A' - 10
        clc
        ret
.d:     sub  al, '0'
        clc
        ret
.no:    stc
        ret

ishex:                                ; AL a hex digit?  CF clear = yes
        push ax
        call hexval
        pop  ax
        ret

decnum:                               ; parse decimal at DS:SI -> DX
        xor  dx, dx
.d1:
        lodsb
        cmp  al, '0'
        jb   .done
        cmp  al, '9'
        ja   .done
        sub  al, '0'
        xor  ah, ah
        push ax
        mov  ax, dx
        mov  dx, 10
        mul  dx                       ; AX = old total * 10 (DX clobbered)
        mov  dx, ax
        pop  ax
        add  dx, ax
        jmp  .d1
.done:
        dec  si
        ret

hexnum:                               ; parse hex at DS:SI -> DX (0 if none)
        xor  dx, dx
.h1:
        lodsb
        call hexval
        jc   .done
        xor  ah, ah
        push cx
        mov  cl, 4
        shl  dx, cl
        pop  cx
        add  dx, ax
        jmp  .h1
.done:
        dec  si
        ret
