#include "system.h"
#include "altera_avalon_jtag_uart_regs.h"

volatile unsigned int c0, c1, c2, done;

int main(void) {
    c0 = IORD_ALTERA_AVALON_JTAG_UART_CONTROL(JTAG_UART_0_BASE);
    IOWR_ALTERA_AVALON_JTAG_UART_DATA(JTAG_UART_0_BASE, 'A');
    c1 = IORD_ALTERA_AVALON_JTAG_UART_CONTROL(JTAG_UART_0_BASE);
    IOWR_ALTERA_AVALON_JTAG_UART_DATA(JTAG_UART_0_BASE, 'B');
    c2 = IORD_ALTERA_AVALON_JTAG_UART_CONTROL(JTAG_UART_0_BASE);
    done = 0x600DF00D;
    while (1);
}
