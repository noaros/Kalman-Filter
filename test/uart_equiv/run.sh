#!/bin/sh
# Differential test of the MISRA changes to src/uart.c: compiles the UART
# formatting/receive functions from an old revision and from the working
# tree, runs both on the same 6+ million inputs, and fails on any
# difference in output.
#
#   test/uart_equiv/run.sh [OLD_REV]      (default 75b224c, before MISRA work)
#
# Run from the repository root (`make equiv` does this).
set -eu

old_rev=${1:-75b224c}
here=test/uart_equiv
out=build/uart_equiv
mkdir -p "$out"

# Everything from uart_puts() to the end of the file: the code under test.
# uart_init()/uart_putc() touch real hardware and are left out; driver.c
# provides uart_putc().
extract() { sed -n '/^void uart_puts(/,$p'; }
git show "$old_rev:src/uart.c" | extract > "$out/old_uart.c"
extract < src/uart.c > "$out/new_uart.c"

# Compile each copy with its public names prefixed, so both can be linked
# into one program. (static helpers need no renaming.)
names="uart_puts uart_put_u32 uart_put_i32 uart_put_float uart_getc_nonblocking"
for which in old new; do
    defs=""
    for n in $names; do defs="$defs -D$n=${which}_$n"; done
    # shellcheck disable=SC2086
    ${HOSTCC:-cc} -std=c11 -O2 -Wall -Wextra -fno-math-errno \
        -include "$here/prelude.h" $defs -c "$out/${which}_uart.c" -o "$out/${which}_uart.o"
done
${HOSTCC:-cc} -std=c11 -O2 -Wall -Wextra "$here/driver.c" \
    "$out/old_uart.o" "$out/new_uart.o" -lm -o "$out/uart_equiv"

echo "uart.c at $old_rev vs working tree:"
"$out/uart_equiv"
