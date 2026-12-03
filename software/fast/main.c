#include "altera_avalon_jtag_uart_regs.h"
#include "system.h"

volatile unsigned int ctrl;

int main(void) {
    alt_putstr("hello\n");
    ctrl = IORD_ALTERA_AVALON_JTAG_UART_CONTROL(JTAG_UART_0_BASE);
    while (1);
}
