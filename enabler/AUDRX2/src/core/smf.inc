;==========================================================================
;  MIDI EXTRAS FOR EVERY CARD WITH AN MPU-401  (transient)
;  do_extras runs after the summary: the family's own post routine, then
;  /T for a family that has no test sound of its own (FD_TONE), then
;  /PLAY=file for one the family did not already play.  "An MPU-401" is
;  a family with FD_MPU whose MPU range got mapped this run: EXP, TDK and
;  XG carry MIDI on 16550-class UARTs, which this player does not drive,
;  and the CF-VEW212's MPU personality is a loopback with no MIDI jack.
;==========================================================================
do_extras:
        call do_post
        call do_test
        call do_play
        ret

; ---- do_test: /T where the family has no tone of its own ---------------
do_test:
        cmp  byte [o_tone], 0
        je   .r
        mov  si, [famptr]
        test byte [si+FD_FLAGS], FD_TONE
        jnz  .r
        call mpu_ready                ; CF: no MPU-401 here
        jc   .none
        call midi_phrase
        mov  si, m_tphrase
        call prstr
        ret
.none:  mov  si, m_tnone
        call prstr
.r:     ret

; ---- do_play: /PLAY=file through the card's MPU-401 ---------------------
do_play:
        cmp  byte [o_play], 0
        je   .r
        cmp  byte [played], 0
        jne  .r
        call mpu_ready
        jc   .none
        call midi_send_file           ; prints its own verdict
        ret
.none:  mov  si, m_noplay
        call prstr
.r:     ret

; ---- mpu_ready: CF clear = this family has an MPU-401 mapped this run;
;      [mpu_port] set and the UART put in UART mode ----------------------
mpu_ready:
        mov  si, [famptr]
        test byte [si+FD_FLAGS], FD_MPU
        jz   .no
        test byte [mapflags], M_MPU
        jz   .no
        mov  ax, [k_io1]              ; SCP-55, PCJOY2: the MPU is the base
        cmp  byte [k_fam], FAM_ES
        jne  .p
        mov  ax, [o_mpu]              ; ES1688: its own MPU port
.p:     mov  [mpu_port], ax
        call mpu_uart
        clc
        ret
.no:    stc
        ret

; ---- mpu_uart: reset (FFh), then UART mode (3Fh); each ACK is awaited a
;      bounded time and read off.  Some cards (the PCJOY2) do not ACK
;      reliably, and that is not an error. -------------------------------
mpu_uart:
        push ax
        push dx
        mov  al, 0FFh
        call .cmd
        mov  al, 3Fh
        call .cmd
        pop  dx
        pop  ax
        ret
.cmd:   push ax
        call mpu_wrrdy
        pop  ax
        mov  dx, [mpu_port]
        inc  dx
        out  dx, al
        call mpu_rdrdy
        jc   .r
        mov  dx, [mpu_port]
        in   al, dx
.r:     ret

; ---- midi_phrase: /T - C, E, G, C an octave up, on MIDI channel 2: the
;      first part of an MT-32/CM-32L as well as any GM/GS module ------
midi_phrase:
        push ax
        push cx
        push dx
        push si
        mov  si, phr_notes
.n:     lodsw                         ; AL = note, AH = length in 10 ms
        or   al, al
        jz   .d
        push ax
        mov  al, 91h                  ; note on, channel 2
        call midi_out
        pop  ax
        call midi_out
        push ax
        mov  al, 100
        call midi_out
        pop  ax
        push ax
        mov  al, ah
        xor  ah, ah
        mov  cx, 10
        mul  cx
        call ms_delay
        pop  ax
        push ax
        mov  al, 81h                  ; note off
        call midi_out
        pop  ax
        call midi_out
        mov  al, 40h
        call midi_out
        jmp  .n
.d:     pop  si
        pop  dx
        pop  cx
        pop  ax
        ret
phr_notes: db 60, 25, 64, 25, 67, 25, 72, 70, 0, 0

;==========================================================================
;  midi_send_file - fire-once Standard MIDI File sender (from SCP55GO).
;  Reads [o_fname] (<= SMFMAX bytes), walks the first MTrk, streams SysEx
;  + channel messages to the MPU-401 at [mpu_port], honoring the file's
;  own delta-time delays (capped at 4 s: a 500 ms cap cut music short).
;  Prints the verdict.
;==========================================================================
midi_send_file:
        mov  byte [played], 1
        push ax
        push bx
        push cx
        push dx
        push si
        ; ---- open + read + close ----------------------------------------
        mov  dx, [o_fname]
        mov  ax, 3D00h                ; open, read-only
        int  21h
        jnc  .opened
        jmp  .notfound
