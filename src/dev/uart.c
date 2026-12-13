#include "rv/bus.h"
#include "rv/dev.h"

#include <stdio.h>

enum {
    UART_THR = 0x0,
    UART_IER = 0x1,
    UART_IIR = 0x2,
    UART_LCR = 0x3,
    UART_LSR = 0x5,
    UART_SCR = 0x7,
};

#define UART_LCR_DLAB 0x80
#define UART_LSR_TX   0x60

static u8 ier;
static u8 lcr;
static u8 scr;

static u64 uart_read(u64 offset, u8 len)
{
    (void)len;
    switch (offset) {
    case UART_IER: return (lcr & UART_LCR_DLAB) ? 0 : ier;
    case UART_IIR: return 0x01;
    case UART_LCR: return lcr;
    case UART_LSR: return UART_LSR_TX;
    case UART_SCR: return scr;
    default:       return 0;
    }
}

static void uart_write(u64 offset, u8 len, u64 val)
{
    (void)len;
    u8 byte = (u8)val;

    switch (offset) {
    case UART_THR:
        if (!(lcr & UART_LCR_DLAB)) {
            putchar(byte);
            fflush(stdout);
        }
        break;
    case UART_IER:
        if (!(lcr & UART_LCR_DLAB)) ier = byte;
        break;
    case UART_LCR: lcr = byte; break;
    case UART_SCR: scr = byte; break;
    default:       break;
    }
}

void uart_init(void)
{
    ier = 0;
    lcr = 0;
    scr = 0;
    bus_register((bus_dev_t){
        .base  = UART_BASE,
        .size  = UART_SIZE,
        .read  = uart_read,
        .write = uart_write,
    });
}
