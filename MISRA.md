# MISRA C:2012 compliance

The firmware in `src/` was brought in line with MISRA C:2012 as checked by
cppcheck's MISRA addon. This file records how it was measured, what was
fixed, and every remaining deviation with its rationale.

**Result: 120 → 0 unjustified violations.** 59 were fixed in code; the
other 61 are 47 documented deviations and 14 checker false positives or
limitations, all listed below.

| | Violations reported |
|---|---|
| Baseline (`75b224c`) | 120 |
| Batch 1: reserved identifiers, declarations (`e3e4c46`) | 115 |
| Batch 2: essential type model (`d4dd66c`) | 98 |
| Batch 3: control flow (`aee929c`) | 77 |
| Batch 4: precedence, side effects (`5033a4e`) | **61** |

## Scope and method

- **Code checked:** the firmware sources `src/*.c` and the headers they
  include. The host unit test (`test/`) and Python tools are out of scope.
- **Tool:** cppcheck 2.22.0 with its bundled `misra.py` addon (free
  version).
- **Counting:** unique (file, line, rule) triples. A header included by
  several `.c` files is counted once per line.

To reproduce:

```sh
mkdir -p /tmp/misra && cp -r src /tmp/misra/ && cd /tmp/misra
for f in src/*.c; do
    cppcheck --quiet --dump --std=c11 --platform=arm32-wchar_t4 -Isrc "$f"
done
python3 /usr/share/cppcheck/addons/misra.py src/*.c.dump 2>&1 \
    | grep -o '^\[[^]]*\].*c2012-[0-9.]*' \
    | sed -E 's/^\[([^]]*)\].*c2012-([0-9.]*)/\1 Rule \2/' | sort -u
```

(Working on a copy keeps cppcheck's `.dump` files out of the repo; adjust
the `misra.py` path for your install.)

Two settings matter:

- `--platform=arm32-wchar_t4` makes cppcheck use the Cortex-M4's type
  sizes. Without it cppcheck assumes the 64-bit host, where `unsigned long`
  is 64 bits, and reports 6 spurious Rule 10.7 violations on expressions
  like `3UL << (pin * 2u)`. The very first run used the host platform and
  reported 126; 120 is the correct baseline.
- No system include paths are passed. Adding the toolchain's headers makes
  cppcheck report over a thousand violations inside newlib's own headers,
  which are not part of this project. The cost is the two Rule 8.4 false
  positives described below.

### Limits of this claim

The free cppcheck addon does not check every MISRA C:2012 rule or
directive, and checking with a tool is not the same as a full compliance
case (no compliance matrix, no review against the directives). What this
project can claim is: **zero unjustified violations reported by cppcheck's
MISRA C:2012 checker**, with every remaining report justified here.

## What was fixed

Every change was checked with the MISRA checker, `make` (no warnings),
`make test`, and a before/after comparison of the generated machine code.
`make codecmp` repeats that comparison against the `pre-misra` tag,
function by function and including relocations and data sections: 28 of
35 functions and all data are identical. Where the code changed:

- **`uart.c`** (restructured for 15.5, 17.8, 13.3): a differential test
  compiles the UART functions from the pre-MISRA commit (`75b224c`) and
  from the current tree, runs both on the same inputs and requires
  identical output. Run it with `make equiv`:

  | Function | Cases |
  |---|---|
  | `uart_put_float` (incl. NaN, ±inf, −0, overflow, decimals 0..12) | 2,000,000 |
  | `uart_put_u32` (incl. 0 and UINT32_MAX) | 3,000,000 |
  | `uart_put_i32` (incl. INT32_MIN) | 1,000,000 |
  | `uart_puts` (random strings with newlines) | 200,000 |
  | `uart_getc_nonblocking` (all status flags × data values) | 32,768 |
  | **Total** | **6,232,768, no differences** |

  Inputs come from a fixed-seed generator, so every run checks the same
  cases. The test was itself checked by planting five different bugs in
  `uart.c` (rounding, decimal clamping, newline handling, overrun
  handling, digit generation); each one was detected.
