; Modified 2026-12-28 for RX2: Ratoc MPU selection or banner.
;==========================================================================
;  MESSAGES  (family-specific ones live beside each family's summary)
;==========================================================================
; Modified 2026-12-16 to distinguish this local build.
m_banner:  db 'AUDRX2 1.1-RX2 - PC Card sound/synth/MIDI enabler (PCIC/CS/OB/LX)',13,10,0
m_help:
 db 'AUDIGO [/PCIC|/CS|/OB|/LX] [/CARD=name] [/S=n] [/I=n] [/W=D000] [/F] [/OFF]',13,10
 db '       [card options]',13,10
 db '  Cards: ES   RATOC REX-5571/5572, KXL-C101, EPX-AA2000, IBM CD-ROM',13,10
 db '         SCP  Roland SCP-55          VEW  Panasonic CF-VEW211/212,',13,10
 db '         IBM  IBM Audio Adapter           CF-JSC101, NEC PC-9801N-J04',13,10
 db '         TDK  TDK MC-8000/DMC-9000   EXP  EXP GAME/MIDI G3',13,10
 db '         XG   Yamaha PCC10XG         JOY  I-O DATA PCJOY2',13,10
 db '  /CARD=name  only this card family (needed with /FORCE)',13,10
 db '  /S=n socket  /I=n IRQ  /W=hex probe window  /F[ORCE] skip the CIS',13,10
 db '  check (needs /S and /CARD)  /OFF PCIC: power down, CS: go dormant',13,10
 db '  /T test sound  /PLAY=file MIDI file through the card',39,'s MPU-401  /V detail',13,10
 db '  ES:  /SB= /FM[=] /MPU[=] /JOY /NOFM /NOMPU /NOJOY /C= /G= /P',13,10
 db '  SCP: /MPU=330|370|3B0 /LINE[=0-8] /RESET /MT32 /MIDI=file /SYSEX=hex',13,10
 db '  VEW: /IO=530|E80|F40|604 /VOL=0-63 /SPKR[=0-3] /NOFM /MIDI (212)',13,10
 db '  IBM: /IO1=250|650|A50|E50 /IO2=   TDK: /IO1= /IO2= /IOW=hex',13,10
 db '  EXP: /IO=200|208 /MIDI[=330]   XG: /IO=390.. /DIN /SPKR /NORTC',13,10
 db '  JOY: /MPU[=330] /NOMPU /NOJOY',13,10
 db '  OB (OmniBook 300/425/430) takes ES, VEW and TDK only.',13,10
 db '  LX (HP 100LX/200LX) takes ES, SCP, VEW and JOY; /SPKR=n sets its speaker.',13,10,0
m_settle:  db 'Socket is slow: CIS settled after ',0
m_settle2: db ' x 20ms.',13,10,0
m_settlot: db '2s or more.',13,10,0
m_nosettle: db 'WARNING: CIS never settled (~5s) - an all-FF read here is NOT',13,10
           db '  proof of a blank card; see pcmcia-cis-ff-bug.md.',13,10,0
m_hostcs:  db 'Host: PCMCIA Card Services',13,10,0
m_hostob:  db 'Host: Socket Services (OmniBook)',13,10,0
m_hostpc:  db 'Host: 82365-class PCIC (direct)',13,10,0
m_hostlx:  db 'Host: HP 100LX/200LX (Socket Services + CardBIOS)',13,10,0
m_nomode:  db 'No supported PCMCIA host found (no Card Services, no Socket'
           db ' Services,',13,10,'no 82365 PCIC at 3E0h). Force a mode with'
           db ' /PCIC, /CS or /OB.',13,10,0
m_fneeds:  db '/FORCE needs /S=n and /CARD=name: without a readable CIS only you'
           db 13,10,'can say which socket holds which card.',13,10,0
m_badcard: db 'Bad /CARD: use ES, SCP, VEW, IBM, TDK, EXP, XG or JOY.',13,10,0
m_badsock: db 'Bad /S: sockets are 0..7.',13,10,0
m_badirq:  db 'Bad /I: IRQ must be 0..15.',13,10,0
m_badspk:  db 'Bad /SPKR: the level is 0..3 (off, soft, medium, loud).',13,10,0
m_ignsw:   db 'Ignoring unknown switch: ',0
m_crlf:    db 13,10,0
m_novers:  db 'unreadable',0
m_colon:   db ': ',0
m_ind:     db '   ',0
m_ind3:    db '      ',0
; ---- summary pieces ----
m_forcedtag: db ' (FORCED)',0
m_sock1:   db ': socket ',0
m_auto:    db ' (auto)',0
m_dspv:    db '  DSP v',0
m_cis:     db '   CIS: ',0
m_manf1:   db '  (MANFID ',0
m_manf2:   db 'MANFID ',0
m_corat:   db '   COR @ ',0
m_index:   db ' index ',0
m_corok:   db ' (verified)',0
m_cormis:  db ' (MISMATCH: readback ',0
m_sb:      db '   SB ',0
m_fm:      db '  FM ',0
m_mpu:     db '  MPU ',0
m_joy:     db '  JOY 201',0
m_irq:     db '  IRQ ',0
m_noirq:   db '  no IRQ',0
m_vpp5:    db '   Vpp 5V: this host has no Vpp-off level',13,10,0
m_query:   db '(?)',0
m_wins:    db '   I/O windows: ',0
m_win:     db 'win',0
m_comma:   db ', ',0
m_amp:     db '   amp-enable: GPO ',0
m_arrow:   db 'h <- ',0
m_ovr:     db ' (override)',0
m_test:    db '   TEST: OPL tone playing on SB-base FM',13,10,0
m_mpunote: db '   (MPU not confirmed - needs IRQ 5/7/9/10 and a 3x0 port)',13,10,0
m_nompu:   db '   Note: this card has no usable MPU-401 - MPU dropped.',13,10,0
m_nojoy:   db '   Note: no gameport at 201 on this card - JOY off (see'
           db ' CD20XGO).',13,10,0
m_nodsp:   db 'Card configured but SB DSP not answering at ',0
m_obirq1:  db '   Note: the OmniBook SS always steers an IRQ; this card got IRQ ',0
m_obirq2:  db '.',13,10,'   Keep it masked, or name one with /I.',13,10,0
; ---- socket verdicts (PCIC + OB) ----
m_socket:  db 'Socket ',0
m_nocards: db 'no card present/ready.',13,10,0
m_indrive: db ': in use by the system (drive window) - refused.',13,10,0
m_vsock:   db '   [probe] socket ',0
m_vcis:    db ' CIS: ',0
m_vdrv:    db ' (ROM drive window)',0
m_vwin:    db '   [probe] drive window ',0
m_vset:    db ' off: SetWindow AH=',0
m_vcf:     db ' CF=',0
m_vdh:     db ', read back DH=',0
m_reclaim: db '   Note: the ROM had mapped this card as a memory-card drive; that',13,10
           db '   window is off now (its drive letter stays Not ready).',13,10,0
m_reclaim2: db '   Note: the ROM maps this card as a memory-card drive, and its',13,10
           db '   Socket Services will not switch that window off.  It covers only',13,10
           db '   the card',39,'s common memory; its drive letter stays Not ready.',13,10,0
m_unrec:   db 'unrecognized card.',13,10,0
m_addman:  db '   Use /F /S=n /CARD=name to force it, if you are sure.',13,10,0
m_nosupp:  db 'No supported card',0
m_nocardf: db 'No /CARD=',0
m_cardw:   db ' card',0
m_found:   db ' found.  Last card seen:',13,10,0
m_anysock: db ' in any socket.',13,10,0
m_deadcis: db 'the CIS reads a stuck fill (dead EEPROM?).',13,10
           db '   A CF-VEW21x runs on /F /S=n /CARD=VEW; repair its CIS with'
           db ' VEWCIS.',13,10,0
m_deadscan: db 'A card with a dead CIS (stuck fill) was seen.',13,10
           db '   A CF-VEW21x runs on /F /S=n /CARD=VEW; repair its CIS with'
           db ' VEWCIS.',13,10,0
w_8bit:    db '   An 8-bit card: the OmniBook adapter reaches only its even'
           db ' registers,',13,10
           db '   so it cannot work here.  Use a PCIC or Card Services host.'
           db 13,10,0
w_scp:     db '   8-bit on the OmniBook: its MPU status (331h) and codec data (339h)',13,10
           db '   ports float there, so it cannot work.  Use a PCIC or Card Services'
           db 13,10,'   host.',13,10,0
w_ibm:     db '   It enables on the OmniBook, but its playback never starts there',13,10
           db '   (measured on a 425).  Use a PCIC or Card Services host.',13,10,0
wl_untried: db '   Not tried on the HP 100LX/200LX.  Use a PCIC or Card Services host.'
           db 13,10,0
wl_xg:     db '   Its synth software needs more CPU and memory than the 100LX/200LX has.'
           db 13,10,'   Use a PCIC or Card Services host.',13,10,0
wl_16bit:  db '   It needs 16-bit I/O, and the 100LX/200LX slot is 8-bit (not tried).'
           db 13,10,'   Use a PCIC or Card Services host.',13,10,0
; ---- OB mode ----
m_noss:    db 'No PCMCIA Socket Services (INT 1A) on this machine.',13,10,0
m_sserr:   db 'Socket Services error AH=',0
m_obbadsock: db 'Bad /S: OB user sockets are 1..2 (3/4 = internal storage).',13,10,0
m_obnooff: db '/OFF is not supported in OB mode.',13,10,0
; ---- LX mode ----
m_nolx:    db 'Not an HP 100LX/200LX (Int 15h AX=4DD4h): /LX runs only there.',13,10,0
m_lxbadsock: db 'Bad /S: the HP 100LX/200LX has one socket, 1.',13,10,0
m_lxvpp1:  db 'Socket 1: Vpp reads ',0
m_lxvpp2:  db 'h, not the ROM',39,'s 11h (5 V on both pins) - refused.',13,10,0
m_lxcbw:   db 'CardBIOS refused the configuration register write (AX=',0
m_lxcbw2:  db 'h).',13,10,0
m_lxoff:   db 'Socket 1: windows 9 and 10 off, the card back in memory mode.',13,10,0
m_lxpnote: db ' - would cover a palmtop port',13,10,0
m_lxcal:   db '   [probe] timing: ',0
m_lxcal2:  db ' port-80h reads a millisecond',13,10,0
m_spkrlx:  db '   #SPKR audio ON - palmtop speaker, level ',0
m_lvoff:   db 'off (/SPKR=1-3 sets one)',0
m_lvsoft:  db 'soft',0
m_lvmed:   db 'medium',0
m_lvloud:  db 'loud',0
m_note:    db 'Note: ',0
m_conflict: db ' - port range in use by another card',13,10,0
m_outwin:  db ' - out of I/O windows',13,10,0
m_iofail:  db 'I/O block unavailable',0
s_fm:      db 'FM skipped',0
s_mpu:     db 'MPU skipped',0
s_joy:     db 'JOY 201 skipped',0
s_range:   db 'an I/O range skipped',0
; ---- PCIC mode ----
m_nopcic:  db 'No 82365-class PCIC found (scanned 3E0/3E2/3E4/3E6).',13,10,0
m_nochip1: db 'No PCIC controller for socket ',0
m_nochip2: db ' (port ',0
m_wbusy1:  db 'Probe window ',0
m_wbusy2:  db ' in use by another card; using ',0
m_offdone: db ' powered off.',13,10,0
; ---- CS mode ----
m_nocs:    db 'No PCMCIA Card Services (INT 1Ah AH=AFh not answered).',13,10
           db 'Load the CS stack first, or force /PCIC.',13,10,0
m_cs:      db 'Card Services found, sockets: ',0
m_regfail: db 'RegisterClient failed, status ',0
m_reg:     db 'Registration complete event: ',0
m_regyes:  db 'yes',13,10,0
m_regno:   db 'NO (continuing anyway)',13,10,0
m_probe:   db 'Probing socket ',0
m_s_tup:   db '  no card / CIS unreadable, status ',0
m_s_wrong: db '  not a supported card:',13,10,0
m_s_opt:   db '  options refused for ',0
m_s_io:    db '  RequestIO refused, status ',0
m_s_cfg:   db '  RequestConfiguration refused, status ',0
m_nocard:  db 'Card not enabled.',13,10,0
m_resident: db 'Staying resident - insert the card and it will be'
           db ' configured.',13,10,0
m_via:     db 'Reconfigured via the resident copy:',13,10,0
m_offok:   db 'Released - the resident copy is dormant (run again to'
           db ' re-enable).',13,10,0
m_vermsg:  db 'A different AUDIGO version, or one of the enablers it replaces'
           db ' (ES1688GO,',13,10,'SCP55GO, VEW21XGO, ...), is resident -'
           db ' reboot to replace it.',13,10,0
m_offnone: db 'Nothing resident to switch off.',13,10,0
m_csnoforce: db 'Note: /FORCE is not supported in CS mode - ignored.',13,10,0

; ---- setup errors (E_*) ---------------------------------------------------
errtab:  dw 0, e_mpu, e_irq, e_io, e_sb, e_fm, e_win, e_wovl, e_io2, e_midi
         dw e_unsafe, e_nothing, e_lxport, e_lxwin, e_sblx
e_mpu:   db 'This /MPU port is not one the card offers.',13,10,0
e_irq:   db 'This /I IRQ is not one the card can use.',13,10,0
e_io:    db 'This /IO base is not one the card offers (or not on this host).'
         db 13,10,0
e_sb:    db 'Bad /SB: the base must be 200h..3D0h.',13,10,0
e_fm:    db 'Bad /FM: the port must be 200h..3DCh.',13,10,0
e_win:   db 'An I/O window runs into the PCIC/COM1 area - adjust the ports.'
         db 13,10,0
e_wovl:  db 'The I/O windows overlap - adjust the ports.',13,10,0
e_io2:   db 'This /IO2 base is not one the card offers.',13,10,0
e_midi:  db 'Bad /MIDI: the base must be 100h..3D8h (below 3E0h).',13,10,0
e_unsafe: db 'Refused: an I/O range would touch 3E0h-3E7h (PCIC) or',13,10
         db '   3F8h-3FFh (COM1).',13,10,0
e_nothing: db 'Nothing left to enable.',13,10,0
e_lxport: db 'Refused: an I/O window would cover a port the palmtop uses itself',13,10
         db '   (20h-2Fh, 40h-43h, 60h-62h, 3B0h-3BFh, 3D0h-3DFh, 3E0h-3E7h, 3F8h-3FFh).'
         db 13,10,0
e_lxwin: db 'These ports need more than the palmtop',39,'s two I/O windows.',13,10,0
e_sblx:  db 'On the palmtop the KXL-C101 takes /SB=220, 240, 260 or 280.',13,10,0

; ---- card names -----------------------------------------------------------
n_5572:  db 'RATOC REX-5572',0
n_5571:  db 'RATOC REX-5571',0
n_rato:  db 'RATOC REX-5571/5572',0
n_c101:  db 'Panasonic/KME KXL-C101',0
n_epx:   db 'Eiger Labs EPX-AA2000',0
n_ibmcd: db 'IBM Portable CD-ROM (ES1688)',0
n_scp:   db 'Roland SCP-55',0
n_vew:   db 'Panasonic CF-VEW211',0
n_v212:  db 'Panasonic CF-VEW212 (Sound Card PRO)',0
n_jsc:   db 'Panasonic CF-JSC101 (Sound SCSI Card)',0
n_j04:   db 'NEC PC-9801N-J04 (codec, no FM)',0
n_ibm:   db 'IBM PCMCIA Audio Adapter',0
n_tdk8:  db 'TDK MC-8000 (MW-8232)',0
n_tdk9:  db 'TDK DMC-9000 (MW-8432)',0
n_g3:    db 'EXP GAME/MIDI G3',0
n_gfam:  db 'EXP Game Traveler (gameport only)',0
n_xg:    db 'Yamaha PCC10XG',0
n_joy:   db 'I-O DATA PCJOY2',0
n_unk:   db 'Unknown card',0
f_es:    db 'ES1688 card',0
f_scp:   db 'Roland SCP-55',0
f_vew:   db 'Panasonic CF-VEW21x',0
f_ibm:   db 'IBM PCMCIA Audio Adapter',0
f_tdk:   db 'TDK MusicCard',0
f_exp:   db 'EXP Game Traveler',0
f_xg:    db 'Yamaha PCC10XG',0
f_joy:   db 'I-O DATA PCJOY2',0
