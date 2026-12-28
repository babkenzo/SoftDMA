# AUDIGO

AUDIGO switches on PC Card (PCMCIA) sound, synth and MIDI cards under DOS, so
that games and music programs can use them. It is one small program
(`AUDIGO.COM`, about 30 KB) for eight families of cards, and it works on:

- laptops with a standard PC Card controller,
- machines running PCMCIA Card Services,
- the HP OmniBook 300/425/430,
- the HP 100LX/200LX palmtop.

It needs no driver of its own and runs on any CPU from the 8086 up.

## What you need

- A DOS machine with a PC Card slot (see Machines below).
- One of the cards listed under Cards.
- For Sound Blaster digital audio in games: VSBPCMCIA
  (https://github.com/zikolas/vsbpcmcia). PC Card slots carry no DMA, so
  games cannot play digital sound on these cards by themselves; VSBPCMCIA
  does it for them. FM music, MIDI and the gameport work without it.
- For the TDK and Yamaha synth cards: the card's own synth software.

## Getting started

1. Insert the card. On the HP palmtop, do this with the palmtop switched off.
2. Run:

   ```
   AUDIGO
   ```

3. AUDIGO finds the machine and the card, sets the card up and prints what it
   did. For a Roland SCP-55 on a Toshiba laptop:

   ```
   AUDIGO 1.1 - PC Card sound/synth/MIDI enabler (PCIC/CS/OB/LX)
   Host: 82365-class PCIC (direct)
   Roland SCP-55: socket 1 (auto)
      CIS: Roland PCMCIA Sound Card  (MANFID C00C/0001)
      COR @ 400h index 01 (verified)
      MPU-401 330 (UART ready)  codec 338 (responding, ID 8A)  IRQ 5
      I/O windows: win0 330-33F
   ```

   That is: the card and its socket, its identity, the configuration AUDIGO
   chose, the ports the card now answers on (the MIDI port at 330h, the codec
   at 338h), its IRQ, and the port range opened for it.

4. Start your game or music program.

A card forgets its setup when it loses power, so run AUDIGO after every
reboot and every card change. A launcher batch file or `AUTOEXEC.BAT` is the
usual place. Under Card Services AUDIGO stays loaded and sets up a card when
it is inserted.

## Everyday commands

| Command | What it does |
|---|---|
| `AUDIGO` | find the card and set it up |
| `AUDIGO /T` | set it up and play a short test sound |
| `AUDIGO /PLAY=SONG.MID` | set it up, then play a MIDI file through the card's MIDI port |
| `AUDIGO /OFF` | switch the card off again (not on the OmniBook) |
| `AUDIGO /W=DC00` | use segment DC00 to read the card, when a memory manager uses D000 |
| `AUDIGO /CARD=SCP` | look only for one family of cards |
| `AUDIGO /?` | list every option |

## Cards

| `/CARD=` | Cards | What you get |
|---|---|---|
| `ES` | RATOC REX-5571/5572, Panasonic/KME KXL-C101, Eiger EPX-AA2000, IBM Portable CD-ROM (sound part) | an ESS ES1688: Sound Blaster Pro-compatible audio and FM music; MIDI out and a gameport on the REX-5571/5572 |
| `SCP` | Roland SCP-55 | a Roland Sound Canvas (GS) synth on an MPU-401 MIDI port, and a WSS-class codec |
| `VEW` | Panasonic CF-VEW211, CF-VEW212, CF-JSC101; NEC PC-9801N-J04 | a WSS codec and FM: OPL3 on the 211 and JSC101, OPL4 with wavetable on the 212, none on the J04 |
| `IBM` | IBM PCMCIA Audio Adapter | digital audio, through VSBPCMCIA |
| `TDK` | TDK MC-8000, DMC-9000 | an EMU8000 wavetable synth and a MIDI port, with the TDK synth software |
| `EXP` | EXP GAME/MIDI G3, EXP Game Traveler | a gameport, and a MIDI port on the G3 |
| `XG` | Yamaha PCC10XG | a Yamaha XG synth, with its synth software |
| `JOY` | I-O DATA PCJOY2 | a gameport and an MPU-401 MIDI port |

Where each card works:

| `/CARD=` | Laptops | Card Services | OmniBook | 100LX/200LX |
|---|---|---|---|---|
| `ES` | ✅ | ✅ | ✅ | ✅ |
| `SCP` | ✅ | ✅ | ❌ | ✅ |
| `VEW` | ✅ | ✅ | ✅ | ✅ |
| `IBM` | ✅ | ✅ | ❌ | ❌ |
| `TDK` | ✅ | ✅ | ✅ | ❌ |
| `EXP` | ✅ | ✅ | ❌ | ❌ |
| `XG` | ✅ | ✅ | ❌ | ❌ |
| `JOY` | ✅ | ✅ | ❌ | ✅ |

In a game's sound setup, choose AdLib or Sound Blaster FM for the FM cards,
General MIDI or Roland MPU-401 at port 330 for the synth and MIDI cards, and
Sound Blaster at port 220 when VSBPCMCIA is loaded.

## Machines

AUDIGO works out which kind of machine it is on. To force one, add `/PCIC`,
`/CS`, `/OB` or `/LX`.

### Laptops with a standard card controller (`/PCIC`)

IBM PC110 and ThinkPad 235/755/360, Toshiba laptops, and most machines with
an Intel 82365-compatible controller (Cirrus, Ricoh, Vadem). AUDIGO reads the
card through a 16 KB window at segment D000. If EMM386, JEMM or another
memory manager has that segment, add `/W=DC00`, or exclude D000-DFFF in the
memory manager.

### Card Services (`/CS`)

With a PCMCIA Card Services driver loaded, AUDIGO stays resident (about
8 KB) and sets up a card as soon as it is inserted. Running AUDIGO again
changes the setup in place; `AUDIGO /OFF` releases the card. With
`/CARD=`, two different cards can each have their own resident copy.

### HP OmniBook 300/425/430 (`/OB`)

The OmniBook's slot cannot reach the odd-numbered registers of most 8-bit
cards, so the cards marked ❌ cannot work there. AUDIGO names such a card and
says why. The OmniBook always assigns the card an IRQ; `/I=` chooses which.

### HP 100LX/200LX (`/LX`)

HP rates the palmtop's PC Card slot at 150 mA at 5 V. The limit is set by the
palmtop's power supply, so the AC adapter does not raise it. Sound cards run
close to it or past it: on a 200LX the ES1688 cards drew from about 100 mA
(the IBM CD-ROM's sound part) to about 210 mA (REX-5571), estimated from the
palmtop's input current. They worked, with little margin. Attach a card's
audio or MIDI dongle before switching the palmtop on: plugging one in while it
runs can reset it.

- Insert and remove cards only with the palmtop switched off.
- No IRQ is used unless you give `/I=` (3, 5, 6 or 7); music and MIDI need
  none.
- On an ES1688 card, FM is at port 388h. `/MPU` uses that port slot for the
  MIDI port instead; FM then stays reachable at the Sound Blaster port + 8.
- On a CF-VEW211/212, `/SPKR` plays the card through the palmtop's own
  speaker, and `/SPKR=0..3` sets its volume (off, soft, medium, loud).
- For MIDI files, `AUDIGO /PLAY=` works there, and so does DOSMid:
  `DOSMID /noxms /mpu=330 SONG.MID` (larger files load slowly).

## All options

```
AUDIGO [/PCIC|/CS|/OB|/LX] [/CARD=name] [/S=n] [/I=n] [/W=D000] [/F] [/OFF]
       [/T] [/PLAY=file] [/V] [card options]
```

| Option | Meaning |
|---|---|
| `/CARD=name` | only this family: `ES`, `SCP`, `VEW`, `IBM`, `TDK`, `EXP`, `XG`, `JOY` |
| `/S=n` | only this socket (laptops 0-7, OmniBook 1-2, palmtop 1) |
| `/I=n` | the IRQ to use |
| `/W=hex` | the segment used to read the card (laptops) |
| `/F` | set the card up even if its identity cannot be read; needs `/S=n` and `/CARD=` |
| `/OFF` | switch the card off again |
| `/T` | a test sound: an FM tone on ES1688 and VEW cards, a short C-E-G-C on MIDI channel 2 on the SCP-55 and PCJOY2 |
| `/PLAY=file` | play a MIDI file through the card's MIDI port |
| `/V` | more detail in the summary |

Card options:

| Card | Options |
|---|---|
| ES | `/SB=hex` Sound Blaster port, `/FM[=hex]` FM port, `/MPU[=hex]` MIDI port, `/JOY` gameport, `/NOFM` `/NOMPU` `/NOJOY` leave one out, `/G=hex` amplifier setting, `/C=hex` configuration (with `/F`), `/P` pulse IRQ (OmniBook) |
| SCP | `/MPU=330\|370\|3B0` port, `/LINE[=0..8]` line-in volume, `/RESET` reset the Sound Canvas, `/MT32` MT-32 mode, `/SYSEX=hex` send a SysEx message |
| VEW | `/IO=530\|E80\|F40\|604` codec port, `/VOL=0..63` output attenuation, `/SPKR[=0..3]` sound to the PC speaker, `/NOFM` no FM, `/MIDI` MIDI mode (CF-VEW212) |
| IBM | `/IO1=250\|650\|A50\|E50` control port, `/IO2=hex` data port |
| TDK | `/IO1=hex` `/IO2=hex` synth ports, `/IOW=hex` |
| EXP | `/IO=200\|208` port, `/MIDI[=hex]` the MIDI port's address (laptops) |
| XG | `/IO=390\|3A0\|3B0\|0D0\|1D0\|2D0` port, `/DIN` MIDI in from the DIN socket, `/SPKR` sound to the PC speaker, `/NORTC` |
| JOY | `/MPU[=hex]` MIDI port, `/NOMPU` `/NOJOY` leave one out |

`/MPU`, `/FM` and `/JOY` switch on that part of a card, and `=hex` also sets
its port. On the SCP-55 the codec moves with the MIDI port (it sits at the
port + 8). Values can be written `/S=1`, `/S:1` or `/S1`.

## Playing MIDI files

`/PLAY=file` sends a Standard MIDI File to the card's MPU-401 MIDI port: the
SCP-55's Sound Canvas, the PCJOY2's MIDI out, or a REX-5571/5572's MIDI out
with `/MPU`. It plays one-track (format 0) files of up to 16 KB. For larger or
multi-track files use a MIDI player such as DOSMid. On the SCP-55,
`/MIDI=file` does the same.

An MT-32 or CM-32L listens on MIDI channels 2-10 only, so a test on channel
1 stays silent on one. The `/T` phrase uses channel 2.

## When something goes wrong

| Message or problem | What to do |
|---|---|
| `No supported card found` | Check the card is fully in. On the palmtop, insert it with the power off. The summary shows the identity of any card it did not recognise. |
| `the CIS reads a stuck fill (dead EEPROM?)` | The card's identity memory has failed (known on the CF-VEW21x). Run `AUDIGO /F /S=n /CARD=VEW` and repair the card with VEWCIS. |
| `Probe window D000 in use by another card; using ...` | Nothing to do: AUDIGO moved its window. |
| The machine hangs when AUDIGO reads the card | A memory manager uses D000: add `/W=DC00` or exclude D000-DFFF. |
| `Refused: an I/O range would touch ...` | The port you chose overlaps the card controller or the serial port COM1. Choose another. |
| A card says it cannot work on this machine | Use it on one of the machines marked ✅. |
| No digital sound in games | Load VSBPCMCIA after AUDIGO. |
| An MT-32 or CM-32L stays silent | Use MIDI channels 2-10. |

AUDIGO never opens a port range over the card controller (3E0h-3E7h) or the
serial port COM1 (3F8h-3FFh), and on the palmtop it leaves the palmtop's own
ports alone.

## Building

With NASM: `./build.sh`, or in `src` on a DOS machine:
`nasm -f bin AUDIGO.ASM -o AUDIGO.COM`. `doc/DESIGN.md` describes how AUDIGO
is put together.

## Licence and credits

GPL v2; see `LICENSE`.

AUDIGO is clean-room work. It was built from each card's own identity data,
the public PC Card and controller specifications, HP's 100LX/200LX
developer's guide, and the public register descriptions of the chips. Two
exceptions: the PCC10XG's wake-up sequence came from analysing Yamaha's
Windows drivers (no vendor code is reproduced), and the IBM Audio Adapter's
port pairs come from IBM's configuration tool. The palmtop CardBIOS request
layout follows Stefan Peichl's free CARD.ASM. DOSMid is by Mateusz Viste.
