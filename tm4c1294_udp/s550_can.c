/*
 * s550_can.c
 */
#include "s550_can.h"
#include "s550_config.h"

#include "inc/hw_can.h"
#include "inc/hw_memmap.h"
#include "inc/hw_types.h"
#include "driverlib/can.h"
#include "driverlib/gpio.h"
#include "driverlib/pin_map.h"
#include "driverlib/sysctl.h"

// Each CAN ID has its own message object (1 .. CLUSTER_SLOTS), so frames can't
// overwrite each other. The last object receives everything.
#define RX_OBJECT   32
#define OBJECT_BIT(n) (1UL << ((n) - 1))

CanStats_t canStats;

bool canInit(uint32_t sysClock) {
    tCANMsgObject rx;

    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOA);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_CAN0);
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOA)) { }
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_CAN0)) { }

    GPIOPinConfigure(GPIO_PA0_CAN0RX);
    GPIOPinConfigure(GPIO_PA1_CAN0TX);
    GPIOPinTypeCAN(GPIO_PORTA_BASE, GPIO_PIN_0 | GPIO_PIN_1);

    CANInit(CAN0_BASE);
    if (CANBitRateSet(CAN0_BASE, sysClock, CAN_BITRATE) == 0) return false;

    // Mask 0 only means "any ID" together with MSG_OBJ_USE_ID_FILTER.
    // Without the flag only ID 0 is received.
    rx.ui32MsgID = 0;
    rx.ui32MsgIDMask = 0;
    rx.ui32Flags = MSG_OBJ_USE_ID_FILTER;
    rx.ui32MsgLen = 8;
    rx.pui8MsgData = 0;
    CANMessageSet(CAN0_BASE, RX_OBJECT, &rx, MSG_OBJ_TYPE_RX);

    CANEnable(CAN0_BASE);
    return true;
}

bool canSend(const ClusterFrame_t *frame) {
    uint32_t object = frame->slot + 1;
    tCANMsgObject tx;

    if (CANStatusGet(CAN0_BASE, CAN_STS_TXREQUEST) & OBJECT_BIT(object)) {
        canStats.skipped++;
        return false;
    }
    tx.ui32MsgID = frame->id;
    tx.ui32MsgIDMask = 0;
    tx.ui32Flags = MSG_OBJ_NO_FLAGS;
    tx.ui32MsgLen = 8;
    tx.pui8MsgData = (uint8_t *)frame->data;
    CANMessageSet(CAN0_BASE, object, &tx, MSG_OBJ_TYPE_TX);
    canStats.sent++;
    return true;
}

bool canReceive(uint32_t *id, uint8_t data[8]) {
    tCANMsgObject rx;

    if (!(CANStatusGet(CAN0_BASE, CAN_STS_NEWDAT) & OBJECT_BIT(RX_OBJECT))) {
        return false;
    }
    rx.pui8MsgData = data;
    CANMessageGet(CAN0_BASE, RX_OBJECT, &rx, true);
    if (rx.ui32Flags & MSG_OBJ_DATA_LOST) canStats.lost++;
    canStats.received++;
    *id = rx.ui32MsgID;
    return true;
}

void canService(void) {
    // The controller stops itself (INIT set) after too many errors
    if (HWREG(CAN0_BASE + CAN_O_CTL) & CAN_CTL_INIT) {
        canStats.busOff++;
        CANEnable(CAN0_BASE);
    }
}

bool canIsPassive(void) {
    return (HWREG(CAN0_BASE + CAN_O_STS) & CAN_STS_EPASS) != 0;
}

void canSetLoopback(bool on) {
    if (on) {
        HWREG(CAN0_BASE + CAN_O_CTL) |= CAN_CTL_TEST;
        HWREG(CAN0_BASE + CAN_O_TST) |= CAN_TST_LBACK;
    } else {
        HWREG(CAN0_BASE + CAN_O_TST) &= ~CAN_TST_LBACK;
        HWREG(CAN0_BASE + CAN_O_CTL) &= ~CAN_CTL_TEST;
    }
}
