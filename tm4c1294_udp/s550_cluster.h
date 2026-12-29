/*
 * s550_cluster.h - What to send to the S550 cluster, and when.
 *
 * No hardware access in here, so it can be tested on a PC
 * (see tools/test_cluster.c).
 *
 *  Created on: Jul 1, 2025
 *  Author: salmanumar
 */

#ifndef S550_CLUSTER_H_
#define S550_CLUSTER_H_
#include <stdbool.h>
#include <stdint.h>

#define CLUSTER_SLOTS   24      // one per CAN ID

// Steering wheel buttons (0x81 byte 1)
#define BTN_DOWN    0x01
#define BTN_LEFT    0x02
#define BTN_RIGHT   0x04
#define BTN_UP      0x08
#define BTN_OK      0x10

// ClusterInput_t.warnings bits
#define WARN_CHECK_ENGINE   0x01
#define WARN_ABS            0x02

typedef enum { GEAR_P, GEAR_R, GEAR_N, GEAR_D, GEAR_S } Gear_t;

typedef struct {
    uint16_t speed;     // mph * 10
    uint16_t rpm;       // actual RPM
    uint8_t  gear;      // Gear_t
    uint8_t  warnings;  // WARN_ bits
    uint8_t  buttons;   // BTN_ bits
    bool     ignition;
} ClusterInput_t;

typedef struct {
    uint8_t  slot;      // 0 .. CLUSTER_SLOTS-1, always the same for an ID
    uint16_t id;
    uint8_t  data[8];
} ClusterFrame_t;

// Start the schedule. nowMs is any free-running millisecond counter.
void clusterInit(uint32_t nowMs);

// Get the next frame that is due. Call until it returns false.
bool clusterNextFrame(uint32_t nowMs, const ClusterInput_t *in, ClusterFrame_t *out);

// CAN ID used by a slot
uint16_t clusterSlotID(uint8_t slot);

// Fill in speed and RPM with a 9 s sweep, for testing without a simulator
void clusterDemo(uint32_t nowMs, ClusterInput_t *in);

#endif /* S550_CLUSTER_H_ */
