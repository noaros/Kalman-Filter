# MISRA C:2012 results summary

Short summary of the MISRA work on the `misra` branch. The full record
(checker command, every fix, every deviation and its rationale) is in
[MISRA.md](MISRA.md); the original plan is in [MISRA-PLAN.md](MISRA-PLAN.md).

## Final numbers

| | |
|---|---|
| Checker | cppcheck 2.22 MISRA C:2012 addon, run for the Cortex-M4 (`--platform=arm32-wchar_t4`) |
| Code covered | All firmware in `src/`: 8 C files and 6 headers, about 1,570 lines |
| Baseline | **120 violations** of 17 rules |
| Fixed in code | **59 violations** of 12 rules, in 4 commits |
| Documented deviations | **4** (47 violations): register access through cast addresses (42), `memcpy`/`memset` internals (5), plus the startup loops comparing linker-symbol addresses (Rule 18.3, reported separately by cppcheck) |
| False positives, with evidence | **14** violations of 3 rules |
| Unjustified violations left | **0** |
| Behaviour change | **None found.** How each part was checked differs; see "Behaviour verification" below |
| Code size change | +12 bytes of flash (4460 → 4472 B) |

Progress by batch: 120 → 115 → 98 → 77 → 61 reported, with all 61
remaining reports justified in MISRA.md.

## Behaviour verification

Comparing the firmware built from the pre-MISRA commit (`75b224c`, tag
`pre-misra`) with the final version, function by function, including
relocations and all data sections (`make codecmp`, in `tools/codecmp.py`):
**28 of 35 functions compile to identical machine code, all data is
identical, and only the 7 functions below differ.** Each of those was checked a
different way, and the strength of the evidence differs:

| File | Function | Instructions before → after | How it was checked |
|---|---|---|---|
| `uart.c` | `uart_put_float` | 79 → 83 | **Differential test, 2,000,000 inputs** |
| `uart.c` | `uart_getc_nonblocking` | 15 → 13 | **Differential test, 32,768 inputs** (every status-flag/data combination) |
| `uart.c` | `uart_puts` | 22 → 22 | **Differential test, 200,000 inputs** |
| `libc_min.c` | `memcpy` | 8 → 11 | Disassembly inspected: still a plain byte loop, no calls |
| `libc_min.c` | `memset` | 7 → 9 | Disassembly inspected: still a plain byte loop, no calls |
| `startup.c` | `Reset_Handler` | 36 → 36 | Disassembly inspected: same instructions, different registers |
| `temp_sensor.c` | `temp_sensor_init` | 129 → 129 | Argument: one subtraction moved from int to float; 16-bit ADC codes and their difference are exact in float, so the value is the same. Runs once at start-up |

The differential test (`make equiv`, in `test/uart_equiv/`) runs the
pre-MISRA and current `uart.c` on the same fixed-seed inputs and requires
identical output: **6,232,768 cases, no differences**. That total also
includes `uart_put_u32` (3,000,000) and `uart_put_i32` (1,000,000), whose
machine code did not change in the end. Five bugs deliberately planted in
`uart.c` were each detected, so the test can fail.

On top of that, `make test` passes, and the final firmware was flashed to
the NUCLEO-F429ZI and checked over serial (boot, calibration, filtering,
serial commands, button, LEDs).

## Scope of the claim

What the evidence supports: **zero unjustified violations reported by
cppcheck's MISRA C:2012 checker**, with every remaining report justified in
MISRA.md. It is not a claim of full or certified compliance: the free addon
does not check every rule or directive, and there is no formal compliance
matrix (see "Limits of this claim" in MISRA.md).

Notable findings along the way, both recorded in MISRA.md:

- Rule 17.3 is Mandatory, so it cannot be deviated. Its 5 reports
  (`__builtin_sqrtf`, inline `asm`) were shown to be false positives
  instead.
- Running cppcheck for the host instead of the target (`--platform`)
  produced 6 spurious Rule 10.7 reports; the corrected baseline is 120,
  not 126.

The 6.2-million-case differential test covers the UART code only. The
other changed functions were checked by disassembly inspection or by
argument, as the table above shows. A claim of "6.2 million inputs"
applies to the UART code, not to every change.
