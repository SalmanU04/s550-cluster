/*
 * s550_can.h - CAN0 on PA0/PA1 (jumpers JP4 and JP5 must be vertical).
 */
#ifndef S550_CAN_H_
#define S550_CAN_H_
#include <stdbool.h>
#include <stdint.h>
#include "s550_cluster.h"

typedef struct {
    uint32_t sent;      // frames handed to the controller
    uint32_t skipped;   // previous frame with this ID was still waiting
    uint32_t received;
    uint32_t lost;      // received frames overwritten before being read
    uint32_t busOff;    // times the controller dropped off the bus
} CanStats_t;

extern CanStats_t canStats;

bool canInit(uint32_t sysClock);
bool canSend(const ClusterFrame_t *frame);
bool canReceive(uint32_t *id, uint8_t data[8]);
void canService(void);              // call often: recovers from bus-off
bool canIsPassive(void);            // true when nobody acknowledges our frames
void canSetLoopback(bool on);       // receive our own frames, no bus needed

#endif /* S550_CAN_H_ */
