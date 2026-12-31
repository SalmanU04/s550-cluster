/*
 * s550_cluster.c
 *
 *  Created on: Jul 1, 2025
 *  Author: salmanumar
 *
 * Message layouts were checked against the CAN database in
 * https://github.com/EricTurner3/s550-canbus (2015-17 analog cluster).
 */

#include "s550_cluster.h"
#include <string.h>

#define KEY_ON_DELAY_MS 1500    // report "key off" this long before switching on

typedef struct {
    uint16_t id;
    uint16_t periodMs;
    uint8_t  data[8];           // bytes that never change
} Message_t;

// One entry per ID. The slot number is also the CAN priority inside the
// controller, so the wake-up message and the gauges come first.
static const Message_t messages[CLUSTER_SLOTS] = {
    // Wakes the cluster. It goes back to sleep when this stops.
    { 0x3B3,  400, { 0x40, 0x48, 0x02, 0x0A, 0x10, 0x05, 0x00, 0x02 } },
    { 0x202,   20, { 0x0C, 0x00, 0x00, 0x00, 0x60, 0x00, 0x00, 0x00 } }, // Speed
    { 0x204,   10, { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } }, // RPM
    { 0x167,   10, { 0x72, 0x7F, 0x4B, 0x00, 0x00, 0x1A, 0xED, 0x00 } }, // Engine state, load
    { 0x077,   20, { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0xFC } }, // Prevents steering fault
    { 0x171,   20, { 0x14, 0x40, 0x3A, 0x10, 0x00, 0x1A, 0x08, 0x00 } }, // Gear
    { 0x081,  100, { 0 } },                                              // Wheel buttons
    { 0x3B2,  400, { 0x44, 0x00, 0x00, 0x12, 0x00, 0x00, 0x00, 0x00 } }, // Lights, dimming
    { 0x04C,  100, { 0x10, 0x5F, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00 } }, // Airbag, seatbelt
    { 0x416,  100, { 0x5E, 0x00, 0xF0, 0x00, 0x01, 0x00, 0x00, 0x00 } }, // ABS, traction control
    { 0x421,  100, { 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00 } }, // Check engine, oil pressure
    { 0x42C,  100, { 0x81, 0x00, 0xFC, 0x00, 0x06, 0x60, 0x00, 0x00 } }, // Battery
    { 0x156,  100, { 0xA6, 0xDA, 0xFF, 0xFF, 0x03, 0xFF, 0xFF, 0xFF } }, // Coolant, oil temperature
    { 0x179,  100, { 0x00, 0x00, 0x00, 0x00, 0x96, 0x00, 0x02, 0xC8 } }, // Hides service warnings
    { 0x3C3, 1000, { 0x4C, 0x48, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } }, // High beam, handbrake off
    { 0x3B4, 1000, { 0x40, 0x11, 0x11, 0xFF, 0x25, 0x25, 0x00, 0x00 } }, // TPMS light off
    { 0x3B5, 1000, { 0x00, 0xCE, 0x00, 0xCE, 0x00, 0xCE, 0x00, 0xCE } }, // Tires: 206 kPa = 30 psi
    { 0x581, 1000, { 0x81, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF } }, // Module alive frames
    { 0x596, 1000, { 0x96, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF } },
    { 0x59E, 1000, { 0x9E, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF } },
    { 0x5B3, 1000, { 0xB3, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF } },
    { 0x5B5, 1000, { 0xB5, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF } },
    // Without these two the cluster shows the wrench warning after 5 s
    { 0x14C,  100, { 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00 } },
    { 0x46A,  100, { 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00 } },
};

static uint32_t nextDue[CLUSTER_SLOTS];
static uint32_t keyOffAt;       // last time the ignition was off

static bool reached(uint32_t now, uint32_t when) {
    return (int32_t)(now - when) >= 0;  // still right when the counter wraps
}

static void put16(uint8_t *p, uint32_t value) {
    p[0] = (uint8_t)(value >> 8);
    p[1] = (uint8_t)value;
}

void clusterInit(uint32_t nowMs) {
    uint32_t i;
    for (i = 0; i < CLUSTER_SLOTS; i++) {
        // Spread the messages out instead of sending them in one burst
        nextDue[i] = nowMs + (i * 7) % messages[i].periodMs;
    }
    keyOffAt = nowMs;
}

uint16_t clusterSlotID(uint8_t slot) {
    return messages[slot].id;
}

// Fill in the bytes that depend on the current input
static void applyInput(uint32_t nowMs, const ClusterInput_t *in, ClusterFrame_t *f) {
    static const uint8_t gearByte[] = { 0x00, 0x20, 0x40, 0x60, 0x80 };
    uint32_t value;

    switch (f->id) {
        case 0x3B3:
            if (!in->ignition || nowMs - keyOffAt < KEY_ON_DELAY_MS) {
                f->data[0] = 0x10;                  // key off
            }
            break;
        case 0x202:                                 // mph * 175
            value = ((uint32_t)in->speed * 35) / 2;
            put16(&f->data[6], value > 0xFFFF ? 0xFFFF : value);
            break;
        case 0x204:                                 // half the RPM, gauge ends at 8000
            value = in->rpm / 2;
            put16(&f->data[3], value > 4000 ? 4000 : value);
            break;
        case 0x171:
            if (in->gear <= GEAR_S) f->data[1] = gearByte[in->gear];
            break;
        case 0x081:
            f->data[1] = in->buttons;
            break;
        case 0x421:
            if (in->warnings & WARN_CHECK_ENGINE) f->data[0] = 0x04;
            break;
        case 0x416:
            if (in->warnings & WARN_ABS) f->data[6] = 0x40;
            break;
        default:
            break;
    }
}

bool clusterNextFrame(uint32_t nowMs, const ClusterInput_t *in, ClusterFrame_t *out) {
    uint32_t i;

    if (!in->ignition) keyOffAt = nowMs;

    for (i = 0; i < CLUSTER_SLOTS; i++) {
        if (!reached(nowMs, nextDue[i])) continue;

        nextDue[i] += messages[i].periodMs;
        if (reached(nowMs, nextDue[i])) {
            // More than a period behind: skip ahead, don't send a burst
            nextDue[i] = nowMs + messages[i].periodMs;
        }
        out->slot = (uint8_t)i;
        out->id = messages[i].id;
        memcpy(out->data, messages[i].data, sizeof(out->data));
        applyInput(nowMs, in, out);
        return true;
    }
    return false;
}

void clusterDemo(uint32_t nowMs, ClusterInput_t *in) {
    uint32_t t = nowMs % 9000;
    if (t > 4500) t = 9000 - t;                     // 0 -> 4500 -> 0
    in->speed = (uint16_t)(t * 600 / 4500);         // 0 - 60.0 mph
    in->rpm = (uint16_t)(800 + t * 2200 / 4500);    // 800 - 3000
}