- **`libc_min.c`, `startup.c`**: disassembly inspected. The startup loops
  differ only in register allocation; `memcpy`/`memset` remain plain byte
  loops with no calls.
- **`temp_sensor.c`**: one calibration subtraction now runs in float
  instead of int. Same value, because 16-bit ADC codes and their
  difference are exact in float. Runs once at start-up.

| Rule | Cat. | Fixed | What it asks / what changed |
|---|---|---|---|
| 21.1 | Req | 2 | No `#define` of reserved identifiers: `__IO`/`__I` renamed `REG_RW`/`REG_RO` |
| 8.4 | Req | 2 | External definitions need a visible declaration: `vector_table` made `static` (placed by its section, never referenced by name); `SysTick_Handler` declared in `systick.h`. `<string.h>` included in `libc_min.c` (see false positives) |
| 17.7 | Req | 1 | Use or explicitly discard return values: `(void)kalman1d_step(...)` |
| 10.4 | Req | 12 | Operands of the same essential type category: `u` suffixes on constants compared with unsigned values |
| 10.8 | Req | 4 | Don't cast composite expressions to a wider or different type: cast operands instead (`(float)a - (float)b`); `time_reached()` compares the wrapped difference with 2^31 instead of casting to `int32_t` |
| 14.2 | Req | 2 | Well-formed `for` loops: startup `.data`/`.bss` loops rewritten as `while` |
| 14.4 | Req | 6 | Conditions must be essentially boolean: `time_reached()` returns `bool`; `while (n--)` replaced by an indexed loop |
| 15.5 | Adv | 5 | Single point of exit: `uart_getc_nonblocking` and `uart_put_float` restructured (helper `put_fixed()`) |
| 12.1 | Adv | 13 | Explicit precedence: parentheses on `sizeof` operands and mixed-precedence subexpressions |
| 13.3 | Adv | 5 | `++`/`--` as the only side effect: `*d++ = *s++` and `buf[n++]` split into separate statements |
| 17.8 | Adv | 6 | Don't modify parameters: work on local copies |
| 12.3 | Adv | 1 | (False positive on `float mean, var;`, a declaration, not the comma operator; split onto two lines anyway) |

Note on 12.1: cppcheck does not flag every expression of the same shape
(for example `mag * (float)pow10[d] + 0.5f` in `uart_put_float`). Only the
reported ones were changed, so 12.1 coverage is as good as the tool's.

Code size changed by +12 bytes of flash (the `put_fixed()` helper).

## Deviations

Each deviation below covers a construct that cannot be removed without
losing something the firmware needs.

### D1: Rule 11.4 (Advisory), integer-to-pointer conversion for register access: 42

| File | Count |
|---|---|
| `src/board.c` | 12 |
| `src/temp_sensor.c` | 12 |
| `src/uart.c` | 12 |
| `src/stm32f429.h` | 5 |
| `src/startup.c` | 1 |

**Construct:** peripheral macros such as
`#define GPIOB ((GPIO_TypeDef *)0x40020400UL)` and the factory calibration
addresses `TS_CAL1_ADDR` etc. Every `GPIOB->...`, `RCC->...`, `ADC1->...`
access is reported at its point of use.

**Rationale:** memory-mapped peripheral registers exist only at fixed
addresses given by the reference manual (RM0090). Converting the address to
a pointer is the only way to reach them in C, and it is how vendor headers
(CMSIS) do it.

**Mitigation:** every register struct is `volatile`-qualified, and
`stm32f429.h` checks struct layouts against the reference manual with
`_Static_assert(offsetof(...))`, so a wrong field offset fails to compile.
The casts live in one header; drivers only use the named macros.

### D2: Rule 11.5 (Advisory), `void *` converted to object pointer: 3

