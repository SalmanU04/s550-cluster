/*
 * s550_uart.h - Debug console over the USB cable (UART2, 115200 baud).
 *
 *  Created on: Jul 1, 2025
 *      Author: salmanumar
 */

#ifndef S550_UART_H_
#define S550_UART_H_

#include <stdint.h>

void consoleInit(uint32_t sysClock);
int  consoleKey(void);      // next key typed, or -1

#endif /* S550_UART_H_ */
