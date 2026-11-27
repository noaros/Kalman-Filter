/*
 * Differential test: runs the pre-MISRA and current versions of the UART
 * formatting and receive functions (src/uart.c) on the same inputs and
 * requires identical results. Built and run by run.sh, which supplies the
 * two versions with old_ and new_ name prefixes.
 *
 * Inputs come from a fixed-seed xorshift generator, so every run checks
 * exactly the same cases on every machine.
 */
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

struct fake_usart {
    volatile uint32_t SR;
    volatile uint32_t DR;
};
struct fake_usart fake_usart3;

void old_uart_puts(const char *s);
void new_uart_puts(const char *s);
void old_uart_put_u32(uint32_t v);
void new_uart_put_u32(uint32_t v);
void old_uart_put_i32(int32_t v);
void new_uart_put_i32(int32_t v);
void old_uart_put_float(float v, unsigned decimals);
void new_uart_put_float(float v, unsigned decimals);
bool old_uart_getc_nonblocking(char *out);
bool new_uart_getc_nonblocking(char *out);

/* ---- capture of everything "transmitted" -------------------------------- */
static char tx[4096];
static size_t tx_len;

void uart_putc(char c)
{
    if (tx_len < sizeof tx - 1u) {
        tx[tx_len++] = c;
    }
    tx[tx_len] = '\0';
}

static void tx_reset(void) { tx_len = 0u; tx[0] = '\0'; }

/* ---- deterministic input generator ------------------------------------- */
static uint32_t rng_state = 0x12345678u;

static uint32_t rng(void)
{
    uint32_t x = rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng_state = x;
    return x;
}

/* ---- comparison bookkeeping -------------------------------------------- */
static unsigned long total_cases;
static unsigned long total_mismatches;

static void report(const char *name, unsigned long cases, unsigned long bad)
{
    printf("  %-24s %9lu cases, %lu mismatches\n", name, cases, bad);
    total_cases += cases;
    total_mismatches += bad;
}

/* Run `call_old` and `call_new` and compare what each transmitted. */
#define COMPARE_TX(bad, call_old, call_new, describe)                      \
    do {                                                                   \
        static char old_tx[sizeof tx];                                     \
        tx_reset(); call_old; memcpy(old_tx, tx, tx_len + 1u);             \
        tx_reset(); call_new;                                              \
        if (strcmp(old_tx, tx) != 0) {                                     \
            if ((bad) < 5u) {                                              \
                describe;                                                  \
                printf("    old: \"%s\"\n    new: \"%s\"\n", old_tx, tx);  \
            }                                                              \
            (bad)++;                                                       \
        }                                                                  \
    } while (0)

static void test_put_float(unsigned long n)
{
    static const float special[] = {
        0.0f, -0.0f, NAN, -NAN, INFINITY, -INFINITY, 0.9996f, 1e-9f,
        4294967295.0f, 4294967040.0f, -123.456f, 25.5f, 1e10f, -1e10f,
        0.5f, 0.05f, 0.005f, 999.9995f
    };
    const unsigned long n_special = sizeof special / sizeof special[0];
    unsigned long bad = 0u;
    for (unsigned long i = 0u; i < n; i++) {
        float v;
        if (i < n_special * 13u) {
            v = special[i % n_special];
        } else if ((i & 1u) != 0u) {
            /* every bit pattern: NaNs, infinities, denormals, huge values */
            const uint32_t bits = rng();
            memcpy(&v, &bits, sizeof v);
        } else {
            /* realistic magnitudes: temperatures, variances, gains */
            v = (float)((int32_t)(rng() % 2000001u) - 1000000)
              / (float)(1u + (rng() % 10000u));
        }
        const unsigned decimals = (unsigned)(i % 13u);   /* 0..12, incl. clamping */
        COMPARE_TX(bad, old_uart_put_float(v, decimals),
                   new_uart_put_float(v, decimals),
                   printf("    put_float(%a, %u)\n", (double)v, decimals));
    }
    report("uart_put_float", n, bad);
}

