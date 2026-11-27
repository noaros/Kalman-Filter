/*
 * Force-included ahead of each copy of the UART formatting code (see
 * run.sh). Replaces the hardware so the code can run on the host:
 * USART3 becomes a plain struct the driver sets up, and uart_putc() is
 * provided by driver.c, which records every character "sent".
 */
#include <stdbool.h>
#include <stdint.h>

#define USART_SR_ORE   (1UL << 3)
#define USART_SR_RXNE  (1UL << 5)

struct fake_usart {
    volatile uint32_t SR;
    volatile uint32_t DR;
};
extern struct fake_usart fake_usart3;
#define USART3 (&fake_usart3)

void uart_putc(char c);
