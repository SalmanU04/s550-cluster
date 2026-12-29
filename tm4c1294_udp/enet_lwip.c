/*
 * S550 cluster controller - EK-TM4C1294XL
 *
 * Simulator --UDP--> board --CAN 500k--> 2015-17 Mustang instrument cluster
 *
 * CAN0    PA0/PA1, BoosterPack 2. Jumpers JP4 and JP5 must be VERTICAL.
 * Console UART2 through the USB debug cable, 115200 baud. Press h for help.
 *
 * Started from TI's enet_lwip example.
 */
#include <stdbool.h>
#include <stdint.h>

#include "inc/hw_ints.h"
#include "inc/hw_memmap.h"
#include "driverlib/flash.h"
#include "driverlib/gpio.h"
#include "driverlib/interrupt.h"
#include "driverlib/sysctl.h"
#include "driverlib/systick.h"
#include "drivers/pinout.h"
#include "utils/lwiplib.h"
#include "utils/uartstdio.h"

#include "s550_can.h"
#include "s550_cluster.h"
#include "s550_config.h"
#include "s550_selftest.h"
#include "s550_uart.h"
#include "s550_udp.h"

#define LWIP_TICK_MS        10
#define BUTTON_HOLD_MS      200     // how long a typed key holds a wheel button

// Interrupt priorities: top 3 bits count, lower value = higher priority
#define SYSTICK_INT_PRIORITY    0x80
#define ETHERNET_INT_PRIORITY   0xC0

static volatile uint32_t ms;        // milliseconds since start

static ClusterInput_t input = { 0, 0, GEAR_N, 0, 0, true };
static bool demo;
static bool simConnected;
static uint32_t lastPacketMs;
static uint32_t buttonMs;

#ifdef DEBUG
void __error__(char *pcFilename, uint32_t ui32Line) {
    while (1) { }
}
#endif

void SysTickIntHandler(void) {
    ms++;
    if (ms % LWIP_TICK_MS == 0) lwIPTimer(LWIP_TICK_MS);
}

// Required by lwIP. Runs in the Ethernet interrupt, so don't print from here.
void lwIPHostTimerHandler(void) { }

static void stop(const char *why) {
    UARTprintf("%s\n", why);
    while (1) { }
}

static void ethernetInit(uint32_t sysClock) {
    uint32_t user0, user1;
    uint8_t mac[6];

    // The MAC address is programmed into the board at the factory
    FlashUserGet(&user0, &user1);
    if (user0 == 0xffffffff || user1 == 0xffffffff) stop("No MAC address programmed!");
    mac[0] = user0;
    mac[1] = user0 >> 8;
    mac[2] = user0 >> 16;
    mac[3] = user1;
    mac[4] = user1 >> 8;
    mac[5] = user1 >> 16;

    lwIPInit(sysClock, mac, BOARD_IP, BOARD_NETMASK, BOARD_GATEWAY, IPADDR_USE_STATIC);
    if (!udpInit()) stop("UDP setup failed!");
}

static void printStatus(void) {
    uint32_t ip = lwIPLocalIPAddrGet();

    if (ip == 0xffffffff) UARTprintf("Ethernet: no link\n");
    else UARTprintf("Ethernet: %d.%d.%d.%d port %d\n", ip & 0xff, (ip >> 8) & 0xff,
                    (ip >> 16) & 0xff, (ip >> 24) & 0xff, UDP_RX_PORT);
    UARTprintf("UDP: %d packets, %d bad, simulator %s\n", udpPackets, udpBadPackets,
               simConnected ? "connected" : "not connected");
    UARTprintf("CAN: %d sent, %d skipped, %d received, %d lost, %d bus-off%s\n",
               canStats.sent, canStats.skipped, canStats.received, canStats.lost,
               canStats.busOff, canIsPassive() ? ", NO REPLY - check wiring" : "");
    UARTprintf("Speed %d.%d mph, %d rpm, demo %s\n", input.speed / 10, input.speed % 10,
               input.rpm, demo ? "on" : "off");
}

static void pressButton(uint8_t button, uint32_t now) {
    input.buttons = button;
    buttonMs = now;
}

static void handleKey(int key, uint32_t now) {
    switch (key) {
        case 'W': pressButton(BTN_UP, now); break;
        case 'A': pressButton(BTN_LEFT, now); break;
        case 'S': pressButton(BTN_DOWN, now); break;
        case 'D': pressButton(BTN_RIGHT, now); break;
        case '\r': pressButton(BTN_OK, now); break;
        case 'd':
            demo = !demo;
            if (!demo) input.speed = input.rpm = 0;
            UARTprintf("Demo %s\n", demo ? "on" : "off");
            break;
        case 't': selftestStart(now); break;
        case 'p': printStatus(); break;
        case 'h':
            UARTprintf("p status, d demo sweep, t CAN self-test, W/A/S/D/Enter wheel buttons\n");
            break;
        default: break;
    }
}

static void updateInput(uint32_t now) {
    SimData_t sim;

    if (udpGetData(&sim)) {
        lastPacketMs = now;
        if (!simConnected) UARTprintf("Simulator connected\n");
        simConnected = true;
        demo = false;               // real data always wins
        input.speed = sim.speed;
        input.rpm = sim.rpm;
        input.gear = sim.gear;
        input.warnings = sim.warnings;
        input.ignition = sim.ignition != 0;
    } else if (simConnected && now - lastPacketMs > UDP_TIMEOUT_MS) {
        UARTprintf("Simulator lost\n");
        simConnected = false;
        input.speed = input.rpm = 0;
    }

    if (demo) clusterDemo(now, &input);
    if (input.buttons && now - buttonMs > BUTTON_HOLD_MS) input.buttons = 0;
}

int main(void) {
    uint32_t sysClock, now, id;
    uint32_t ledMs = 0;
    uint8_t data[8];
    ClusterFrame_t frame;

    SysCtlMOSCConfigSet(SYSCTL_MOSC_HIGHFREQ);
    sysClock = SysCtlClockFreqSet((SYSCTL_XTAL_25MHZ | SYSCTL_OSC_MAIN |
                                   SYSCTL_USE_PLL | SYSCTL_CFG_VCO_240), 120000000);

    PinoutSet(true, false);         // also sets PA0/PA1 to UART0; canInit() changes that
    consoleInit(sysClock);
    IntMasterEnable();
    UARTprintf("\nS550 cluster controller. Press h for help.\n");

    if (!canInit(sysClock)) stop("CAN bit rate not possible!");

    IntPrioritySet(FAULT_SYSTICK, SYSTICK_INT_PRIORITY);
    IntPrioritySet(INT_EMAC0, ETHERNET_INT_PRIORITY);
    ethernetInit(sysClock);

    SysTickPeriodSet(sysClock / 1000);
    SysTickIntEnable();
    SysTickEnable();

    clusterInit(ms);

    while (1) {
        now = ms;

        handleKey(consoleKey(), now);
        updateInput(now);

        while (!selftestHoldSending() && clusterNextFrame(now, &input, &frame)) {
            if (canSend(&frame)) selftestSent(&frame);
        }
        while (canReceive(&id, data)) selftestReceived(id, data);
        canService();
        selftestService(now);

        if (now - ledMs >= 500) {   // heartbeat
            ledMs = now;
            GPIOPinWrite(GPIO_PORTN_BASE, GPIO_PIN_1,
                         GPIOPinRead(GPIO_PORTN_BASE, GPIO_PIN_1) ^ GPIO_PIN_1);
        }
    }
}
