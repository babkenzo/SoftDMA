;==========================================================================
;  TRANSIENT DATA
;==========================================================================
o_mode:    db 0                       ; 0 = auto-detect
o_wseg:    dw 0D000h                  ; attr probe window segment
o_wgiven:  db 0
sock:      db 0                       ; current socket (OB/PCIC)
sawunk:    db 0                       ; a card we don't know was seen
sawdead:   db 0                       ; a dead-CIS card was seen
sawcard:   db 0
nosup:     db 0                       ; card can't run on this backend
told:      db 0                       ; a verdict line was printed already
failwhy:   db 0
drvmap:    db 0                       ; OB: the ROM mapped this socket as a drive
reclaim:   db 0
vw_ah:     db 0
vw_cf:     db 0
vw_dh:     db 0                       ; OB: ...and we switched that window off
gotcfg:    db 0
cisdead:   db 0
cisfill:   db 0
linkto:    dw 0
linked:    db 0
rep_sock:  db 0                       ; summary inputs
rep_irq:   db 0FFh
any_chip:  db 0
wcount:    db 0                       ; mapped-window list for the summary
wnum:      db 0,0,0,0
wbase:     dw 0,0,0,0
wsize:     dw 0,0,0,0
; OB scratch
cw_i:      db 0
aw_i:      db 0
aw_base:   dw 0
aw_size:   dw 0
aw_attr:   db 0
aw_dl:     db 0
qstat:     db 0,0,0,0
qbase:     dw 0,0,0,0
qsize:     dw 0,0,0,0
gw_n:      db 0
w0_bl:     db 0
w0_cx:     dw 0
w0_dx:     dw 0
w0_si:     dw 0
w0_di:     dw 0
w0held:    db 0
om_i:      db 0
om_note:   dw 0
ob_irq:    db 0
; LX scratch
lx_try:    db 0                       ; CIS read tries left
lx_irq:    db 0FFh                    ; IRQ steered (FFh = none)
lx_vppi:   db 0                       ; Vpp state as GetSocket reported it
lx_vol:    db 0                       ; speaker drive level read back
lx_val:    db 0                       ; one-byte CardBIOS buffer
lx_cbax:   dw 0                       ; CardBIOS status of the last call
lx_head:   dw 0, 0                    ; CIS bytes 0-3, second read
lx_wn:     db 0                       ; SS window being set
lg_i:      db 0
lg_note:   dw 0
lw_n:      db 0                       ; fitted windows
lw_base:   dw 0, 0
lw_size:   dw 0, 0
lw_mbit:   db 0, 0
lx_mpkt:                              ; CardBIOS read/write request
lm_len:    db 16
lm_func:   db CB_READ
lm_sock:   db LX_SOCK                 ; a byte in this packet
lm_mtype:  db 0                       ; 0 = attribute memory
lm_mhand:  dw 0
lm_tlen:   dw 1
lm_coff:   dd 0                       ; attribute address / 2
lm_bptr:   dw 0
lm_bseg:   dw 0
; PCIC scratch
pc_idx:    dw PCIC_BASE
pc_off:    db 0
p_wason:   db 0
p_s03:     db 0
p_s06:     db 0
p_s10:     db 0
p_s11:     db 0
p_s12:     db 0
p_s13:     db 0
p_s14:     db 0
p_s15:     db 0
pw_pg:     dw 0
pw_pg2:    dw 0
settlen:   dw 0                       ; 20ms polls the CIS settle gate took
mw_seg:    dw 0
mw_cs:     dw 0
mw_ce:     dw 0
mw_sk:     db 0
mw_en:     db 0
mw_w:      db 0
mw_rb:     db 0
mw_ws:     dw 0
mw_we:     dw 0
mf_save:   db 0
; CS transient scratch
ibuf:      times 50h db 0
qcopy:     times 16 db 0
res_seg:   dw 0
res_off:   dw 0
fptr:      dd 0
hndoff:    db 0
sawopt:    db 0
res_badver: db 0
; command line
pa_prev:   db 0
pa_bare:   db 0
pa_tok:    dw 0
pa_name:   times 8 db 0
en_mt32:   db 0
mt32tag:   db 0
o_fname:   dw 0
o_play:    db 0                       ; /PLAY= given
played:    db 0                       ; a MIDI file went out this run
syx_len:   dw 0
; SMF player (SCP-55)
smflen:    dw 0
smf_p:     dw 0
smf_end:   dw 0
smf_div:   dw 0
smf_tempo: dd 0
uspt:      dw 0
smf_rs:    db 0

cisbuf:                               ; CISLEN dense CIS bytes (trailing BSS)
sysexbuf   equ cisbuf + CISLEN        ; SYXMAX
fnamebuf   equ sysexbuf + SYXMAX      ; FNMAX
smfbuf     equ fnamebuf + FNMAX       ; SMFMAX
BSSEND     equ smfbuf + SMFMAX         ; must stay well below the stack
