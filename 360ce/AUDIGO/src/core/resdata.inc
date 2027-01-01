;==========================================================================
;  RESIDENT DATA  (kept when /CS mode goes TSR)
;==========================================================================
; Control-channel signature at fixed offset 103h: a later run finds the
; resident copy by scanning MCBs for this, copies fresh options in, and
; far-calls sigentry so the RESIDENT client swaps its own CS resources.
sig      db 'AUGO'                    ; @103
sigver   dw AGVER                     ; @107 must match exactly for a handoff
sigentry dw cs_reconfig               ; @109
o_card   db 0                         ; @10B /CARD= family filter (0 = any);
                                      ;      a handoff needs the same filter

handle   dw 0                         ; CS client handle
live     db 0                         ; 0 = queue events, 1 = act on them
inbusy   db 0                         ; re-entrancy guard
regdone  db 0                         ; saw REGISTRATION_COMPLETE
cfged    db 0                         ; card is configured
oursock  dw 0FFFFh
n_sock   db 2                         ; CS socket count
cur_mode db MODE_CS                   ; backend the resident code serves
wasup    db 0                         ; PCIC: socket was already powered
k_nosup  db 0                         ; family can't run on cur_mode
msloop   dw 1000                      ; ms_delay: port-80h reads per ms

; ---- option block (contiguous: a CS handoff copies o_sock..O_LEN) --------
o_sock   db 0FFh                      ; FFh = auto
o_irq    db 0FFh                      ; FFh = not given (family default)
o_force  db 0
o_off    db 0
o_sb     dw 0220h                     ; ES1688 SB base
o_fm     dw 0388h                     ; ES1688 FM port
o_mpu    dw 0330h                     ; MPU port (ES1688, SCP-55 base, PCJOY2)
o_mpugv  db 0
o_io1    dw 0                         ; /IO= /IO1= (family meaning)
o_io1gv  db 0
o_io2    dw 0                         ; /IO2=
o_io2gv  db 0
o_fmon   db 0                         ; /FM named
o_mpuon  db 0                         ; /MPU named
o_joyon  db 0                         ; /JOY named
o_nofm   db 0
o_nompu  db 0
o_nojoy  db 0
o_cfg    db 0                         ; /C force config index (0 = none)
o_gpoval db 0
o_gpoov  db 0                         ; /G given
o_tone   db 0
o_pulse  db 0
o_line   db 0FFh                      ; SCP-55 /LINE gain (FFh = off)
o_reset  db 0                         ; SCP-55 /RESET
o_vol    db 24                        ; VEW /VOL
o_spkr   db 0                         ; /SPKR
o_spkvol db 0FFh                      ; /SPKR=n: LX speaker level (FFh = keep)
o_midi   db 0                         ; /MIDI given
o_mhost  dw 0                         ; /MIDI=hex (EXP host base)
o_din    db 0                         ; XG /DIN
o_nortc  db 0                         ; XG /NORTC
o_iow    db 0                         ; TDK /IOW (0 = default)
o_verb   db 0                         ; /V
O_LEN    equ $-o_sock

; ---- identity / result block (contiguous: handoff copies R_LEN back) ----
arg_sock dw 0                         ; input to cs_configure
r_stage  db 0                         ; ST_*
r_code   dw 0                         ; CS status of the failing call
r_err    db 0                         ; E_* when r_stage = ST_OPT
manfid   dw 0                         ; CISTPL_MANFID: TPLMID_MANF
         dw 0                         ;                TPLMID_CARD