.opened:
        mov  bx, ax
        mov  cx, SMFMAX
        mov  dx, smfbuf
        mov  ah, 3Fh                  ; read
        int  21h
        pushf
        push ax
        mov  ah, 3Eh                  ; close
        int  21h
        pop  ax
        popf
        jnc  .rdok
        jmp  .invalid
.rdok:
        mov  [smflen], ax
        cmp  ax, 22
        jae  .hdr
        jmp  .invalid
.hdr:
        cmp  word [smfbuf], 'MT'      ; "MThd"
        je   .h2
        jmp  .invalid
.h2:
        cmp  word [smfbuf+2], 'hd'
        je   .h3
        jmp  .invalid
.h3:
        mov  ah, [smfbuf+12]          ; division, big-endian
        mov  al, [smfbuf+13]
        test ax, ax
        jz   .defdiv
        test ah, 80h                  ; SMPTE timing: punt to 96
        jz   .divok
.defdiv:
        mov  ax, 96
.divok:
        mov  [smf_div], ax
        mov  word [smf_tempo], 500000 & 0FFFFh
        mov  word [smf_tempo+2], 500000 >> 16
        call smf_uspt
        ; ---- find the first MTrk chunk ----------------------------------
        mov  si, smfbuf+14
.ftrk:
        mov  ax, si                   ; need si+8 <= smfbuf+smflen
        add  ax, 8
        jc   .invalid
        mov  bx, smfbuf
        add  bx, [smflen]
        cmp  ax, bx
        ja   .invalid
        cmp  word [si], 'MT'
        jne  .fskip
        cmp  word [si+2], 'rk'
        je   .gott
.fskip:
        mov  al, [si+4]               ; chunk length, big-endian dword -
        or   al, [si+5]               ; >64K chunks: not a setup file
        jz   .fs2
        jmp  .invalid
.fs2:
        mov  ah, [si+6]
        mov  al, [si+7]
        add  si, 8
        add  si, ax
        jnc  .ftrk
        jmp  .invalid
.gott:
        mov  al, [si+4]
        or   al, [si+5]
        jz   .gt2
        jmp  .invalid
.gt2:
        mov  ah, [si+6]
        mov  al, [si+7]               ; AX = track length
        add  si, 8
        mov  [smf_p], si
        add  ax, si
        jc   .clampe
        mov  bx, smfbuf
        add  bx, [smflen]
        cmp  ax, bx
        jbe  .esave
.clampe:
        mov  ax, smfbuf
        add  ax, [smflen]
.esave:
        mov  [smf_end], ax
        ; ---- stream the events ------------------------------------------
        call midi_panic
        mov  byte [smf_rs], 0         ; running status
.ev:
        mov  ax, [smf_p]
        cmp  ax, [smf_end]
        jae  .done
        call smf_vlq                  ; AX = delta ticks (clamped)
        call smf_delay
        mov  bx, [smf_p]
        cmp  bx, [smf_end]
        jae  .done
        mov  al, [bx]
        cmp  al, 0FFh
        je   .meta
        cmp  al, 0F0h
        je   .sysx
        cmp  al, 0F7h
        je   .sysx
        ; ---- channel event (with running status) ------------------------
        cmp  al, 80h
        jb   .runst
        mov  [smf_rs], al
        inc  word [smf_p]
.runst:
        mov  al, [smf_rs]
        call midi_out
        mov  al, [smf_rs]
        and  al, 0F0h
        cmp  al, 0C0h
        je   .one
        cmp  al, 0D0h
        je   .one
        call smf_datab                ; two data bytes
.one:
        call smf_datab
        jmp  .ev
.meta:
        inc  word [smf_p]             ; past FF
        call smf_getb                 ; meta type
        mov  bl, al
        call smf_vlq                  ; length -> AX
        cmp  bl, 51h                  ; tempo?
        jne  .mskip
        cmp  ax, 3
        jb   .mskip
        push ax
        call smf_getb                 ; tempo, 3 bytes big-endian
        mov  [smf_tempo+2], al        ; (high byte -> high word)
        mov  byte [smf_tempo+3], 0
        call smf_getb
        mov  [smf_tempo+1], al
        call smf_getb
        mov  [smf_tempo], al
        call smf_uspt
        pop  ax
        sub  ax, 3
