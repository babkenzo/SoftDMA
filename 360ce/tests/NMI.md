# Can an NMI keep SoftDMA running during CLI?

## ThinkPad 360CE result

The 486DX2 can take a hardware NMI while its interrupt flag is clear. The missing piece is a periodic source wired or routable to that input. No suitable software-selectable route surfaced in the 360CE material reviewed or in the observed BIOS paths. This does not rule out undocumented board logic. The standard RTC continues to request IRQ8, which waits for interrupts to be enabled.

The 360CE used for the test has a BIOS date of 02/21/96 and an ISA bus. DOS had stack-switching handlers on vectors 02h and 70h. Following their saved vectors showed separate firmware paths.

| Vector | Saved BIOS entry | Observation |
|---|---|---|
| 02h | F000:E2C3 | Jumps to F000:F866. Checks port 61h bits 7 and 6, consistent with the AT hardware-error path. |
| 70h | F000:E98C | Jumps to F000:EE05. Reads RTC registers C and B, tests the periodic interrupt and services the BIOS timer. |

RTCCHK.COM was run three times with RDMA 0.4 /A loaded and idle. After syncing to a tick it held CLI for 200 refresh-bit transitions (about 3 ms), with a bounded fallback, and checked the slave PIC request register and the resident tick counter. No NMI handler was installed or hardware error induced.

| Trial | Slave IRR before | Under CLI | Tick delta inside CLI | After STI | Transitions left |
|---|---|---|---|---|---|
| 1 | 80h | 81h | 0 | 1 | 0 |
| 2 | 80h | 81h | 0 | 1 | 0 |
| 3 | 80h | 81h | 0 | 1 | 0 |

Slave bit 0 is IRQ8. Only the pending edge needs to be delivered after STI. Missed periods are not a backlog of independent interrupts. Remapping a PIC vector to 02h would still deliver a maskable INTR. CMOS port 70h bit 7 gates NMI. It does not convert the RTC into an NMI source. Executing INT 2 in software also requires code already running on the CPU. SMI is a separate firmware mechanism.

## Consequences

An external periodic NMI could in principle interrupt a DSP wait. It would not make the existing IRQ8 code safe to run there. The handler could enter during RDMA itself or between the low and high bytes of a game DMA register write. Reading the controller resets or advances the shared 8237 flip-flop. It could also interrupt a DSP command sequence. A protected-mode game may own the active IDT. A real-mode vector hook alone would not cover that case.

No practical NMI-based drop-in replacement for /W was verified. The lab driver leaves the existing optional /W logic alone. /A and /S do not arm the in-memory changes. The IRQ test establishes why RTC service stops. It does not identify the cause of a particular game's latest failure.

## Sources

- [IBM 360CSE / CE system specifications](https://macdat.net/files/pdf/ibm/psref/thinkpad_360cse_360ce.pdf)
- [Intel486 DX2 data sheet, interrupt handling and NMI input](https://www.bitsavers.org/components/intel/80486/486DX2_Data_Sheet_Feb92.pdf#page=92)
- [IBM PC AT technical reference, NMI mask and system board ports](https://bitsavers.trailing-edge.com/pdf/ibm/pc/at/6183355_PC_AT_Technical_Reference_Mar86.pdf#page=54)
- [Related ES1868 data sheet, compatibility mode and command timing](https://www.alsa-project.org/files/pub/manuals/ess/DS1868B.PDF). The 13 microsecond command window is a clue from a related chip, not a measured ES1688 guarantee.