matched  db 0                         ; 1 = manifest hit (0 = forced)
famptr   dw 0                         ; famtab record of the card
k_fam    db 0
k_model  db 0                         ; manifest model byte (family meaning)
k_name   dw n_unk                     ; card's name (transient string)
k_irq    db 0FFh                      ; effective IRQ (FFh = none)
k_io1    dw 0                         ; effective bases (family meaning)
k_io2    dw 0
k_cor    db 0                         ; effective COR index (report)
k_flags  db 0                         ; family use
cfgbase  dw 0400h                     ; COR base from CISTPL_CONFIG
r_irq    db 0FFh                      ; CS granted IRQ (FFh = none)
r_ir1    dw 0                         ; CS IRQ ladder step-1 refusal status
r_ir2    dw 0                         ; CS IRQ ladder step-2 refusal status
r_vpp5   db 0                         ; BAD_VPP rung fired: no Vpp-off level
r_corvf  db 0                         ; 0 = not checked, 1 = ok, 2 = mismatch
r_corrb  db 0                         ; COR readback
r_cor2rb db 0                         ; second COR readback
r_cor2st dw 0                         ; CS: AccessConfigurationRegister status
r_mfall  db 0                         ; PCIC win1 offset refused -> native
r_noccsr db 0                         ; CS: the stack refused the CCSR write
mapflags db 0                         ; M_* mapped this run
rfam     times RFAM db 0              ; family results (see cards/*.inc)
verslen  dw 0                         ; VERS_1 strings length in versbuf
versbuf  times VBMAX db 0             ; VERS_1 strings (0-separated)
R_LEN    equ $-arg_sock

qcnt     db 0                         ; CS event queue (registration window)
queue    times 16 db 0                ; 8 x (event, socket)

; ---- window plan (filled by the family's plan routine) -------------------
pl_n      db 0
pl_base   dw 0,0,0,0
pl_size   dw 0,0,0,0
pl_attr   db 0,0,0,0                  ; PA_*
pl_mbit   db 0,0,0,0                  ; M_* the range carries
pl_note   dw 0,0,0,0                  ; OB skip note (transient string)
pl_pccor  db 0                        ; COR value written on PCIC
pl_obcor  db 0                        ; COR value written on OB
pl_cscor  db 0                        ; CS option register
pl_cslvl  db 0                        ; 1 = OR 40h into pl_cscor only if an
                                      ;     IRQ was granted
pl_ccsr   db 0FFh                     ; CCSR (FFh = leave alone)
pl_cor2   dw 0                        ; second COR offset (0 = none)
pl_irqmsk dw 0                        ; CS IRQ ladder step 3 bitmap
pl_lines  db 10                       ; CS IOAddrLines
pl_pwr    db 0B0h                     ; PCIC reg 02h
pl_r03    db 60h                      ; PCIC reg 03h, no IRQ
pl_r03i   db 70h                      ; PCIC reg 03h | IRQ, IRQ steered
pl_r07    db 0                        ; PCIC reg 07h
pl_r06x   db 0                        ; PCIC reg 06h extra bits
pl_w1off  dw 0                        ; PCIC win1 card offset (0 = none)
pl_w1set  db 0                        ; 1 = write regs 38h/39h even when 0
pl_spk16  db 0                        ; 1 = PCIC reg 16h bit 4 (host #SPKR)
pl_obirq  db 10                       ; OB steer when none (SS refuses none)
pl_lxcor  db 0                        ; COR value written on the LX

; ---- Card Services function codes ----------------------------------------
CS_DEREG        equ 02h
CS_FIRSTTUPLE   equ 07h
CS_NEXTTUPLE    equ 0Ah
CS_INFO         equ 0Bh
CS_TUPLEDATA    equ 0Dh
CS_REGISTER     equ 10h
CS_RELIO        equ 1Bh
CS_RELIRQ       equ 1Ch
CS_RELCFG       equ 1Eh
CS_REQIO        equ 1Fh
CS_REQIRQ       equ 20h
CS_REQCFG       equ 30h
CS_ACCESSCFG    equ 36h

EV_REMOVAL      equ 05h
EV_CLIENTINFO   equ 14h
EV_INSERT       equ 40h
EV_REGCOMPLETE  equ 82h

; ---- CS argument packets -------------------------------------------------
p_reg:   dw 0004h                     ; attributes: I/O client
         dw 0080h                     ; event mask: card-detect change
         dw 0                         ; client data word  (-> DI)
p_regsel dw 0                         ; client data selector (-> DS), = our CS
         dw 0                         ; client data offset (-> SI)
         dw 0                         ; reserved
         dw 0210h                     ; expected CS version 2.10
P_REG_LEN equ 0Eh

p_tup:   dw 0                         ; +00 socket
         dw 0                         ; +02 attributes
         db 0                         ; +04 desired tuple code
         db 0                         ; +05 tuple offset (GetTupleData)
         dw 0                         ; +06 flags
         dd 0                         ; +08 Link state
         dd 0                         ; +0C CIS state
         dw 0                         ; +10 first/next: ret code+link / data: maxlen
         dw 0                         ; +12 data: (ret) length
tdata:   times TDMAX db 0             ; +14 tuple data
P_TUP1_LEN equ 12h
P_TUPD_LEN equ 14h + TDMAX

p_io:    dw 0                         ; +00 socket
         dw 0                         ; +02 base port 1
         db 0                         ; +04 size 1
         db 0                         ; +05 attrs 1 (0 = 8-bit, 08h = 16-bit)
p_io_b2  dw 0                         ; +06 base port 2
p_io_s2  db 0                         ; +08 size 2
         db 0                         ; +09 attrs 2
         db 10                        ; +0A address lines decoded
P_IO_LEN equ 0Bh

p_irq:   dw 0                         ; +00 socket
         dw 0                         ; +02 attributes
         db 0                         ; +04 (ret) assigned IRQ
p_irq_i1 db 0                         ; +05 IRQ info 1
p_irq_i2 dw 0                         ; +06 IRQ info 2 (bitmap)
P_IRQ_LEN equ 8

p_cfg:   dw 0                         ; +00 socket
p_cfg_at dw 0002h                     ; +02 attrs: bit1 = IRQ active
p_cfg_vc db 50                        ; +04 Vcc  (tenths of a volt)
p_cfg_v1 db 0                         ; +05 Vpp1
p_cfg_v2 db 0                         ; +06 Vpp2
         db 02h                       ; +07 interface: I/O+memory
p_cfg_cb dd 00000400h                 ; +08 config register base
p_cfg_st db 0                         ; +0C status reg (CCSR)
         db 0                         ; +0D pin reg
         db 0                         ; +0E copy reg
p_cfg_op db 60h                       ; +0F option reg (COR)
p_cfg_pr db 01h                       ; +10 present regs
         db 0                         ; +11 ext status
P_CFG_LEN equ 12h

p_rel:   dw 0                         ; ReleaseConfiguration: socket
P_REL_LEN equ 2

p_rirq:  dw 0                         ; ReleaseIRQ: socket
         dw 0                         ;   attributes
p_rirq_i db 0                         ;   IRQ to release
P_RIRQ_LEN equ 5

p_acr:   dw 0                         ; AccessConfigurationRegister: socket
p_acr_a  db 0                         ;   action (0 = read, 1 = write)
p_acr_o  db 0                         ;   offset from the config base
p_acr_v  db 0                         ;   value
P_ACR_LEN equ 5
