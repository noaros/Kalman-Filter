/**
 * @file    systick.h
 * @brief   1 ms system tick based on the Cortex-M SysTick timer.
 */
#ifndef SYSTICK_H
#define SYSTICK_H

#include <stdbool.h>
#include <stdint.h>

/** Start a 1 kHz tick interrupt from a core clock of `core_clock_hz`. */
void systick_init(uint32_t core_clock_hz);

/** Milliseconds since systick_init(). Wraps after ~49.7 days. */
uint32_t millis(void);

/** Busy-wait for at least `ms` milliseconds. */
void delay_ms(uint32_t ms);

/** SysTick exception handler: referenced only from the vector table.
 *  Overrides the weak alias to Default_Handler in startup.c. */
void SysTick_Handler(void);

/**
 * True once `now` has reached or passed `deadline`, even across the
 * 32-bit wrap-around: the subtraction is done modulo 2^32, so a deadline
 * that has passed gives a small difference and one still ahead gives a
 * huge one (>= 2^31). Correct as long as the two are < 24.8 days apart.
 * (Same test as `(int32_t)(now - deadline) >= 0`, without relying on the
 * implementation-defined unsigned-to-signed conversion.)
 */
static inline bool time_reached(uint32_t now, uint32_t deadline)
{
    return (now - deadline) < 0x80000000u;
}

#endif /* SYSTICK_H */
