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
| Behaviour change | **None.** Machine code was identical for most files. The UART code, which was restructured, was compared with its pre-MISRA version on **6.2 million inputs with no differences** (`make equiv`, test in `test/uart_equiv/`). The other code whose machine code changed (memcpy/memset and startup loops, one calibration subtraction) was checked by inspecting the disassembly. The firmware was also tested on the NUCLEO-F429ZI board. |
| Code size change | +12 bytes of flash (4460 → 4472 B) |

Progress by batch: 120 → 115 → 98 → 77 → 61 reported, with all 61
remaining reports justified in MISRA.md.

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
