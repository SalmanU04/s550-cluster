/*
 * s550_udp.h - Data exchange with the simulator.
 *
 *  Author: salmanumar
 */

#ifndef S550_UDP_H_
#define S550_UDP_H_

#include <stdint.h>
#include <stdbool.h>

// Data from the simulator: 8 bytes, little-endian
typedef struct {
    uint16_t speed;      // mph * 10 (e.g. 650 = 65.0 mph)
    uint16_t rpm;        // actual RPM
    uint8_t  gear;       // 0=P, 1=R, 2=N, 3=D, 4=S
    uint8_t  warnings;   // bit0 = check engine, bit1 = ABS
    uint8_t  ignition;   // 0=off, 1=on
    uint8_t  reserved;
} SimData_t;

// Data to the simulator, can add more
typedef struct {
    uint8_t  ignitionBtn; // start button pressed
} ClusterState_t;

extern volatile uint32_t udpPackets;    // good packets received
extern volatile uint32_t udpBadPackets; // packets that were too short

// Call after lwIPInit() and before the Ethernet interrupt can do any work
bool udpInit(void);

// Copy the newest packet. Returns false if there is nothing new.
bool udpGetData(SimData_t *out);

// Send to whoever sent us data last. lwIP runs in the Ethernet interrupt, so
// only call this from there (e.g. lwIPHostTimerHandler), not from main().
void udpSendClusterState(const ClusterState_t *state);

#endif /* S550_UDP_H_ */
