#include "rv/bus.h"
#include "rv/dev.h"

#include <poll.h>
#include <stdio.h>
#include <unistd.h>

enum {
    UART_RBR = 0x0,
    UART_THR = 0x0,
    UART_IER = 0x1,
    UART_IIR = 0x2,
    UART_LCR = 0x3,
    UART_LSR = 0x5,
    UART_SCR = 0x7,
};

#define UART_IER_RX   0x01
#define UART_IER_TX   0x02
#define UART_LCR_DLAB 0x80
#define UART_LSR_DR   0x01
#define UART_LSR_TX   0x60

static u8   ier, lcr, scr, rx_byte;
static bool rx_valid, tx_irq;

static void uart_update_irq(void)
{
    bool active = ((ier & UART_IER_RX) && rx_valid) || ((ier & UART_IER_TX) && tx_irq);
    plic_set_irq(UART_IRQ, active);
}

static u64 uart_read(u64 offset, u8 len)
{
    (void)len;

    switch (offset) {
    case UART_RBR:
        if ((lcr & UART_LCR_DLAB) || !rx_valid) return 0;
        rx_valid = false;
        uart_update_irq();
        return rx_byte;
    case UART_IER: return (lcr & UART_LCR_DLAB) ? 0 : ier;
    case UART_IIR:
        if ((ier & UART_IER_RX) && rx_valid) return 0x04;
        if ((ier & UART_IER_TX) && tx_irq) {
            tx_irq = false;
            uart_update_irq();
            return 0x02;
        }
        return 0x01;
    case UART_LCR: return lcr;
    case UART_LSR: return UART_LSR_TX | (rx_valid ? UART_LSR_DR : 0);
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
            if (ier & UART_IER_TX) {
                tx_irq = true;
                uart_update_irq();
            }
        }
        break;
    case UART_IER:
        if (!(lcr & UART_LCR_DLAB)) {
            if (!(byte & UART_IER_TX))
                tx_irq = false;
            else if (!(ier & UART_IER_TX))
                tx_irq = true;
            ier = byte;
            uart_update_irq();
        }
        break;
    case UART_LCR: lcr = byte; break;
    case UART_SCR: scr = byte; break;
    default:       break;
    }
}

void uart_init(void)
{
    ier = lcr = scr = rx_byte = 0;
    rx_valid = tx_irq = false;

    bus_register((bus_dev_t){
        .base  = UART_BASE,
        .size  = UART_SIZE,
        .read  = uart_read,
        .write = uart_write,
    });
}

void uart_tick(void)
{
    static unsigned cnt;
    if (rx_valid || (++cnt & 0x3ff) != 0) return;

    struct pollfd pfd = {.fd = STDIN_FILENO, .events = POLLIN};
    if (poll(&pfd, 1, 0) > 0 && read(STDIN_FILENO, &rx_byte, 1) == 1) {
        rx_valid = true;
        uart_update_irq();
    }
}