**Construct:** `uint8_t *d = dst;` and `const uint8_t *s = src;` in
`memcpy`/`memset` (`src/libc_min.c`).

**Rationale:** these functions must have the C standard's signatures
(`void *` parameters), because the compiler emits calls to them. Byte-wise
access through `uint8_t *` is the only way to implement them. `uint8_t` is
a character type, so the access is always correctly aligned and allowed by
the aliasing rules.

### D3: Rule 21.2 (Required), definition of reserved identifiers `memcpy`, `memset`: 2

**Rationale:** the firmware links with `-nostdlib`, but the C standard
permits GCC to emit calls to `memcpy`/`memset` on its own (struct copies,
zeroing). Without these definitions the link fails. They are defined with
exactly the standard prototypes, which `#include <string.h>` makes the
compiler check.

**Mitigation:** built with `-fno-tree-loop-distribute-patterns`, so GCC
cannot turn the loops inside them back into calls to themselves; the
disassembly confirms plain byte loops with no calls.

### D4: Rule 18.3 (Required), relational comparison of pointers to different objects: 2

Reported by cppcheck itself (`comparePointers`), not by the addon, so not
included in the counts above:
`dst < &_edata` and `dst < &_ebss` in `Reset_Handler` (`src/startup.c`).

**Rationale:** `_sdata`/`_edata` and `_sbss`/`_ebss` are linker-script
symbols marking the start and end of one memory region each. To C they
look like separate objects, but the linker guarantees they bound a single
contiguous region. This is the standard C startup idiom and runs before any
other code.

## False positives and checker limitations

### Rule 17.3 (Mandatory), function called without a visible declaration: 5

**Construct:** `__builtin_sqrtf` (`kalman.c:73`, `main.c:107`, `main.c:159`)
and `__asm volatile` in `dsb()`/`isb()` (`stm32f429.h:250-251`).

Rule 17.3 is Mandatory, so it cannot be deviated, and it is not actually
violated. It forbids calling a function the compiler has not seen
declared. `__builtin_sqrtf` is a GCC built-in that the compiler declares
itself; GCC treats a truly undeclared call as an error in C11 mode, and the
firmware builds with no diagnostics. It compiles to a single `VSQRT.F32`
instruction, so no libm is needed. `__asm` is a statement, not a function
call. The checker reports both only because it does not know these
compiler extensions.

What the code does use is **language extensions**, which MISRA covers
under Rule 1.2 (Advisory) and Directive 4.3 (assembly must be
encapsulated). The free addon checks neither, but the code follows them:
the inline assembly is confined to two one-line functions in
`stm32f429.h`, the `dsb`/`isb` barriers are required after enabling the
FPU and have no C equivalent, and the firmware is built only with GCC
(`arm-none-eabi-gcc`).

### Rule 7.3, lowercase `l` suffix: 7 (`src/main.c:175-193`)

The lines use `cal->ts_cal1`, `cal->vrefint_cal` and so on, where `cal` is
a variable name. The checker mistakes it for a numeric literal suffix.
There is no literal with an `l` suffix anywhere in the code.

### Rule 8.4, `memcpy`/`memset` without a visible declaration: 2 (`src/libc_min.c`)

`libc_min.c` includes `<string.h>`, so the compiler does see the standard
prototypes. Verified by compiling a deliberately wrong `memset` signature
with the project's flags: with the include it is a "conflicting types"
error; without it, it compiles silently. cppcheck reports 8.4 only because
it is run without system include paths (see Scope and method).

## Verification status

All batches pass `make` (no warnings) and `make test`. The final firmware
(`5033a4e`) was flashed to the NUCLEO-F429ZI on 2026-11-27 and checked over
the serial port: it boots, reads the factory calibration, measures sensor
noise, and streams samples with the filter gain converging to the predicted
steady-state value (K = 0.1075). The `+`, `-`, `R` and `r` commands all
retune the filter as expected, exercising the restructured UART receive and
float printing code.
