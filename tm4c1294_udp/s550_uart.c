/*
 * s550_uart.c
 *
 * With JP4 and JP5 vertical (CAN position), the USB serial port is UART2 on
 * PD4/PD5. UART0 can't be used because its pins, PA0/PA1, carry CAN.
 */
#include "s550_uart.h"
#include "s550_config.h"

#include <stdbool.h>
#include "inc/hw_memmap.h"
#include "driverlib/gpio.h"
#include "driverlib/pin_map.h"
#include "driverlib/sysctl.h"
#include "utils/uartstdio.h"

#ifndef UART_BUFFERED
#error "Define UART_BUFFERED for the whole project: printing must not delay CAN"
#endif

void consoleInit(uint32_t sysClock) {
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOD);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_UART2);
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOD)) { }
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_UART2)) { }

    GPIOPinConfigure(GPIO_PD4_U2RX);
    GPIOPinConfigure(GPIO_PD5_U2TX);
    GPIOPinTypeUART(GPIO_PORTD_BASE, GPIO_PIN_4 | GPIO_PIN_5);

    UARTStdioConfig(2, CONSOLE_BAUD, sysClock);
    UARTEchoSet(false);
}

int consoleKey(void) {
    return UARTRxBytesAvail() ? UARTgetc() : -1;
}