.mskip:
        add  [smf_p], ax              ; skip the (rest of the) body
        jnc  .ev
        mov  ax, [smf_end]            ; wrapped: treat as end of track
        mov  [smf_p], ax
        jmp  .ev
.sysx:
        mov  ah, al                   ; lead byte (F0/F7)
        inc  word [smf_p]
        push ax
        call smf_vlq                  ; body length -> AX
        mov  cx, ax
        pop  ax
        cmp  ah, 0F0h
        jne  .sx1
        mov  al, 0F0h
        call midi_out
.sx1:
        jcxz .sxend
.sx2:
        call smf_getb
        call midi_out
        cmp  al, 0F7h                 ; settle after the terminator
        jne  .sx3
        push ax
        mov  ax, 50
        call ms_delay
        pop  ax
.sx3:
        loop .sx2
.sxend:
        jmp  .ev
.done:
        mov  si, m_sent1
        call prstr
        mov  si, [o_fname]
        call prstr
        cmp  byte [mt32tag], 0
        je   .nt
        mov  si, m_mt32tag
        call prstr
.nt:
        call crlf
        jmp  .out
.notfound:
        mov  si, m_fnf1
        call prstr
        mov  si, [o_fname]
        call prstr
        mov  si, m_fnf2
        call prstr
        jmp  .out
.invalid:
        mov  si, m_fbad1
        call prstr
        mov  si, [o_fname]
        call prstr
        mov  si, m_fbad2
        call prstr
.out:
        pop  si
        pop  dx
        pop  cx
        pop  bx
        pop  ax
        ret

; ---- smf_getb: next track byte -> AL ([smf_p] advances; 0 past end) -----
smf_getb:
        push bx
        mov  bx, [smf_p]
        cmp  bx, [smf_end]
        jae  .end
        mov  al, [bx]
        inc  word [smf_p]
        pop  bx
        ret
.end:
        xor  al, al
        pop  bx
        ret

; ---- smf_datab: one data byte from the track -> MPU ---------------------
smf_datab:
        push ax
        call smf_getb
        call midi_out
        pop  ax
        ret

; ---- smf_vlq: variable-length quantity -> AX (clamped to 16 bits) -------
smf_vlq:
        push bx
        push cx
        xor  bx, bx
.v:
        call smf_getb
        mov  cl, al
        and  cl, 7Fh
        ; bx = bx*128 + cl
        push cx
        mov  cl, 7
        shl  bx, cl
        pop  cx
        xor  ch, ch
        add  bx, cx
        test al, 80h
        jnz  .v
        mov  ax, bx
        pop  cx
        pop  bx
        ret

; ---- smf_uspt: [uspt] = tempo (us/quarter) / division (ticks/quarter) ---
smf_uspt:
        push ax
        push bx
        push dx
        mov  ax, [smf_tempo]
        mov  dx, [smf_tempo+2]
        mov  bx, [smf_div]
        cmp  dx, bx                   ; would the quotient overflow?
        jae  .clamp
        div  bx
        mov  [uspt], ax
        jmp  .r
.clamp:
        mov  word [uspt], 0FFFFh
.r:
        pop  dx
        pop  bx
        pop  ax
        ret

; ---- smf_delay: AX = delta ticks -> wait min(4 s, ticks * uspt) --------
smf_delay:
        push ax
        push bx
        push dx
        test ax, ax
        jz   .r
        mul  word [uspt]              ; DX:AX = microseconds
        cmp  dx, 61                   ; >= ~4 s: clamp (a broken file)
        jae  .cap
        mov  bx, 1000
        div  bx                       ; AX = ms (DX < 61 so no overflow)
        cmp  ax, 4000
        jbe  .go
.cap:
        mov  ax, 4000
.go:
        test ax, ax
        jz   .r
        call ms_delay
.r:
        pop  dx
        pop  bx
        pop  ax
        ret

m_sent1:   db '   Played ',0
m_mt32tag: db ' (MT-32 mode)',0
m_fnf1:    db '   ',0
m_fnf2:    db ' not found - put it in this folder, or give its path',13,10,0
m_fbad1:   db '   ',0
m_fbad2:   db ' is not a usable Standard MIDI File',13,10,0
m_tphrase: db '   TEST: C-E-G-C sent to the MPU-401 on MIDI channel 2',13,10,0
m_tnone:   db '   TEST: none for this card; its sound comes from its own software.'
           db 13,10,0
m_noplay:  db '   /PLAY: no MPU-401 is mapped on this card (an ES1688 card needs /MPU).'
           db 13,10,0
