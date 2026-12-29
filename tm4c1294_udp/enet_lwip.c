/*
 * CAN S550 TX + RX - TM4C1294NCPDT
 * UART1 on PB0/PB1 (requires external USB-UART adapter)
 * CAN0  on PA0/PA1
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "inc/hw_memmap.h"
#include "inc/hw_types.h"
#include "inc/hw_can.h"
#include "inc/hw_ints.h"
#include "inc/hw_types.h"

#include "driverlib/can.h"
#include "driverlib/interrupt.h"
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"
#include "driverlib/uart.h"
#include "driverlib/pin_map.h"
#include "driverlib/timer.h"
#include "driverlib/emac.h"
#include "driverlib/flash.h"
#include "driverlib/systick.h"
#include "driverlib/rom_map.h"

#include "httpserver_raw/httpd.h"
#include "drivers/pinout.h"

#include "utils/locator.h"
#include "utils/lwiplib.h"
#include "utils/ustdlib.h"
#include "utils/uartstdio.h"
//#include "utils/uartstdio.c"

#include "s550_cluster.h"
#include "s550_uart.h"
#include "s550_timer.h"
#include "s550_udp.h"


// Defines for setting up the system clock.
#define SYSTICKHZ               100
#define SYSTICKMS               (1000 / SYSTICKHZ)

// Interrupt priority definitions.  The top 3 bits of these values are
// significant with lower values indicating higher priority interrupts.
#define SYSTICK_INT_PRIORITY    0x80
#define ETHERNET_INT_PRIORITY   0xC0


// The current IP address.
uint32_t g_ui32IPAddress;

// The system clock frequency.
uint32_t g_ui32SysClock;

// Volatile global flag to manage LED blinking
volatile bool g_bLED;

volatile bool rxFlag = false;
volatile bool errFlag = false;
unsigned char key_input = 0;
uint8_t txData[8];
uint8_t rxData[8];

// The error routine that is called if the driver library encounters an error.
#ifdef DEBUG
void
__error__(char *pcFilename, uint32_t ui32Line)
{
}
#endif


// Display an lwIP type IP Address.
void DisplayIPAddress(uint32_t ui32Addr) {
    char pcBuf[16];

    // Convert the IP Address into a string.
    usprintf(pcBuf, "%d.%d.%d.%d", ui32Addr & 0xff, (ui32Addr >> 8) & 0xff,
            (ui32Addr >> 16) & 0xff, (ui32Addr >> 24) & 0xff);

    // Display the string.
    UARTprintf(pcBuf);
}


// Required by lwIP library to support any host-related timer functions.
void lwIPHostTimerHandler(void) {
    uint32_t ui32NewIPAddress;

    // Get the current IP address.
    ui32NewIPAddress = lwIPLocalIPAddrGet();

    // See if the IP address has changed.
    if(ui32NewIPAddress != g_ui32IPAddress)
    {
        // See if there is an IP address assigned.
        if(ui32NewIPAddress == 0xffffffff)
        {
            // Indicate that there is no link.
            UARTprintf("Waiting for link.\n");
        }
        else if(ui32NewIPAddress == 0)
        {
            // There is no IP address, so indicate that the DHCP process is running
            UARTprintf("Waiting for IP address.\n");
        }
        else
        {
            // Display the new IP address.
            UARTprintf("IP Address: ");
            DisplayIPAddress(ui32NewIPAddress);
            UARTprintf("\nOpen a browser and enter the IP address.\n");
        }

        // Save the new IP address.
        g_ui32IPAddress = ui32NewIPAddress;
    }

    // If there is not an IP address.
    if((ui32NewIPAddress == 0) || (ui32NewIPAddress == 0xffffffff)) { }
}

// The interrupt handler for the SysTick interrupt.
void SysTickIntHandler(void) {
    lwIPTimer(SYSTICKMS);
    g_bLED = true;
}

// CAN Interrupt Handler
void CANIntHandler(void) {
    uint32_t status = CANIntStatus(CAN0_BASE, CAN_INT_STS_CAUSE);
    if (status == CAN_INT_INTID_STATUS) {
        CANStatusGet(CAN0_BASE, CAN_STS_CONTROL);
        errFlag = true;
    } else if (status == 1) {
        CANIntClear(CAN0_BASE, 1);
        rxFlag = true;
    } else if (status == 2) {
        CANIntClear(CAN0_BASE, 2);
        errFlag = false;
    }
}

// This example demonstrates the use of the Ethernet Controller.
int main(void) {
    uint32_t ui32User0, ui32User1;
    uint8_t pui8MACArray[8];

    SysCtlMOSCConfigSet(SYSCTL_MOSC_HIGHFREQ);
    g_ui32SysClock = MAP_SysCtlClockFreqSet((SYSCTL_XTAL_25MHZ |
                                             SYSCTL_OSC_MAIN |
                                             SYSCTL_USE_PLL |
                                             SYSCTL_CFG_VCO_240), 120000000);

    PinoutSet(true, false);

    // Configure UART.
    UARTStdioConfig(0, 115200, g_ui32SysClock);
    UARTprintf("\033[2J\033[H");
    UARTprintf("Ethernet lwIP example\n\n");
    MAP_GPIOPinTypeGPIOOutput(GPIO_PORTN_BASE, GPIO_PIN_1);
    MAP_GPIOPinWrite(GPIO_PORTN_BASE, GPIO_PIN_1, ~GPIO_PIN_1);
    MAP_SysTickPeriodSet(g_ui32SysClock / SYSTICKHZ);
    MAP_SysTickEnable();
    MAP_SysTickIntEnable();

    // Configure the hardware MAC address for Ethernet Controller filtering of
    // incoming packets. The MAC address will be stored in the non-volatile
    // USER0 and USER1 registers.
    MAP_FlashUserGet(&ui32User0, &ui32User1);
    if((ui32User0 == 0xffffffff) || (ui32User1 == 0xffffffff)) {
        // We should never get here.  This is an error if the MAC address has
        // not been programmed into the device.  Exit the program.
        UARTprintf("No MAC programmed!\n");
        while(1) { }
    }

    UARTprintf("Waiting for IP.\n");

    // Convert the 24/24 split MAC address from NV ram into a 32/16 split MAC
    // address needed to program the hardware registers, then program the MAC
    // address into the Ethernet Controller registers.
    pui8MACArray[0] = ((ui32User0 >>  0) & 0xff);
    pui8MACArray[1] = ((ui32User0 >>  8) & 0xff);
    pui8MACArray[2] = ((ui32User0 >> 16) & 0xff);
    pui8MACArray[3] = ((ui32User1 >>  0) & 0xff);
    pui8MACArray[4] = ((ui32User1 >>  8) & 0xff);
    pui8MACArray[5] = ((ui32User1 >> 16) & 0xff);

    // Initialize the lwIP library, using DHCP.
    lwIPInit(g_ui32SysClock, pui8MACArray, 0, 0, 0, IPADDR_USE_DHCP);

    // Setup the device locator service.
    LocatorInit();
    LocatorMACAddrSet(pui8MACArray);
    LocatorAppTitleSet("EK-TM4C1294XL enet_io");

    // Initialize a sample httpd server.
    httpd_init();

    // CAN0 on PA0/PA1
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOA);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_CAN0);
    while(!SysCtlPeripheralReady(SYSCTL_PERIPH_CAN0));
    GPIOPinConfigure(GPIO_PA0_CAN0RX);
    GPIOPinConfigure(GPIO_PA1_CAN0TX);
    GPIOPinTypeCAN(GPIO_PORTA_BASE, GPIO_PIN_0 | GPIO_PIN_1);
    CANInit(CAN0_BASE);
    CANBitRateSet(CAN0_BASE, g_ui32SysClock, 500000);
    CANIntRegister(CAN0_BASE, CANIntHandler);
    CANIntEnable(CAN0_BASE, CAN_INT_MASTER | CAN_INT_ERROR | CAN_INT_STATUS);
    IntEnable(INT_CAN0);
    CANEnable(CAN0_BASE);

    // Timer0 - 10ms
    SysCtlPeripheralEnable(SYSCTL_PERIPH_TIMER0);
    while(!SysCtlPeripheralReady(SYSCTL_PERIPH_TIMER0));
    TimerConfigure(TIMER0_BASE, TIMER_CFG_PERIODIC);
    uint32_t timerPer = g_ui32SysClock * 0.05; // 50 ms
    TimerLoadSet(TIMER0_BASE, TIMER_A, timerPer - 1);
    TimerIntRegister(TIMER0_BASE, TIMER_A, TIMER0Handler);
    TimerIntEnable(TIMER0_BASE, TIMER_TIMA_TIMEOUT);
    TimerEnable(TIMER0_BASE, TIMER_A);
    IntPrioritySet(INT_TIMER0A, 0x60);
    IntEnable(INT_TIMER0A);

    // CAN RX message object setup
    rxMsg.ui32MsgID = 0;
    rxMsg.ui32MsgIDMask = 0;
    rxMsg.ui32Flags = MSG_OBJ_RX_INT_ENABLE;
    rxMsg.ui32MsgLen = 8;
    rxMsg.pui8MsgData = rxData;
    CANMessageSet(CAN0_BASE, 1, &rxMsg, MSG_OBJ_TYPE_RX);

    // Set the interrupt priorities.  We set the SysTick interrupt to a higher
    // priority than the Ethernet interrupt to ensure that the file system
    // tick is processed if SysTick occurs while the Ethernet handler is being
    // processed.  This is very likely since all the TCP/IP and HTTP work is
    // done in the context of the Ethernet interrupt.
    MAP_IntPrioritySet(INT_EMAC0, ETHERNET_INT_PRIORITY);
    MAP_IntPrioritySet(FAULT_SYSTICK, SYSTICK_INT_PRIORITY);


    // Loop forever, processing the LED blinking.  All the work is done in
    // interrupt handlers.
    while(1) {
        /*
        if (udpDataReady) {
            udpDataReady = false;
            speed = simData.speed;
            RPM   = simData.rpm;
        }
        */
        if (timer0Flag) {
            timer0Flag = 0;
            setSpeedRPM(speed, RPM);
            startup();
            warnings();
            launch_controls();
            navigation();
            interpret_key(key_input); // Nav controls
        }

        // Check for errors
        if (errFlag) {
            UARTprintf("\nCAN Bus Error Detected!\n");
            errFlag = false;
        }

        // If received a message
        if (rxFlag) {
            rxFlag = false;
            // Reassign buffer (just in case)
            rxMsg.pui8MsgData = rxData;
            CANMessageGet(CAN0_BASE, 1, &rxMsg, false);
            UARTprintf("\nReceived Message ID: 0x%X: ", rxMsg.ui32MsgID);
            int i;
            for (i = 0; i < rxMsg.ui32MsgLen; i++) {
                UARTprintf("0x%02X ", rxData[i]);
            }
        }

        // Wait till the SysTick Interrupt indicates to change the state of the LED.
        if (g_bLED) {
            g_bLED = false;
            MAP_GPIOPinWrite(GPIO_PORTN_BASE, GPIO_PIN_1,
                             (MAP_GPIOPinRead(GPIO_PORTN_BASE, GPIO_PIN_1) ^
                              GPIO_PIN_1));
        }

        // Clear the flag.
        while(g_bLED == false) { }


        // Toggle the LED.

        MAP_GPIOPinWrite(GPIO_PORTN_BASE, GPIO_PIN_1,
                         (MAP_GPIOPinRead(GPIO_PORTN_BASE, GPIO_PIN_1) ^
                          GPIO_PIN_1));
    }
}