static void test_put_u32(unsigned long n)
{
    static const uint32_t edge[] = {
        0u, 1u, 9u, 10u, 99u, 100u, 999999999u, 1000000000u,
        4294967294u, 4294967295u
    };
    const unsigned long n_edge = sizeof edge / sizeof edge[0];
    unsigned long bad = 0u;
    for (unsigned long i = 0u; i < n; i++) {
        /* shifting spreads the cases evenly over 1- to 10-digit numbers */
        const uint32_t v = (i < n_edge) ? edge[i] : (rng() >> (rng() % 32u));
        COMPARE_TX(bad, old_uart_put_u32(v), new_uart_put_u32(v),
                   printf("    put_u32(%u)\n", v));
    }
    report("uart_put_u32", n, bad);
}

static void test_put_i32(unsigned long n)
{
    static const int32_t edge[] = {
        0, 1, -1, 9, -9, 10, -10, INT32_MAX, INT32_MIN, INT32_MIN + 1
    };
    const unsigned long n_edge = sizeof edge / sizeof edge[0];
    unsigned long bad = 0u;
    for (unsigned long i = 0u; i < n; i++) {
        const int32_t v = (i < n_edge) ? edge[i]
                        : (int32_t)(rng() >> (rng() % 32u)) * (((i & 1u) != 0u) ? -1 : 1);
        COMPARE_TX(bad, old_uart_put_i32(v), new_uart_put_i32(v),
                   printf("    put_i32(%d)\n", v));
    }
    report("uart_put_i32", n, bad);
}

static void test_puts(unsigned long n)
{
    static const char *const fixed[] = {
        "", "\n", "a", "hello\nworld\n", "\n\n\r\n", "x\ny", "# Q=0.001\n"
    };
    const unsigned long n_fixed = sizeof fixed / sizeof fixed[0];
    unsigned long bad = 0u;
    char s[200];
    for (unsigned long i = 0u; i < n; i++) {
        if (i < n_fixed) {
            strcpy(s, fixed[i]);
        } else {
            const uint32_t len = rng() % (uint32_t)(sizeof s);
            for (uint32_t j = 0u; j < len; j++) {
                const uint32_t r = rng();
                s[j] = ((r & 3u) == 0u) ? '\n' : (char)(' ' + ((r >> 2) % 95u));
            }
            s[len] = '\0';
        }
        COMPARE_TX(bad, old_uart_puts(s), new_uart_puts(s),
                   printf("    puts(\"%s\")\n", s));
    }
    report("uart_puts", n, bad);
}

/* Every combination of the 6 low status-register bits (incl. RXNE, ORE)
 * with every 9-bit data-register value: return value, received byte, and
 * whether *out was written must all match. */
static void test_getc(void)
{
    unsigned long cases = 0u;
    unsigned long bad = 0u;
    for (uint32_t sr = 0u; sr < 64u; sr++) {
        for (uint32_t dr = 0u; dr < 512u; dr++) {
            char out_old = '\x7f';
            char out_new = '\x7f';
            fake_usart3.SR = sr; fake_usart3.DR = dr;
            const bool r_old = old_uart_getc_nonblocking(&out_old);
            fake_usart3.SR = sr; fake_usart3.DR = dr;
            const bool r_new = new_uart_getc_nonblocking(&out_new);
            if ((r_old != r_new) || (out_old != out_new)) {
                if (bad < 5u) {
                    printf("    getc SR=0x%02x DR=0x%03x: old %d 0x%02x, new %d 0x%02x\n",
                           sr, dr, r_old, (unsigned)(uint8_t)out_old,
                           r_new, (unsigned)(uint8_t)out_new);
                }
                bad++;
            }
            cases++;
        }
    }
    report("uart_getc_nonblocking", cases, bad);
}

int main(void)
{
    test_put_float(2000000u);
    test_put_u32(3000000u);
    test_put_i32(1000000u);
    test_puts(200000u);
    test_getc();
    printf("  %-24s %9lu cases, %lu mismatches\n", "TOTAL", total_cases, total_mismatches);
    return (total_mismatches == 0u) ? 0 : 1;
}
