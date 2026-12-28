;==========================================================================
;  CONSTANTS
;==========================================================================
MODE_CS   equ 1
MODE_OB   equ 2
MODE_PCIC equ 3
MODE_LX   equ 4

; Resident-handoff protocol version.  The handoff copies the option/result
; blocks BY OFFSET between two runs of the same binary, so bump this on
; EVERY release - offsets shift with any rebuild, and a mismatched resident
; copy must be refused (reboot to replace), never driven.
AGVER     equ 0101h

; ---- families (manifest record +6, famtab index = id-1) ----------------
FAM_ES    equ 1
FAM_SCP   equ 2
FAM_VEW   equ 3
FAM_IBM   equ 4
FAM_TDK   equ 5
FAM_EXP   equ 6
FAM_XG    equ 7
FAM_JOY   equ 8
NFAM      equ 8

; famtab record
FD_FLAGS  equ 0                       ; db
FD_TAG    equ 1                       ; dw  /CARD= name (ASCIIZ, upper case)
FD_SETUP  equ 3                       ; dw  resident
FD_PLAN   equ 5                       ; dw  resident
FD_BRING  equ 7                       ; dw  resident
FD_REPORT equ 9                       ; dw  transient
FD_POST   equ 11                      ; dw  transient (0 = none)
FD_COR    equ 13                      ; dw  default COR base
FD_NAME   equ 15                      ; dw  family name for messages
FD_WHY    equ 17                      ; dw  why it has no OB backend (0 = has)
FD_WHYLX  equ 19                      ; dw  why it has no LX backend (0 = has)
FDREC     equ 21
FD_OB     equ 01h                     ; may run on the OmniBook backend
FD_LX     equ 02h                     ; may run on the HP 100LX/200LX backend
FD_TONE   equ 04h                     ; plays its own /T test sound
FD_MPU    equ 08h                     ; its M_MPU range is a real MPU-401

; ---- window plan ---------------------------------------------------------
PLMAX     equ 4
PA_16     equ 01h                     ; 16-bit data path
PA_OPT    equ 02h                     ; OB: may be skipped when out of windows
PA_A10    equ 04h                     ; OB: card decodes 10 lines - alias
                                      ;     the window base to base & 3FFh
PA_WAIT   equ 08h                     ; OB: I/O wait states (SetWindow DL=01h
                                      ;     instead of the 300 ns code 20h)
; function bits a range carries (-> mapflags)
M_FM      equ 01h
M_MPU     equ 02h
M_JOY     equ 04h
M_B       equ 08h                     ; second block (family meaning)

; ---- setup error ids (r_err; messages in errtab) -------------------------
E_NONE    equ 0
E_MPU     equ 1                       ; /MPU not a legal port for this card
E_IRQ     equ 2                       ; /I not a legal IRQ for this card
E_IO      equ 3                       ; /IO not a legal base for this card
E_SB      equ 4                       ; /SB out of range
E_FM      equ 5                       ; /FM out of range
E_WIN     equ 6                       ; windows run into 3E0h-3FFh
E_WOVL    equ 7                       ; windows overlap
E_IO2     equ 8                       ; /IO2 not legal
E_MIDI    equ 9                       ; /MIDI host base out of range
E_UNSAFE  equ 10                      ; a range touches the PCIC or COM1
E_NOTHING equ 11                      ; nothing left to enable
E_LXPORT  equ 12                      ; LX: a window would cover a palmtop port
E_LXWIN   equ 13                      ; LX: the ranges need more than 2 windows
E_SBLX    equ 14                      ; LX: KXL-C101 SB base not 220h-280h

; ---- r_stage -------------------------------------------------------------
ST_OK     equ 0
ST_IO     equ 2                       ; RequestIO refused
ST_OPT    equ 3                       ; options not legal for this card
ST_CFG    equ 4                       ; RequestConfiguration refused
ST_CHIP   equ 5                       ; configured, chip did not answer
ST_WRONG  equ 6                       ; not a card of ours
ST_NOCARD equ 7                       ; empty socket / CIS unreadable

TDMAX   equ 90h                       ; CS tuple-data buffer size
VBMAX   equ 80h                       ; VERS_1 capture buffer size
CISLEN  equ 1024                      ; dense CIS bytes pulled per probe
SETTLEP equ 250                       ; CIS settle gate cap: 250 x 20ms = ~5s
RFAM    equ 32                        ; per-family result area
SMFMAX  equ 16384                     ; /MIDI file buffer (SCP-55)
SYXMAX  equ 128                       ; /SYSEX byte buffer
FNMAX   equ 80                        ; /MIDI value buffer

PCIC_BASE equ 3E0h

; OB (OmniBook 300/425/430) probed constants - see doc/RECON-425.md
OB_WIN_ATTR equ 0Eh                   ; mem window attrs (DH bit0 INVERTED here)
OB_WIN_IO   equ 05h                   ; I/O window attrs
OB_SPEED    equ 20h                   ; 300 ns: the memory-window code; kept for
                                      ; I/O windows the parents proved with it
OB_WAIT     equ 01h                   ; I/O wait-state code (PA_WAIT windows)
OB_ATTRSEG  equ 0D000h                ; window 0 host base (probed idle/free)
; LX (HP 100LX/200LX) - Developer's Guide + CICDEMO; proven by LX1688GO and
; LXVEWGO on a 200LX
LX_SOCK     equ 1                     ; the palmtop's only socket
LX_WIN      equ 9                     ; first SS I/O window (9, then 10)
LX_VPP      equ 11h                   ; Vpp1|Vpp2 = entry 1 (5 V): the ROM's state
LX_MSLOOP   equ 111                   ; port-80h reads per ms if lx_cal can't tell
SS_SETWIN   equ 89h
SS_GETSOCK  equ 8Dh
SS_SETSOCK  equ 8Eh
CB_READ     equ 08h                   ; CardBIOS memory functions
CB_WRITE    equ 09h
